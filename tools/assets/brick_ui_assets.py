#!/usr/bin/env python3
"""Generates the fonts, icons and images of a brick::ui application.

A TOML manifest lists what the application draws; the output is one C++ header
with the data in program memory and brick::ui::Font / brick::ui::Image objects
(libs/ui/include/brick/ui). Paths in the manifest are relative to it.

    namespace = "demo::assets"
    output    = "src/generated/ui_assets.h"

    [[font]]
    name   = "body"                   # kBody
    file   = "fonts/Inter.ttf"        # TrueType / OpenType, variable fonts too
    size   = 16                       # pixels per em
    weight = 500                      # variable fonts: the wght axis
    chars  = ["ascii", "polish", "marks", "°"]   # sets below, or the characters themselves
    min_space = 0.25                  # optional: the narrowest space, as a part of the size

    [[icon]]                          # an a4 mask drawn in any colour
    name   = "play"
    file   = "icons/play.svg"         # SVG (resvg-py) or PNG
    size   = 24
    stroke = 2.0                      # stroke icons (Lucide, Tabler): the SVG's stroke-width

    [[image]]
    name   = "logo"
    file   = "images/logo.png"
    format = "rgb565a8"               # rgb565, rgb565a8, a8, a4
    width  = 120                      # optional; the height keeps the proportion

Character sets: ascii, latin1, latin-ext-a, polish, marks, digits.
Masks of PNG files come from their transparency, or with mask = "dark" from
dark shapes on a light background (mask = "light" the other way round).
Requires Pillow; SVG files need resvg-py (both in requirements.txt).
"""
from __future__ import annotations

import argparse
import io
import re
import sys
import tomllib
from dataclasses import dataclass, field
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

CHARSETS = {
    "ascii": "".join(chr(code) for code in range(0x20, 0x7F)),
    "latin1": "".join(chr(code) for code in range(0xA0, 0x100) if code != 0xAD),
    "latin-ext-a": "".join(chr(code) for code in range(0x100, 0x180)),
    "polish": "ĄąĆćĘęŁłŃńÓóŚśŹźŻż",
    "marks": "–—‘’‚“”„•…€™−°×·",
    "digits": "0123456789",
}
DEFAULT_CHARS = ["ascii", "polish", "marks"]
SPACES = " \u00A0"  # what min_space widens: the space and the no-break space
FORMATS = ("a4", "a8", "rgb565", "rgb565a8")


class ManifestError(Exception):
    pass


def cpp_name(name: str) -> str:
    """'body_bold' -> 'kBodyBold'."""
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name):
        raise ManifestError(f"name {name!r}: letters, digits and _ only, starting with a letter")
    return "k" + "".join(part[:1].upper() + part[1:] for part in name.split("_") if part)


def characters(spec: list[str] | str) -> str:
    items = [spec] if isinstance(spec, str) else spec
    chars: set[str] = set()
    for item in items:
        chars.update(CHARSETS.get(item, item))
    if any(ord(char) > 0xFFFF for char in chars):
        raise ManifestError("characters above U+FFFF are not supported")
    return "".join(sorted(chars))


# --- pixels ---------------------------------------------------------------------------------------


def a4_bytes(mask: Image.Image) -> bytes:
    """4 bits per pixel, the left one in the high half, every row a whole number of bytes."""
    width, height = mask.size
    pixels = mask.load()
    data = bytearray()
    for y in range(height):
        for x in range(0, width, 2):
            left = (pixels[x, y] + 8) // 17
            right = (pixels[x + 1, y] + 8) // 17 if x + 1 < width else 0
            data.append(left << 4 | right)
    return bytes(data)


