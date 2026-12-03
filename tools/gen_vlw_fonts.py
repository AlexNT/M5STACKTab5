#!/usr/bin/env python3
"""Генератор згладжених шрифтів VLW для M5GFX з TTF, з кирилицею.

Навіщо: вбудовані шрифти M5GFX або без українських літер, або растрові й малі.
VLW (формат Processing) M5GFX вміє малювати зі згладжуванням напряму з масиву
у flash: M5Canvas::loadFont(const uint8_t*).

Формат VLW (усі числа 32-бітні big-endian):
  заголовок, 6 чисел: кількість гліфів, версія (11), розмір шрифту, 0, ascent, descent;
  на кожен гліф 7 чисел: код Unicode, висота, ширина, крок по x (xAdvance),
    dY (від базової лінії до верху гліфа, вгору додатний), dX (лівий відступ), 0;
  далі растри гліфів по черзі, байт на піксель (0..255, прозорість), рядок за рядком.
Гліфи мають іти за зростанням коду: M5GFX шукає символ двійковим пошуком.

Рендер через Pillow (у ньому вбудований FreeType), окремий freetype-py не потрібен.
Запуск з кореня проєкту:
    python tools/gen_vlw_fonts.py
Результат: include/fonts/*.h (вручну не редагувати).
"""
from pathlib import Path
import struct

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
TTF_BOLD = ROOT / "tools" / "fonts" / "DejaVuSans-Bold.ttf"
OUT_DIR = ROOT / "include" / "fonts"

# ASCII, знак градуса, лапки-ялинки, апостроф і український алфавіт.
# Російських ы э ъ ё навмисно немає: OWM з lang=ua їх не повертає.
TEXT_CHARS = (
    [chr(c) for c in range(0x20, 0x7F)]
    + ["°", "«", "»", "№", "’", "·", "±"]
    + [chr(c) for c in range(0x0410, 0x0450)]          # А..я
    + ["Є", "І", "Ї", "є", "і", "ї", "Ґ", "ґ"]
)
# Великий шрифт лише для чисел (температура, годинник): економить flash.
DIGIT_CHARS = list(" 0123456789.,-+:%°")

# (ім'я масиву, розмір у пікселях, набір символів)
FONTS = [
    ("FontDV18", 18, TEXT_CHARS),
    ("FontDV24", 24, TEXT_CHARS),
    ("FontDV32", 32, TEXT_CHARS),
    ("FontDV48", 48, TEXT_CHARS),
    ("FontDV96", 96, DIGIT_CHARS),
]


def render_glyph(font: ImageFont.FreeTypeFont, ch: str):
    """Повертає (ширина, висота, xAdvance, dY, dX, байти растра) одного символу."""
    advance = int(round(font.getlength(ch)))
    left, top, right, bottom = font.getbbox(ch, anchor="ls")  # відносно базової лінії
    w, h = right - left, bottom - top
    if w <= 0 or h <= 0:
        return 0, 0, advance, 0, 0, b""
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).text((-left, -top), ch, font=font, fill=255, anchor="ls")
    return w, h, advance, -top, left, img.tobytes()


def build_vlw(size: int, chars) -> bytes:
    font = ImageFont.truetype(str(TTF_BOLD), size)
    ascent, descent = font.getmetrics()
    chars = sorted(set(chars), key=ord)
    glyphs = [(ord(c),) + render_glyph(font, c) for c in chars]
    out = bytearray(struct.pack(">6i", len(glyphs), 11, size, 0, ascent, descent))
    for code, w, h, adv, dy, dx, _ in glyphs:
        out += struct.pack(">7i", code, h, w, adv, dy, dx, 0)
    for g in glyphs:
        out += g[6]
    return bytes(out)


def write_header(name: str, size: int, data: bytes):
    lines = [
        "// Згенеровано tools/gen_vlw_fonts.py, вручну не редагувати.",
        f"// DejaVu Sans Bold {size} px, формат VLW для M5GFX (loadFont). Ліцензія шрифту: tools/fonts/LICENSE_DEJAVU.",
        "#pragma once",
        "#include <stdint.h>",
        "",
        f"// {len(data)} байт",
        f"static const uint8_t {name}[] = {{",
    ]
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join(f"0x{b:02X}" for b in data[i:i + 24]) + ",")
    lines.append("};")
    path = OUT_DIR / f"{name.lower()}.h"
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"{path.name}: {len(data)} байт")


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, size, chars in FONTS:
        write_header(name, size, build_vlw(size, chars))


if __name__ == "__main__":
    main()
