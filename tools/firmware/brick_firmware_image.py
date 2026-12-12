#!/usr/bin/env python3
"""Makes a program image (BFW1) of a linked program, for a device whose
bootloader takes images (brick::core::update: NorFirmwareUpdate receives one,
FirmwareInstaller writes it).

The image is a 256-byte header and the payload: the bytes the ELF file loads
into flash (its PT_LOAD segments at their load addresses), as up to four
regions; segments closer than --gap bytes join one region, the gap filled
with 0xFF. Each region starts at a multiple of --unit (the flash's program
unit, 32 on an STM32H7). The header's description names the program: --description,
else the text of the ELF's symbol brick_firmware_description, else the file's
name and time. Header layout: brick/core/update/FirmwareImage.h.

Usage:
  python tools/firmware/brick_firmware_image.py firmware.elf -o firmware.bfw
  python tools/firmware/brick_firmware_image.py --show firmware.bfw
"""

from __future__ import annotations

import argparse
import hashlib
import struct
import sys
import time
from dataclasses import dataclass
from pathlib import Path

MAGIC = b"BFW1"
HEADER_BYTES = 256
MAX_REGIONS = 4
DESCRIPTION_AT = 16 + MAX_REGIONS * 8
DESCRIPTION_BYTES = 64
DIGEST_AT = HEADER_BYTES - 32
DESCRIPTION_SYMBOL = "brick_firmware_description"

PT_LOAD = 1
SHT_SYMTAB = 2


class ImageError(Exception):
    pass


@dataclass
class Segment:
    address: int
    data: bytes


@dataclass
class Region:
    address: int
    data: bytearray


def read_elf(data: bytes) -> tuple[list[Segment], dict[str, tuple[int, int]], list[tuple[int, int, int]]]:
    """The loadable segments (load address, bytes), the symbols (address, size)
    and the segments' (virtual address, file offset, size) of a 32-bit
    little-endian ELF file."""
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ImageError("not a 32-bit little-endian ELF file")
    (_, _, _, _, phoff, shoff, _, _, phentsize, phnum, shentsize, shnum, _) = struct.unpack_from(
        "<HHIIIIIHHHHHH", data, 16)
    segments: list[Segment] = []
    mapped: list[tuple[int, int, int]] = []
    for index in range(phnum):
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, _, _, _ = struct.unpack_from(
            "<IIIIIIII", data, phoff + index * phentsize)
        if p_type == PT_LOAD and p_filesz > 0:
            segments.append(Segment(p_paddr, data[p_offset:p_offset + p_filesz]))
            mapped.append((p_vaddr, p_offset, p_filesz))
    symbols: dict[str, tuple[int, int]] = {}
    sections = [struct.unpack_from("<IIIIIIIIII", data, shoff + index * shentsize) for index in range(shnum)]
    for section in sections:
        if section[1] != SHT_SYMTAB:
            continue
        strings = sections[section[6]]
        for at in range(section[4], section[4] + section[5], 16):
            name_at, value, size, _, _, _ = struct.unpack_from("<IIIBBH", data, at)
            start = strings[4] + name_at
            name = data[start:data.index(b"\0", start)].decode("ascii", "replace")
            if name:
                symbols[name] = (value, size)
    return segments, symbols, mapped


def description_of(path: Path, data: bytes, symbols: dict[str, tuple[int, int]],
                   mapped: list[tuple[int, int, int]]) -> str:
    if DESCRIPTION_SYMBOL in symbols:
        address, size = symbols[DESCRIPTION_SYMBOL]
        for vaddr, offset, filesz in mapped:
            if vaddr <= address < vaddr + filesz:
                text = data[offset + address - vaddr:offset + address - vaddr + max(size, 1)]
                return text.split(b"\0", 1)[0].decode("utf-8", "replace")
    stamp = time.strftime("%Y-%m-%d %H:%M", time.localtime(path.stat().st_mtime))
    return f"{path.stem} {stamp}"


