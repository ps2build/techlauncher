"""Rasterize the launcher fonts and button symbols into 4-bit glyph atlases, as C++ source files.

Usage: python -P tools/make_font_atlas.py
Run it from the project folder. It writes src/Assets/Font*.cpp.
"""

from PIL import Image, ImageDraw, ImageFont

FONT_FOLDER = "assets/fonts/ibm-plex-sans/"
OUTPUT_FOLDER = "src/Assets/"

# (symbol, font file, pixel size)
FONTS = [
    ("SMALL_FONT", "IBMPlexSans-Regular.ttf", 14),
    ("BODY_FONT", "IBMPlexSans-Regular.ttf", 16),
    ("BODY_STRONG_FONT", "IBMPlexSans-SemiBold.ttf", 16),
    ("TAB_FONT", "IBMPlexSans-Regular.ttf", 18),
    ("TAB_STRONG_FONT", "IBMPlexSans-SemiBold.ttf", 18),
    ("TITLE_FONT", "IBMPlexSans-SemiBold.ttf", 20),
    ("BADGE_FONT", "IBMPlexSans-SemiBold.ttf", 13),
    ("BADGE_SMALL_FONT", "IBMPlexSans-SemiBold.ttf", 12),
    ("DETAIL_FONT", "IBMPlexSans-Regular.ttf", 15),
    ("DETAIL_STRONG_FONT", "IBMPlexSans-SemiBold.ttf", 15),
    ("CAPTION_FONT", "IBMPlexSans-Regular.ttf", 13),
    ("HEADLINE_FONT", "IBMPlexSans-SemiBold.ttf", 28),
]

FIRST_CHARACTER = 32
GLYPH_COUNT = 95
ATLAS_WIDTH = 256
PADDING = 2

# Each symbol set uses a 12-unit grid, as on the design boards.
# (symbol, pixel size, stroke in grid units, line paths by character, circles by character)
SYMBOL_GRID = 12
SYMBOL_OVERSAMPLE = 8
SYMBOL_SETS = [
    (
        "SYMBOL_FONT",
        18,
        1.8,
        {
            "X": [[(2.5, 2.5), (9.5, 9.5)], [(9.5, 2.5), (2.5, 9.5)]],
            "T": [[(6, 2), (10.2, 9.5), (1.8, 9.5), (6, 2), (10.2, 9.5)]],
            "S": [[(2.5, 2.5), (9.5, 2.5), (9.5, 9.5), (2.5, 9.5), (2.5, 2.5), (9.5, 2.5)]],
        },
        {"O": ((6, 6), 4)},
    ),
    (
        "ICON_FONT",
        12,
        1.3,
        {
            "F": [[(1.5, 3), (5, 3), (6, 4.5), (10.5, 4.5), (10.5, 9.5), (1.5, 9.5), (1.5, 3), (5, 3)]],
            "E": [[(6, 1.5), (10.5, 6), (6, 10.5), (1.5, 6), (6, 1.5), (10.5, 6)]],
            "D": [[(3, 1.5), (7, 1.5), (9.5, 4), (9.5, 10.5), (3, 10.5), (3, 1.5), (7, 1.5)]],
        },
        {},
    ),
]


def next_power_of_two(value):
    power = 1
    while power < value:
        power *= 2
    return power


def empty_glyph(advance):
    return {"image": None, "width": 0, "height": 0, "offset_x": 0, "offset_y": 0, "advance": advance}


def rasterize_font(font):
    glyphs = []
    for code in range(FIRST_CHARACTER, FIRST_CHARACTER + GLYPH_COUNT):
        character = chr(code)
        left, top, right, bottom = font.getbbox(character)
        width, height = max(right - left, 0), max(bottom - top, 0)
        glyph = empty_glyph(round(font.getlength(character)))
        if width > 0 and height > 0:
            image = Image.new("L", (width, height), 0)
            ImageDraw.Draw(image).text((-left, -top), character, font=font, fill=255)
            glyph.update(image=image, width=width, height=height, offset_x=left, offset_y=top)
        glyphs.append(glyph)
    return glyphs