def rgb565(red: int, green: int, blue: int) -> int:
    return ((red * 31 + 127) // 255) << 11 | ((green * 63 + 127) // 255) << 5 | (blue * 31 + 127) // 255


def rgb565_bytes(image: Image.Image) -> bytes:
    data = bytearray()
    raw = image.convert("RGB").tobytes()
    for index in range(0, len(raw), 3):
        value = rgb565(raw[index], raw[index + 1], raw[index + 2])
        data += bytes((value & 0xFF, value >> 8))
    return bytes(data)


def render_svg(path: Path, width: int, height: int, stroke: float | None) -> Image.Image:
    try:
        import resvg_py
    except ImportError as error:  # pragma: no cover - depends on the environment
        raise ManifestError(f"{path}: SVG needs resvg-py (pip install -r requirements.txt)") from error
    text = path.read_text(encoding="utf-8")
    if stroke is not None:
        # The root's stroke-width, which stroke icon sets put there for every path.
        text, count = re.subn(r'(<svg\b[^>]*?\sstroke-width=")[^"]*(")', rf"\g<1>{stroke:g}\g<2>", text, count=1)
        if count == 0:
            text = re.sub(r"<svg\b", f'<svg stroke-width="{stroke:g}"', text, count=1)
    png = resvg_py.svg_to_bytes(svg_string=text, width=width, height=height)
    return Image.open(io.BytesIO(bytes(png))).convert("RGBA")


def load_picture(path: Path, width: int | None, height: int | None, stroke: float | None) -> Image.Image:
    if not path.is_file():
        raise ManifestError(f"{path}: no such file")
    if path.suffix.lower() in (".svg", ".svgz"):
        if width is None and height is None:
            raise ManifestError(f"{path}: an SVG needs a size")
        return render_svg(path, width or height, height or width, stroke)
    image = Image.open(path).convert("RGBA")
    if width is not None or height is not None:
        scale_w = width / image.width if width else height / image.height
        scale_h = height / image.height if height else scale_w
        size = (max(1, round(image.width * scale_w)), max(1, round(image.height * scale_h)))
        image = image.resize(size, Image.LANCZOS)
    return image


def mask_of(image: Image.Image, kind: str) -> Image.Image:
    if kind == "alpha":
        return image.getchannel("A")
    gray = image.convert("L")
    if kind == "dark":
        return Image.eval(gray, lambda value: 255 - value)
    if kind == "light":
        return gray
    raise ManifestError(f"mask {kind!r}: alpha, dark or light")


# --- assets ---------------------------------------------------------------------------------------


@dataclass
class Asset:
    name: str
    kind: str  # font or image
    declarations: list[str] = field(default_factory=list)
    size: int = 0
    note: str = ""


def array(name: str, data: bytes) -> list[str]:
    lines = [f"inline constexpr std::uint8_t {name}[] BRICK_PROGMEM = {{"]
    for index in range(0, len(data), 32):
        lines.append("    " + ", ".join(str(byte) for byte in data[index:index + 32]) + ",")
    if not data:
        lines.append("    0,")
    lines.append("};")
    return lines


def set_variation(face: ImageFont.FreeTypeFont, size: int, weight: int | None, path: Path) -> None:
    try:
        axes = face.get_variation_axes()
    except OSError:
        if weight is not None:
            raise ManifestError(f"{path}: weight given, but the font is not variable") from None
        return
    values = []
    for axis in axes:
        name = axis["name"].decode("ascii", "replace") if isinstance(axis["name"], bytes) else str(axis["name"])
        value = axis["default"]
        if name.lower() == "weight" and weight is not None:
            value = weight
        elif name.lower() in ("optical size", "optical_size", "opsz"):
            value = size
        values.append(min(max(value, axis["minimum"]), axis["maximum"]))
    face.set_variation_by_axes(values)


def min_space_pixels(entry: dict, size: int, path: Path) -> int:
    """The narrowest space in whole pixels, to the nearest one (a half goes up); 0 without min_space."""
    share = entry.get("min_space", 0)
    if isinstance(share, bool) or not isinstance(share, (int, float)) or not 0 <= share <= 1:
        raise ManifestError(f"{path}: min_space {share!r}: a part of the size, from 0 to 1")
    return int(size * share + 0.5)


def font_asset(entry: dict, base: Path) -> Asset:
    name = cpp_name(entry["name"])
    path = base / entry["file"]
    if not path.is_file():
        raise ManifestError(f"{path}: no such file")
    size = int(entry["size"])
    face = ImageFont.truetype(str(path), size)
    set_variation(face, size, entry.get("weight"), path)
    ascent, descent = face.getmetrics()
    line_height = ascent + descent
    if line_height > 255 or size > 200:
        raise ManifestError(f"{path}: size {size} is too big for one line")
    margin = size
    min_space = min_space_pixels(entry, size, path)

    def render(char: str) -> tuple[Image.Image, int]:
        advance = round(face.getlength(char))
        mask = Image.new("L", (advance + 2 * margin, line_height + 2 * margin), 0)
        ImageDraw.Draw(mask).text((margin, margin), char, font=face, fill=255)
        return mask, advance

    # A character the font lacks comes out as its .notdef glyph.
    missing_mask, _ = render("￿")
    missing = missing_mask.tobytes()
    glyphs, data, skipped = [], bytearray(), []
    for char in characters(entry.get("chars", DEFAULT_CHARS)):
        mask, advance = render(char)
        if char != " " and mask.tobytes() == missing:
            skipped.append(char)
            continue
        if char in SPACES:
            advance = max(advance, min_space)
        box = mask.getbbox()
        if box is None:
            glyphs.append((ord(char), 0, 0, 0, 0, advance, len(data)))
            continue
        cropped = mask.crop(box)
        if cropped.width > 255 or cropped.height > 255:
            raise ManifestError(f"{path}: glyph {char!r} is too big")
        glyphs.append((ord(char), cropped.width, cropped.height, box[0] - margin, box[1] - margin, advance, len(data)))
        data += a4_bytes(cropped)
    lines = array(f"{name}Data", bytes(data))
    lines.append(f"inline constexpr brick::ui::Glyph {name}Glyphs[] BRICK_PROGMEM = {{")
    for code, width, height, left, top, advance, offset in glyphs:
        lines.append(f"    {{ {offset}, 0x{code:04X}, {width}, {height}, {left}, {top}, {advance} }},")
    lines.append("};")
    lines.append(f"inline constexpr brick::ui::Font {name}{{ {name}Glyphs, {len(glyphs)}, {name}Data, "
                 f"{line_height}, {ascent} }};")
    note = f"{len(glyphs)} glyphs, line {line_height} px"
    if skipped:
        note += ", missing " + "".join(skipped)
    return Asset(name, "font", lines, len(data) + 12 * len(glyphs), note)


def image_asset(entry: dict, base: Path, icon: bool) -> Asset:
    name = cpp_name(entry["name"])
    path = base / entry["file"]
    size = entry.get("size")
    width = entry.get("width", size)
    height = entry.get("height", size)
    image_format = entry.get("format", "a4" if icon else "rgb565a8")
    if image_format not in FORMATS:
        raise ManifestError(f"{path}: format {image_format!r}: one of {', '.join(FORMATS)}")
    picture = load_picture(path, width, height, entry.get("stroke"))
    if picture.width > 0xFFFF // 2 or picture.height > 0xFFFF:
        raise ManifestError(f"{path}: too big")
    alpha_name = "nullptr"
    lines: list[str] = []
    if image_format in ("a4", "a8"):
        mask = mask_of(picture, entry.get("mask", "alpha" if picture.getextrema()[3][0] < 255 else "dark"))
        data = a4_bytes(mask) if image_format == "a4" else mask.tobytes()
        stride = (picture.width + 1) // 2 if image_format == "a4" else picture.width
        lines += array(f"{name}Pixels", data)
        total = len(data)
    elif image_format == "rgb565":
        background = Image.new("RGBA", picture.size, entry.get("background", "#000000"))
        data = rgb565_bytes(Image.alpha_composite(background, picture))
        stride = picture.width * 2
        lines += array(f"{name}Pixels", data)
        total = len(data)
    else:
        data = rgb565_bytes(picture)
        alpha = picture.getchannel("A").tobytes()
        stride = picture.width * 2
        lines += array(f"{name}Pixels", data) + array(f"{name}Alpha", alpha)
        alpha_name = f"{name}Alpha"
        total = len(data) + len(alpha)
    lines.append(f"inline constexpr brick::ui::Image {name}{{ {name}Pixels, {alpha_name}, {picture.width}, "
                 f"{picture.height}, {stride}, brick::ui::ImageFormat::{image_format} }};")
    return Asset(name, "image", lines, total, f"{picture.width}x{picture.height} {image_format}")


def generate(manifest_path: Path) -> tuple[Path, str, list[Asset]]:
    with manifest_path.open("rb") as file:
        manifest = tomllib.load(file)
    base = manifest_path.parent
    namespace = manifest.get("namespace", "assets")
    if not re.fullmatch(r"[A-Za-z_]\w*(::[A-Za-z_]\w*)*", namespace):
        raise ManifestError(f"namespace {namespace!r} is not a C++ namespace")
    if "output" not in manifest:
        raise ManifestError("output (the header to write) is missing")
    assets = [font_asset(entry, base) for entry in manifest.get("font", [])]
    assets += [image_asset(entry, base, True) for entry in manifest.get("icon", [])]
    assets += [image_asset(entry, base, False) for entry in manifest.get("image", [])]
    names = [asset.name for asset in assets]
    duplicates = sorted({name for name in names if names.count(name) > 1})
    if duplicates:
        raise ManifestError("names used twice: " + ", ".join(duplicates))
    out = [f"// Generated by tools/assets/brick_ui_assets.py from {manifest_path.name}; do not edit.",
           f"// {sum(asset.size for asset in assets)} bytes of program memory:"]
    out += [f"//   {asset.name:24} {asset.size:8}  {asset.note}" for asset in assets]
    out += ["#pragma once", "", "#include <cstdint>", "", '#include "brick/core/memory/ProgramMemory.h"',
            '#include "brick/ui/Font.h"', '#include "brick/ui/Image.h"', "", f"namespace {namespace}", "{", ""]
    for asset in assets:
        out += asset.declarations + [""]
    out += [f"}}  // namespace {namespace}", ""]
    return base / manifest["output"], "\n".join(out), assets


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--quiet", action="store_true", help="no summary")
    args = parser.parse_args(argv)
    try:
        output, content, assets = generate(args.manifest)
    except KeyError as error:
        print(f"brick_ui_assets: {args.manifest}: an entry lacks {error}", file=sys.stderr)
        return 1
    except (ManifestError, tomllib.TOMLDecodeError) as error:
        print(f"brick_ui_assets: {args.manifest}: {error}", file=sys.stderr)
        return 1
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.is_file() or output.read_text(encoding="utf-8") != content:
        output.write_text(content, encoding="utf-8", newline="\n")
    if not args.quiet:
        for asset in assets:
            print(f"{asset.name:24} {asset.size:8} B  {asset.note}")
        print(f"{'total':24} {sum(asset.size for asset in assets):8} B -> {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
