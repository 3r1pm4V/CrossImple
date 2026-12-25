#!/usr/bin/env python3
"""Unit tests for convert_dock_icons.py."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from PIL import Image, ImageDraw

from convert_dock_icons import (
    build_preview_sheet,
    convert_icon_file,
    load_and_flatten_rgba,
    pack_mask1_bytes,
    resize_and_threshold,
)


class ConvertDockIconsTests(unittest.TestCase):
    """Tests for 1-bit Mask1 PNG icon conversion."""

    def test_missing_file_raises(self) -> None:
        with self.assertRaises(FileNotFoundError):
            load_and_flatten_rgba(Path("nonexistent_icon_12345.png"))

    def test_corrupt_file_raises(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            bad = Path(tmp) / "bad.png"
            bad.write_bytes(b"not a valid png")
            with self.assertRaises(ValueError):
                load_and_flatten_rgba(bad)

    def test_transparent_flattened_to_white_and_margin_preserved(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "box.png"
            img = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
            draw = ImageDraw.Draw(img)
            draw.rectangle([8, 8, 55, 55], fill=(0, 0, 0, 255))
            img.save(src)

            converted = convert_icon_file("dock_test_32", src, size=32, margin=2, threshold=150)
            self.assertEqual(converted.bitmap.size, (32, 32))
            self.assertEqual(len(converted.packed_bytes), 128)

            # Top 2 rows and bottom 2 rows must remain pure white (0xFF)
            for y in (0, 1, 30, 31):
                row = converted.packed_bytes[y * 4 : (y + 1) * 4]
                self.assertEqual(row, b"\xff\xff\xff\xff")

            # Center pixel must be black ink (bit = 0)
            self.assertEqual(converted.bitmap.getpixel((16, 16)), 0)

    def test_pack_mask1_msb_first(self) -> None:
        img = Image.new("L", (8, 1), 255)
        img.putpixel((0, 0), 0)
        img.putpixel((7, 0), 0)
        packed = pack_mask1_bytes(img)
        # Bits 7 and 0 cleared -> 0b01111110 = 0x7E
        self.assertEqual(packed, b"\x7e")

    def test_preview_sheet_4x_size(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "dot.png"
            img = Image.new("RGBA", (32, 32), (255, 255, 255, 0))
            img.putpixel((16, 16), (0, 0, 0, 255))
            img.save(src)

            converted = convert_icon_file("dot", src)
            sheet = build_preview_sheet([converted], scale=4, cols=1)
            self.assertGreaterEqual(sheet.width, 128)
            self.assertGreaterEqual(sheet.height, 128)


if __name__ == "__main__":
    unittest.main()
