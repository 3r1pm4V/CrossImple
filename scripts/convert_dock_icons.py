#!/usr/bin/env python3
"""Convert source PNG dock icons into 1-bit 32x32 Mask1 C headers and 4x preview sheets."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
from typing import Sequence

from PIL import Image, UnidentifiedImageError

DEFAULT_ICON_SIZE = 32
DEFAULT_MARGIN = 2
DEFAULT_THRESHOLD = 150
PREVIEW_SCALE = 4


@dataclass(frozen=True)
class ConvertedIcon:
    """Result of converting a single PNG icon to 1-bit 32x32 Mask1."""

    name: str
    source_path: Path
    bitmap: Image.Image
    packed_bytes: bytes


def load_and_flatten_rgba(path: Path) -> Image.Image:
    """Load an image file and composite transparency onto a solid white background.

    Raises:
        FileNotFoundError: If ``path`` does not exist.
        ValueError: If the file cannot be decoded as a valid image.
    """
    if not path.is_file():
        raise FileNotFoundError(f"Icon source file not found: {path}")
    try:
        with Image.open(path) as raw:
            rgba = raw.convert("RGBA")
    except (UnidentifiedImageError, OSError) as exc:
        raise ValueError(f"Corrupt or unreadable icon file '{path}': {exc}") from exc

    white_bg = Image.new("RGBA", rgba.size, (255, 255, 255, 255))
    white_bg.paste(rgba, mask=rgba.split()[3])
    return white_bg.convert("L")


def crop_ink_bbox(gray: Image.Image, white_cutoff: int = 250) -> Image.Image:
    """Crop a grayscale image to the tight bounding box of non-white pixels."""
    mask = gray.point(lambda p: 255 if p < white_cutoff else 0, mode="1")
    bbox = mask.getbbox()
    if bbox is None:
        return gray
    return gray.crop(bbox)


def resize_and_threshold(
    gray: Image.Image,
    size: int = DEFAULT_ICON_SIZE,
    margin: int = DEFAULT_MARGIN,
    threshold: int = DEFAULT_THRESHOLD,
) -> Image.Image:
    """Resize preserving aspect ratio with Lanczos, center with margin, and threshold."""
    if not (0 <= threshold <= 255):
        raise ValueError(f"Threshold must be in 0..255, got {threshold}")
    if margin * 2 >= size:
        raise ValueError(f"Margin {margin} is too large for icon size {size}")

    inner = size - margin * 2
    cropped = crop_ink_bbox(gray)
    src_w, src_h = cropped.size
    if src_w <= 0 or src_h <= 0:
        raise ValueError("Icon has invalid dimensions after cropping")

    scale = min(inner / src_w, inner / src_h)
    new_w = max(1, round(src_w * scale))
    new_h = max(1, round(src_h * scale))
    resized = cropped.resize((new_w, new_h), Image.Resampling.LANCZOS)

    canvas = Image.new("L", (size, size), 255)
    offset_x = (size - new_w) // 2
    offset_y = (size - new_h) // 2
    canvas.paste(resized, (offset_x, offset_y))

    # Fixed threshold, no dithering: 0 = black ink, 255 = white background
    return canvas.point(lambda p: 0 if p < threshold else 255, mode="L")


def pack_mask1_bytes(binary_gray: Image.Image) -> bytes:
    """Pack a 1-bit-thresholded grayscale image into Mask1 row-major MSB-first bytes (0 = ink)."""
    width, height = binary_gray.size
    if width % 8 != 0:
        raise ValueError(f"Icon width must be a multiple of 8, got {width}")
    pixels = list(binary_gray.getdata())
    packed = bytearray()
    for y in range(height):
        row_offset = y * width
        for x_byte in range(width // 8):
            byte_val = 0xFF
            for bit in range(8):
                if pixels[row_offset + x_byte * 8 + bit] == 0:
                    byte_val &= ~(1 << (7 - bit))
            packed.append(byte_val)
    return bytes(packed)


def convert_icon_file(
    name: str,
    path: Path,
    size: int = DEFAULT_ICON_SIZE,
    margin: int = DEFAULT_MARGIN,
    threshold: int = DEFAULT_THRESHOLD,
) -> ConvertedIcon:
    """Convert one PNG file into a 32x32 1-bit Mask1 icon."""
    gray = load_and_flatten_rgba(path)
    binary = resize_and_threshold(gray, size=size, margin=margin, threshold=threshold)
    packed = pack_mask1_bytes(binary)
    return ConvertedIcon(name=name, source_path=path, bitmap=binary, packed_bytes=packed)


def build_preview_sheet(
    icons: Sequence[ConvertedIcon],
    scale: int = PREVIEW_SCALE,
    cols: int = 5,
) -> Image.Image:
    """Render an enlarged (4x) pixel-exact preview grid for visual inspection."""
    if not icons:
        raise ValueError("Cannot build preview sheet from empty icon list")

    icon_w, icon_h = icons[0].bitmap.size
    zoomed_w = icon_w * scale
    zoomed_h = icon_h * scale
    pad_x = 20
    pad_y = 20
    label_h = 28
    cell_w = zoomed_w + pad_x * 2
    cell_h = zoomed_h + pad_y + label_h

    rows = (len(icons) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell_w, rows * cell_h), (245, 245, 245))

    from PIL import ImageDraw

    draw = ImageDraw.Draw(sheet)
    for idx, item in enumerate(icons):
        col = idx % cols
        row = idx // cols
        cx = col * cell_w
        cy = row * cell_h
        draw.rectangle([cx + 4, cy + 4, cx + cell_w - 5, cy + cell_h - 5], outline=(200, 200, 200), fill=(255, 255, 255))
        zoomed = item.bitmap.convert("RGB").resize((zoomed_w, zoomed_h), Image.Resampling.NEAREST)
        ix = cx + pad_x
        iy = cy + 12
        sheet.paste(zoomed, (ix, iy))
        draw.rectangle([ix - 1, iy - 1, ix + zoomed_w, iy + zoomed_h], outline=(180, 180, 180))
        label = f"{item.name}\n({item.source_path.stem.replace('_Fxsj', '')})"
        draw.text((cx + 12, iy + zoomed_h + 6), label, fill=(0, 0, 0))

    return sheet


def format_c_header(icons: Sequence[ConvertedIcon]) -> str:
    """Format converted icons as a C++ header using freeink::Icon structs."""
    lines = [
        "#pragma once",
        "#include <Icon.h>",
        "#include <cstdint>",
        "",
    ]
    for item in icons:
        w, h = item.bitmap.size
        stride = w // 8
        lines.append(f"// Source: {item.source_path.name}")
        lines.append(f"static const uint8_t {item.name}_bits[] = {{")
        for y in range(h):
            row_bytes = item.packed_bytes[y * stride : (y + 1) * stride]
            hex_row = ", ".join(f"0x{b:02X}" for b in row_bytes)
            comma = "," if y < h - 1 else ""
            lines.append(f"  {hex_row}{comma}")
        lines.append("};")
        lines.append(f"static const freeink::Icon {item.name} = {{{w}, {h}, 16, {item.name}_bits}};")
        lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--src-dir", type=Path, required=True, help="Directory containing source PNG icons")
    parser.add_argument("--preview-out", type=Path, required=True, help="Output path for 4x preview PNG")
    parser.add_argument("--header-out", type=Path, default=None, help="Optional C++ header output path")
    parser.add_argument("--threshold", type=int, default=DEFAULT_THRESHOLD, help="1-bit threshold (128-180)")
    args = parser.parse_args()

    if not args.src_dir.is_dir():
        raise FileNotFoundError(f"Source directory not found: {args.src_dir}")

    png_files = sorted(args.src_dir.glob("*.png"))
    if not png_files:
        raise FileNotFoundError(f"No PNG files found in {args.src_dir}")

    converted = [
        convert_icon_file(p.stem.replace("_Fxsj", ""), p, threshold=args.threshold) for p in png_files
    ]
    sheet = build_preview_sheet(converted, scale=PREVIEW_SCALE, cols=9)
    args.preview_out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(args.preview_out)
    print(f"Wrote 4x preview ({len(converted)} icons) to {args.preview_out}")

    if args.header_out is not None:
        args.header_out.parent.mkdir(parents=True, exist_ok=True)
        args.header_out.write_text(format_c_header(converted), encoding="utf-8")
        print(f"Wrote header to {args.header_out}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