def rasterize_symbol(character, size, stroke_units, paths, circles):
    scale = size * SYMBOL_OVERSAMPLE / SYMBOL_GRID
    stroke = round(stroke_units * scale)
    canvas = size * SYMBOL_OVERSAMPLE
    image = Image.new("L", (canvas, canvas), 0)
    draw = ImageDraw.Draw(image)

    for path in paths.get(character, []):
        draw.line([(x * scale, y * scale) for x, y in path], fill=255, width=stroke, joint="curve")

    if character in circles:
        (x, y), radius = circles[character]
        outer = radius * scale + stroke / 2
        box = [x * scale - outer, y * scale - outer, x * scale + outer, y * scale + outer]
        draw.ellipse(box, outline=255, width=stroke)

    return image.resize((size, size), Image.LANCZOS)


def rasterize_symbols(size, stroke_units, paths, circles):
    glyphs = []
    for code in range(FIRST_CHARACTER, FIRST_CHARACTER + GLYPH_COUNT):
        character = chr(code)
        glyph = empty_glyph(size)
        if character in paths or character in circles:
            image = rasterize_symbol(character, size, stroke_units, paths, circles)
            glyph.update(image=image, width=size, height=size)
        glyphs.append(glyph)
    return glyphs


def pack(glyphs):
    x, y, row_height = PADDING, PADDING, 0
    for glyph in glyphs:
        if x + glyph["width"] + PADDING > ATLAS_WIDTH:
            x, y, row_height = PADDING, y + row_height + PADDING, 0
        glyph["x"], glyph["y"] = x, y
        x += glyph["width"] + PADDING
        row_height = max(row_height, glyph["height"])

    atlas = Image.new("L", (ATLAS_WIDTH, next_power_of_two(y + row_height + PADDING)), 0)
    for glyph in glyphs:
        if glyph["image"] is not None:
            atlas.paste(glyph["image"], (glyph["x"], glyph["y"]))
    return atlas


def pack_nibbles(atlas):
    levels = [value >> 4 for value in atlas.tobytes()]
    return bytes(levels[i] | (levels[i + 1] << 4) for i in range(0, len(levels), 2))


def file_name(symbol):
    return "Font" + "".join(part.capitalize() for part in symbol.replace("_FONT", "").split("_")) + ".cpp"


def write_source(symbol, line_height, ascent, glyphs, atlas):
    pixels = pack_nibbles(atlas)
    lines = [
        "// Generated by tools/make_font_atlas.py. Do not edit this file.",
        '#include "Assets/Fonts.h"',
        "",
        "namespace Assets",
        "{",
        "    namespace",
        "    {",
        "        constexpr Gs::Glyph GLYPHS[Gs::Font::GLYPH_COUNT] = {",
    ]
    for glyph in glyphs:
        lines.append("            {{{x}, {y}, {width}, {height}, {offset_x}, {offset_y}, {advance}}},".format(**glyph))
    lines += ["        };", "", f"        alignas(16) constexpr u8 PIXELS[{len(pixels)}] = {{"]
    for start in range(0, len(pixels), 24):
        row = ", ".join(f"0x{value:02X}" for value in pixels[start : start + 24])
        lines.append(f"            {row},")
    lines += [
        "        };",
        "    }",
        "",
        f"    const Gs::Font {symbol} = {{{atlas.width}, {atlas.height}, {line_height}, {ascent}, GLYPHS, PIXELS}};",
        "}",
        "",
    ]
    with open(OUTPUT_FOLDER + file_name(symbol), "w", encoding="utf-8", newline="\n") as output:
        output.write("\n".join(lines))
    print(f"{symbol}: {atlas.width}x{atlas.height}, line height {line_height}")


def main():
    for symbol, font_file, size in FONTS:
        font = ImageFont.truetype(FONT_FOLDER + font_file, size)
        ascent, descent = font.getmetrics()
        glyphs = rasterize_font(font)
        write_source(symbol, ascent + descent, ascent, glyphs, pack(glyphs))

    for symbol, size, stroke_units, paths, circles in SYMBOL_SETS:
        glyphs = rasterize_symbols(size, stroke_units, paths, circles)
        write_source(symbol, size, size, glyphs, pack(glyphs))


if __name__ == "__main__":
    main()
