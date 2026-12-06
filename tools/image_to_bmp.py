
from PIL import Image
import sys

if len(sys.argv) != 3:
    print("Usage: python3 image_converter.py input_image output.h")
    sys.exit(1)

input_path = sys.argv[1]
output_path = sys.argv[2]

# Open image and convert to RGB.
image = Image.open(input_path).convert("RGB")

width, height = image.size

with open(output_path, "w") as out:
    out.write("#pragma once\n")
    out.write("#include <stdint.h>\n\n")

    out.write(f"#define IMAGE_WIDTH {width}\n")
    out.write(f"#define IMAGE_HEIGHT {height}\n")
    out.write("#define IMAGE_CHANNELS 3\n\n")

    out.write(
        f"static const uint8_t image_bitmap[{height}][{width}][3] = {{\n"
    )

    for y in range(height):
        out.write("    {\n")

        for x in range(width):
            r, g, b = image.getpixel((x, y))

            out.write(f"        {{0x{r:02X}, 0x{g:02X}, 0x{b:02X}}}")

            if x != width - 1:
                out.write(",")

            out.write("\n")

        out.write("    }")

        if y != height - 1:
            out.write(",")

        out.write("\n")

    out.write("};\n")

print(f"Generated {output_path}")
print(f"Image size: {width}x{height}")
print("Format: RGB (24-bit color)")
