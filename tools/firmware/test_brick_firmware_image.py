#!/usr/bin/env python3
"""Checks brick_firmware_image.py on a small ELF file made here."""

import hashlib
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import brick_firmware_image as tool  # noqa: E402


def make_elf(segments: list[tuple[int, int, bytes]], symbol: tuple[str, int, int] | None = None) -> bytes:
    """A 32-bit little-endian ARM ELF file with PT_LOAD segments (virtual
    address, load address, bytes) and, optionally, one symbol."""
    phoff = 52
    data_at = phoff + 32 * len(segments)
    body = bytearray()
    headers = bytearray()
    for vaddr, paddr, data in segments:
        headers += struct.pack("<IIIIIIII", tool.PT_LOAD, data_at + len(body), vaddr, paddr, len(data), len(data), 5, 4)
        body += data
    sections = bytearray()
    shoff = 0
    shnum = 0
    tail = bytearray()
    if symbol:
        name, value, size = symbol
        strings = b"\0" + name.encode() + b"\0"
        symtab = bytes(16) + struct.pack("<IIIBBH", 1, value, size, 0x11, 0, 1)
        strings_at = data_at + len(body)
        symtab_at = strings_at + len(strings)
        tail = bytearray(strings + symtab)
        shoff = symtab_at + len(symtab)
        sections += bytes(40)  # the null section
        sections += struct.pack("<IIIIIIIIII", 0, 3, 0, 0, strings_at, len(strings), 0, 0, 1, 0)
        sections += struct.pack("<IIIIIIIIII", 0, tool.SHT_SYMTAB, 0, 0, symtab_at, len(symtab), 1, 0, 4, 16)
        shnum = 3
    ident = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9)
    header = ident + struct.pack("<HHIIIIIHHHHHH", 2, 40, 1, 0x08020199, phoff, shoff, 0, 52, 32, len(segments),
                                 40, shnum, 0)
    return header + bytes(headers) + bytes(body) + bytes(tail) + bytes(sections)


def check_layout() -> None:
    code = bytes(range(256)) * 10  # 2560 bytes
    data = b"DATA" * 5  # .data's load copy right after the code
    constants = b"\x11" * 700
    description = b"tiles v0.4.0 2026-12-12\0"
    elf = make_elf([
        (0x08020000, 0x08020000, code),
        (0x20000000, 0x08020000 + len(code), data),
        (0x08100000, 0x08100000, constants + description),
    ], symbol=(tool.DESCRIPTION_SYMBOL, 0x08100000 + len(constants), len(description)))
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "app.elf"
        path.write_bytes(elf)
        assert tool.main([str(path)]) == 0
        image = (Path(folder) / "app.bfw").read_bytes()
    magic, header_bytes, payload_bytes, count = struct.unpack_from("<4sIII", image, 0)
    assert (magic, header_bytes, count) == (b"BFW1", 256, 2)
    assert payload_bytes == len(code) + len(data) + len(constants) + len(description)
    assert struct.unpack_from("<IIII", image, 16) == (0x08020000, len(code) + len(data), 0x08100000,
                                                      len(constants) + len(description))
    assert struct.unpack_from("<II", image, 32) == (0, 0)
    assert image[48:48 + 23] == b"tiles v0.4.0 2026-12-12" and image[48 + 23] == 0
    assert image[112:224] == bytes(112)
    assert image[224:256] == hashlib.sha256(image[:224] + image[256:]).digest()
    assert image[256:256 + len(code)] == code
    assert "digest: ok" in tool.show(image)
    damaged = bytearray(image)
    damaged[300] ^= 1
    assert "WRONG" in tool.show(bytes(damaged))


def check_regions() -> None:
    # A segment off the unit starts at the unit below, filled with 0xFF.
    regions = tool.regions_of([tool.Segment(0x08020010, b"\x01" * 8)], 32, 4096)
    assert regions[0].address == 0x08020000 and regions[0].data == bytearray(b"\xff" * 16 + b"\x01" * 8)
    # Close segments join, the gap filled with 0xFF; far ones do not.
    regions = tool.regions_of([tool.Segment(0x08020000, b"\x01" * 32), tool.Segment(0x08020040, b"\x02" * 4),
                               tool.Segment(0x08100000, b"\x03" * 4)], 32, 4096)
    assert [region.address for region in regions] == [0x08020000, 0x08100000]
    assert regions[0].data == bytearray(b"\x01" * 32 + b"\xff" * 32 + b"\x02" * 4)
    for segments in ([tool.Segment(0x0800_0000 + 0x10000 * index, b"x") for index in range(5)],
                     [tool.Segment(0x08020000, b"x" * 64), tool.Segment(0x08020020, b"y")], []):
        try:
            tool.regions_of(segments, 32, 16)
        except tool.ImageError:
            continue
        raise AssertionError("refused segments taken")
    # Without the symbol: the file's name and time.
    elf = make_elf([(0x08020000, 0x08020000, b"\x00" * 64)])
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "tiles_panel.elf"
        path.write_bytes(elf)
        output = Path(folder) / "out.bfw"
        assert tool.main([str(path), "-o", str(output)]) == 0
        assert output.read_bytes()[48:59] == b"tiles_panel"
        assert tool.main([str(path), "-o", str(output), "--description", "given"]) == 0
        assert output.read_bytes()[48:54] == b"given\0"
        path.write_bytes(b"not an elf")
        assert tool.main([str(path)]) == 1


def main() -> int:
    check_layout()
    check_regions()
    print("test_brick_firmware_image: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