def regions_of(segments: list[Segment], unit: int, gap: int) -> list[Region]:
    regions: list[Region] = []
    for segment in sorted(segments, key=lambda item: item.address):
        if regions:
            last = regions[-1]
            end = last.address + len(last.data)
            if segment.address < end:
                raise ImageError(f"segments overlap at 0x{segment.address:08x}")
            if segment.address - end <= gap:
                last.data += b"\xff" * (segment.address - end) + segment.data
                continue
        start = segment.address - segment.address % unit
        regions.append(Region(start, bytearray(b"\xff" * (segment.address - start) + segment.data)))
    for first, second in zip(regions, regions[1:]):
        if (first.address + len(first.data) - 1) // unit >= second.address // unit:
            raise ImageError("two regions share a program unit: raise --gap")
    if not regions:
        raise ImageError("nothing to load in the ELF file")
    if len(regions) > MAX_REGIONS:
        raise ImageError(f"{len(regions)} regions, at most {MAX_REGIONS}: raise --gap")
    return regions


def make_image(regions: list[Region], description: str) -> bytes:
    text = description.encode("utf-8")[:DESCRIPTION_BYTES - 1]
    payload = b"".join(bytes(region.data) for region in regions)
    header = bytearray(HEADER_BYTES)
    struct.pack_into("<4sIII", header, 0, MAGIC, HEADER_BYTES, len(payload), len(regions))
    for index, region in enumerate(regions):
        struct.pack_into("<II", header, 16 + 8 * index, region.address, len(region.data))
    header[DESCRIPTION_AT:DESCRIPTION_AT + len(text)] = text
    header[DIGEST_AT:] = hashlib.sha256(bytes(header[:DIGEST_AT]) + payload).digest()
    return bytes(header) + payload


def show(image: bytes) -> str:
    if len(image) < HEADER_BYTES or image[:4] != MAGIC:
        raise ImageError("not a program image")
    _, header_bytes, payload_bytes, count = struct.unpack_from("<4sIII", image, 0)
    lines = [f"{payload_bytes} bytes in {count} region(s), header {header_bytes} bytes"]
    for index in range(count):
        address, size = struct.unpack_from("<II", image, 16 + 8 * index)
        lines.append(f"  0x{address:08x} .. 0x{address + size:08x}  {size} bytes")
    description = image[DESCRIPTION_AT:DESCRIPTION_AT + DESCRIPTION_BYTES].split(b"\0", 1)[0]
    lines.append(f"description: {description.decode('utf-8', 'replace')}")
    digest = hashlib.sha256(image[:DIGEST_AT] + image[HEADER_BYTES:HEADER_BYTES + payload_bytes]).digest()
    whole = len(image) == HEADER_BYTES + payload_bytes and digest == image[DIGEST_AT:HEADER_BYTES]
    lines.append("digest: " + ("ok" if whole else "WRONG (damaged or cut short)"))
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("elf", nargs="?", type=Path, help="the linked program")
    parser.add_argument("-o", "--output", type=Path, help="the image to write (default: the ELF's name, .bfw)")
    parser.add_argument("--description", help="what names the program (default: see above)")
    parser.add_argument("--unit", type=int, default=32, help="the flash's program unit in bytes")
    parser.add_argument("--gap", type=int, default=4096, help="segments closer than this join one region")
    parser.add_argument("--show", type=Path, metavar="IMAGE", help="tell what an image holds")
    args = parser.parse_args(argv)
    try:
        if args.show:
            print(show(args.show.read_bytes()))
            return 0
        if not args.elf:
            parser.error("give the ELF file (or --show IMAGE)")
        data = args.elf.read_bytes()
        segments, symbols, mapped = read_elf(data)
        description = args.description or description_of(args.elf, data, symbols, mapped)
        image = make_image(regions_of(segments, args.unit, args.gap), description)
        output = args.output or args.elf.with_suffix(".bfw")
        output.write_bytes(image)
        print(f"{output}: {show(image)}")
        return 0
    except (ImageError, OSError, struct.error) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
