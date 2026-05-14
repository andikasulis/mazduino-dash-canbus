#!/usr/bin/env python3

import re
import subprocess
import sys
import tempfile
from pathlib import Path


DIMENSION_RE = re.compile(r"//\s*'[^']+',\s*(\d+)x(\d+)px")
TYPE_RE = re.compile(r"const\s+(uint16_t|unsigned char)\s+\w+\s*\[\]\s*PROGMEM\s*=\s*\{", re.MULTILINE)
HEX_RE = re.compile(r"0x[0-9a-fA-F]+")


def rgb565_to_rgb888(value: int) -> tuple[int, int, int]:
    r = (value >> 11) & 0x1F
    g = (value >> 5) & 0x3F
    b = value & 0x1F
    return (
        (r << 3) | (r >> 2),
        (g << 2) | (g >> 4),
        (b << 3) | (b >> 2),
    )


def extract_metadata(text: str, path: Path) -> tuple[int, int, str]:
    dim_match = DIMENSION_RE.search(text)
    if not dim_match:
        raise ValueError(f"Missing image dimensions in {path}")

    type_match = TYPE_RE.search(text)
    if not type_match:
        raise ValueError(f"Unsupported bitmap declaration in {path}")

    width, height = map(int, dim_match.groups())
    data_type = type_match.group(1)
    return width, height, data_type


def extract_hex_values(text: str) -> list[int]:
    start = text.find("{")
    end = text.rfind("};")
    if start == -1 or end == -1 or end <= start:
        raise ValueError("Could not locate bitmap data block")
    data_block = text[start + 1:end]
    return [int(token, 16) for token in HEX_RE.findall(data_block)]


def write_ppm(path: Path, width: int, height: int, pixels: list[tuple[int, int, int]]) -> None:
    with path.open("wb") as handle:
        handle.write(f"P6\n{width} {height}\n255\n".encode("ascii"))
        for r, g, b in pixels:
            handle.write(bytes((r, g, b)))


def decode_rgb565(width: int, height: int, values: list[int], source: Path) -> list[tuple[int, int, int]]:
    expected = width * height
    if len(values) != expected:
        raise ValueError(f"{source} has {len(values)} pixels, expected {expected}")
    return [rgb565_to_rgb888(value) for value in values]


def decode_mono(width: int, height: int, values: list[int], source: Path) -> list[tuple[int, int, int]]:
    expected = (width * height + 7) // 8
    if len(values) != expected:
        raise ValueError(f"{source} has {len(values)} bytes, expected {expected}")

    pixels: list[tuple[int, int, int]] = []
    total_pixels = width * height
    for byte in values:
        for bit_index in range(7, -1, -1):
            bit = (byte >> bit_index) & 1
            shade = 0 if bit else 255
            pixels.append((shade, shade, shade))
            if len(pixels) == total_pixels:
                return pixels
    return pixels


def convert_one(source: Path, output_dir: Path) -> Path:
    text = source.read_text(encoding="utf-8")
    width, height, data_type = extract_metadata(text, source)
    values = extract_hex_values(text)

    if data_type == "uint16_t":
        pixels = decode_rgb565(width, height, values, source)
    elif data_type == "unsigned char":
        pixels = decode_mono(width, height, values, source)
    else:
        raise ValueError(f"Unsupported data type {data_type} in {source}")

    output_dir.mkdir(parents=True, exist_ok=True)
    target = output_dir / f"{source.stem}.png"

    with tempfile.TemporaryDirectory() as temp_dir:
        ppm_path = Path(temp_dir) / f"{source.stem}.ppm"
        write_ppm(ppm_path, width, height, pixels)
        subprocess.run(
            ["magick", str(ppm_path), str(target)],
            check=True,
        )

    return target


def main() -> int:
    repo_root = Path(__file__).resolve().parents[1]
    source_dir = repo_root / "src" / "splash_image"
    output_dir = repo_root / "src" / "splash_image_preview"

    converted: list[Path] = []
    for source in sorted(source_dir.glob("*.h")):
        converted.append(convert_one(source, output_dir))

    for path in converted:
        print(path.relative_to(repo_root))
    return 0


if __name__ == "__main__":
    sys.exit(main())
