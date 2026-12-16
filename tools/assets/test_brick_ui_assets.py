#!/usr/bin/env python3
"""Tests of brick_ui_assets.py: python tools/assets/test_brick_ui_assets.py"""
from __future__ import annotations

import re
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
import brick_ui_assets as tool  # noqa: E402

ICON = """<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24"
  fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round">
  <path d="M4 12h16" />
</svg>
"""


class AssetTests(unittest.TestCase):
    def setUp(self) -> None:
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        # Pillow's own font (a TrueType font kept inside Pillow), without Polish letters.
        (self.root / "font.ttf").write_bytes(ImageFont.load_default(16).path.getvalue())
        (self.root / "line.svg").write_text(ICON, encoding="utf-8")
        picture = Image.new("RGBA", (4, 3), (0, 0, 0, 0))
        picture.putpixel((0, 0), (255, 0, 0, 255))
        picture.putpixel((1, 0), (0, 255, 0, 128))
        picture.save(self.root / "picture.png")

    def tearDown(self) -> None:
        self.directory.cleanup()

    def manifest(self, body: str) -> Path:
        path = self.root / "ui.toml"
        path.write_text('namespace = "demo::assets"\noutput = "out/ui_assets.h"\n' + body, encoding="utf-8")
        return path

    def test_font(self) -> None:
        path = self.manifest('[[font]]\nname = "body_text"\nfile = "font.ttf"\nsize = 16\nchars = ["ascii", "ą"]\n')
        output, content, assets = tool.generate(path)
        self.assertEqual(output, self.root / "out/ui_assets.h")
        self.assertIn("inline constexpr brick::ui::Font kBodyText{ kBodyTextGlyphs, 95,", content)
        self.assertIn("missing ą", assets[0].note)
        codes = [int(code, 16) for code in re.findall(r"\{ \d+, 0x([0-9A-F]{4}),", content)]
        self.assertEqual(codes, sorted(codes))
        self.assertEqual(codes[0], 0x20)
        self.assertNotIn(0x105, codes)

    def font_advances(self, size: int, extra: str = "") -> tuple[dict[int, int], str]:
        """The advance of every glyph by its code, and the header."""
        _, content, _ = tool.generate(self.manifest(
            f'[[font]]\nname = "body"\nfile = "font.ttf"\nsize = {size}\nchars = ["ascii"]\n{extra}'))
        glyphs = re.findall(r"\{ \d+, 0x([0-9A-F]{4}), \d+, \d+, -?\d+, -?\d+, (\d+) \},", content)
        return {int(code, 16): int(advance) for code, advance in glyphs}, content

    def test_min_space_widens_only_the_space(self) -> None:
        plain, _ = self.font_advances(16)
        wide, _ = self.font_advances(16, "min_space = 0.5\n")
        self.assertLess(plain[0x20], 8)
        self.assertEqual(wide, {**plain, 0x20: 8})

    def test_min_space_rounds_to_the_nearest_pixel(self) -> None:
        for size, expected in ((13, 7), (15, 8), (17, 9)):  # 6.5, 7.5 and 8.5 px: a half goes up
            self.assertEqual(self.font_advances(size, "min_space = 0.5\n")[0][0x20], expected)
        self.assertEqual(self.font_advances(16, "min_space = 0.45\n")[0][0x20], 7)  # 7.2 px

    def test_min_space_keeps_a_wider_space(self) -> None:
        _, plain = self.font_advances(16)
        for share in ("0", "0.05"):
            self.assertEqual(self.font_advances(16, f"min_space = {share}\n")[1], plain)

    def test_min_space_errors(self) -> None:
        for value in ("-0.1", "1.5", "4", "nan", "true", '"0.25"'):
            with self.subTest(value), self.assertRaises(tool.ManifestError):
                self.font_advances(16, f"min_space = {value}\n")

    def test_icon_from_svg(self) -> None:
        path = self.manifest('[[icon]]\nname = "line"\nfile = "line.svg"\nsize = 24\nstroke = 4\n')
        _, content, assets = tool.generate(path)
        self.assertIn("kLine{ kLinePixels, nullptr, 24, 24, 12, brick::ui::ImageFormat::a4 }", content)
        data = [int(value) for value in re.search(r"kLinePixels\[\] BRICK_PROGMEM = \{(.*?)\};", content,
                                                    re.S).group(1).replace(",", " ").split()]
        rows = [data[row * 12:(row + 1) * 12] for row in range(24)]
        # A horizontal line 4 units thick through the middle: rows 10..13 full in the middle.
        self.assertEqual(rows[11][6], 0xFF)
        self.assertEqual(rows[12][6], 0xFF)
        self.assertEqual(rows[2][6], 0)
        self.assertEqual(assets[0].size, 24 * 12)

    def test_images(self) -> None:
        path = self.manifest('[[image]]\nname = "picture"\nfile = "picture.png"\n'
                             '[[image]]\nname = "flat"\nfile = "picture.png"\nformat = "rgb565"\n'
                             '[[image]]\nname = "big"\nfile = "picture.png"\nformat = "a8"\nwidth = 8\n')
        _, content, _ = tool.generate(path)
        self.assertIn("kPicture{ kPicturePixels, kPictureAlpha, 4, 3, 8, brick::ui::ImageFormat::rgb565a8 }", content)
        self.assertIn("kPicturePixels[] BRICK_PROGMEM = {\n    0, 248, 224, 7,", content)  # red, green
        self.assertIn("kPictureAlpha[] BRICK_PROGMEM = {\n    255, 128, 0,", content)
        self.assertIn("kFlat{ kFlatPixels, nullptr, 4, 3, 8, brick::ui::ImageFormat::rgb565 }", content)
        self.assertIn("kBig{ kBigPixels, nullptr, 8, 6, 8, brick::ui::ImageFormat::a8 }", content)

    def test_errors(self) -> None:
        with self.assertRaises(tool.ManifestError):
            tool.generate(self.manifest('[[icon]]\nname = "x"\nfile = "nothing.svg"\nsize = 24\n'))
        with self.assertRaises(tool.ManifestError):
            tool.generate(self.manifest('[[icon]]\nname = "1x"\nfile = "line.svg"\nsize = 24\n'))
        with self.assertRaises(tool.ManifestError):
            tool.generate(self.manifest('[[icon]]\nname = "a"\nfile = "line.svg"\nsize = 24\n'
                                        '[[image]]\nname = "a"\nfile = "picture.png"\n'))
        with self.assertRaises(tool.ManifestError):
            tool.generate(self.manifest('[[image]]\nname = "a"\nfile = "picture.png"\nformat = "rgb888"\n'))

    def test_main_writes_once(self) -> None:
        path = self.manifest('[[icon]]\nname = "line"\nfile = "line.svg"\nsize = 16\n')
        self.assertEqual(tool.main([str(path), "--quiet"]), 0)
        header = self.root / "out/ui_assets.h"
        first = header.stat().st_mtime_ns
        self.assertEqual(tool.main([str(path), "--quiet"]), 0)
        self.assertEqual(header.stat().st_mtime_ns, first)
        self.assertEqual(tool.main([str(self.manifest("[[icon]]\nname = \"x\"\n")), "--quiet"]), 1)


if __name__ == "__main__":
    unittest.main()
