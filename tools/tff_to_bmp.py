
from PIL import Image, ImageDraw, ImageFont

import sys

FONT_WIDTH = 8
FONT_HEIGHT = 16
CHAR_COUNT = 256

if len(sys.argv) != 3:
    print("Usage: python3 font_converter.py input.ttf output.h")
    sys.exit(1)

ttf_path = sys.argv[1]
output_path = sys.argv[2]

font = ImageFont.truetype(ttf_path, 16)

with open(output_path, "w") as out:
    out.write("#pragma once\n")
    out.write("#include <stdint.h>\n\n")
    out.write("static const uint8_t font_bitmap[256][16] = {\n")

    for character in range(CHAR_COUNT):
        image = Image.new("1", (FONT_WIDTH, FONT_HEIGHT), 0)
        draw = ImageDraw.Draw(image)

        # Render the character into an 8x16 monochrome image.
        draw.text((0, -2), chr(character), font=font, fill=1)

        out.write("    {")

        for y in range(FONT_HEIGHT):
            byte = 0

            for x in range(FONT_WIDTH):
                if image.getpixel((x, y)):
                    byte |= 1 << (7 - x)

            out.write(f"0x{byte:02X}")

            if y != FONT_HEIGHT - 1:
                out.write(", ")

        out.write("},\n")

    out.write("};\n")

print(f"Generated {output_path}")
