#!/usr/bin/env python3
"""Converts a TrueType font to C++ for src/SmoothFont.cpp: include/<name>.h and src/<name>.cpp.

Example (this made GitHubFonts.h and GitHubFonts.cpp, on Debian with fonts-nunito-sans and python3-pil):
  python3 tools/make_smooth_font.py GitHubFonts \
      "/usr/share/fonts/truetype/nunito-sans/NunitoSans-VariableFont_YTLC,opsz,wdth,wght.ttf" \
      numberFont:42:700 captionFont:20:600 smallFont:13:700 diffFont:34:700:+-0123456789,

Each font is name:size in pixels:weight (the weight needs a variable font). It contains ASCII 32-126, or only the
characters after the weight, to save flash. In that case "-" gets the shape of a minus sign, as wide as the "+".
"""
import sys
from pathlib import Path

from PIL import ImageFont

FIRST, LAST = 32, 126
PROJECT = Path(__file__).resolve().parent.parent
NOTICE = [
    "// Made by tools/make_smooth_font.py, do not edit.",
    "// Nunito Sans, Copyright 2016 The Nunito Sans Project Authors (https://github.com/Fonthausen/NunitoSans),",
    "// licensed under the SIL Open Font License, Version 1.1 (https://openfontlicense.org).",
    "",
]
NAMES = {" ": "space", "\\": "backslash"}  # these would not work at the end of a C++ comment


def convert(path, spec):
    name, size, weight, *only = spec.split(":")
    font = ImageFont.truetype(path, int(size))
    axes = [float(axis["default"] or 0) for axis in font.get_variation_axes()]  # Pillow's type allows None
    axes[0] = int(weight)
    font.set_variation_by_axes(axes)

    glyphs = []
    bitmap: list[int] = []
    ascent = descent = 0
    for code in range(FIRST, LAST + 1):
        char = chr(code)
        if only and char not in only[0]:
            glyphs.append((0, 0, 0, 0, 0, 0, char))
            continue
        shape = "\u2212" if only and char == "-" else char
        left, top, right, bottom = map(int, font.getbbox(shape, anchor="ls"))  # relative to the baseline
        width, height = right - left, bottom - top
        if char == " ":
            width = height = top = left = 0
        glyphs.append((len(bitmap), width, height, round(font.getlength(shape)), left, top, char))
        if char.isalnum() or char in ",;%":  # rarely used characters may be cut off a little
            ascent, descent = max(ascent, -top), max(descent, bottom)
        if width and height:
            mask, offset = font.getmask2(shape, mode="L", anchor="ls")
            assert mask.size == (width, height), (char, mask.size, width, height)
            alpha = [(mask.getpixel((x, y)) * 15 + 127) // 255 for y in range(height) for x in range(width)]
            alpha += [0] * (len(alpha) % 2)
            bitmap += [(a << 4) | b for a, b in zip(alpha[::2], alpha[1::2])]
    assert len(bitmap) < 65536

    out = [f"static const uint8_t {name}Bitmap[] PROGMEM = {{"]
    out += ["  " + "".join(f"{b}," for b in bitmap[i : i + 40]) for i in range(0, len(bitmap), 40)]
    out += ["};", f"static const SmoothGlyph {name}Glyphs[] PROGMEM = {{"]
    out += [f"  {{{o}, {w}, {h}, {a}, {l}, {t}}}, // {NAMES.get(c, c)}" for o, w, h, a, l, t, c in glyphs]
    out += ["};", f"const SmoothFont {name} = {{{name}Glyphs, {name}Bitmap, {ascent}, {ascent + descent}}};", ""]
    print(f"{name}: height {ascent + descent}, ascent {ascent}, {len(bitmap)} bytes")
    return out


def main():
    target, path, specs = sys.argv[1], sys.argv[2], sys.argv[3:]
    source = NOTICE + [f'#include "{target}.h"', ""]
    for spec in specs:
        source += convert(path, spec)

    guard = f"{target.upper()}_H"
    header = [f"#ifndef {guard}", f"#define {guard}", ""] + NOTICE + ['#include "SmoothFont.h"', ""]
    for spec in specs:
        name, size, *_ = spec.split(":")
        header.append(f"extern const SmoothFont {name}; // {size} px")
    header += ["", f"#endif // {guard}", ""]

    (PROJECT / "include" / f"{target}.h").write_text("\n".join(header), newline="\n")
    (PROJECT / "src" / f"{target}.cpp").write_text("\n".join(source).rstrip("\n") + "\n", newline="\n")


main()
