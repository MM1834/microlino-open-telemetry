#!/usr/bin/env python3
"""Generate the two 240x240 RGB565 DualEye fun-screen assets."""

from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


ROOT = Path(__file__).resolve().parents[1]
PHOTO = ROOT / "build/dashboard/current/img/microlino.jpeg"
VECTOR_RENDER = Path("/private/tmp/microlino.svg.png")
OUTPUT = ROOT / "firmware/mot-display-c6/src/dualeye_fun_assets.h"
SIZE = 240


def circle_mask() -> Image.Image:
    mask = Image.new("L", (SIZE, SIZE), 0)
    ImageDraw.Draw(mask).ellipse((1, 1, SIZE - 2, SIZE - 2), fill=255)
    return mask


def prepare_photo() -> Image.Image:
    image = Image.open(PHOTO).convert("RGB")
    side = min(image.size)
    left = (image.width - side) // 2
    top = (image.height - side) // 2
    image = image.crop((left, top, left + side, top + side)).resize((SIZE, SIZE), Image.Resampling.LANCZOS)
    result = Image.new("RGB", (SIZE, SIZE), "black")
    result.paste(image, mask=circle_mask())
    return result


def prepare_vector() -> Image.Image:
    image = Image.open(VECTOR_RENDER).convert("RGBA")
    white = Image.new("RGBA", image.size, "white")
    difference = ImageChops.difference(image, white).convert("L")
    bbox = difference.point(lambda value: 255 if value > 12 else 0).getbbox()
    if not bbox:
        raise RuntimeError("Vector render contains no visible drawing")
    drawing = image.crop(bbox)
    drawing.thumbnail((208, 150), Image.Resampling.LANCZOS)
    result = Image.new("RGB", (SIZE, SIZE), (3, 12, 24))
    converted = Image.new("RGBA", drawing.size, (0, 0, 0, 0))
    pixels = []
    for red, green, blue, alpha in drawing.getdata():
        strength = 255 - min(red, green, blue)
        pixels.append((50, 210, 255, strength if alpha else 0))
    converted.putdata(pixels)
    result.paste(converted, ((SIZE - drawing.width) // 2, 48), converted)
    draw = ImageDraw.Draw(result)
    draw.text((SIZE // 2, 190), "MOT", anchor="mm", fill=(70, 225, 255), stroke_width=1)
    draw.text((SIZE // 2, 208), "MICROLINO OPEN TELEMETRY", anchor="mm", fill=(150, 180, 200))
    masked = Image.new("RGB", (SIZE, SIZE), "black")
    masked.paste(result, mask=circle_mask())
    return masked


def rgb565(image: Image.Image) -> list[int]:
    values = []
    for red, green, blue in image.convert("RGB").getdata():
        values.append(((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3))
    return values


def emit_array(name: str, values: list[int]) -> str:
    rows = []
    for offset in range(0, len(values), 16):
        rows.append("  " + ", ".join(f"0x{value:04X}" for value in values[offset:offset + 16]) + ",")
    return f"inline const uint16_t {name}[{len(values)}] PROGMEM = {{\n" + "\n".join(rows) + "\n};\n"


def main() -> None:
    photo = prepare_photo()
    vector = prepare_vector()
    OUTPUT.write_text(
        "#pragma once\n\n#include <Arduino.h>\n\n"
        + emit_array("kDualEyeMicrolinoPhoto", rgb565(photo))
        + "\n"
        + emit_array("kDualEyeMotVector", rgb565(vector)),
        encoding="utf-8",
    )
    preview = ROOT / "outputs/mot-display-dualeye"
    preview.mkdir(parents=True, exist_ok=True)
    photo.save(preview / "fun-left-photo.png")
    vector.save(preview / "fun-right-vector.png")


if __name__ == "__main__":
    main()
