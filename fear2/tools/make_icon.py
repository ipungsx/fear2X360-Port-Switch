#!/usr/bin/env python3
# fear2-nx - the Homebrew Menu icon (256x256 JPEG) with the build's version on it, so each NRO shows which one it is.
# An original design (title text on a dark red ground), no game artwork.
#
#   make_icon.py <version> <output.jpg>
# CMake runs it when it configures (fear2/CMakeLists.txt); needs Pillow and the DejaVu fonts.
import random
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONTS = "/usr/share/fonts/truetype/dejavu/"


def font(name, size):
    try:
        return ImageFont.truetype(FONTS + name, size)
    except OSError:
        return ImageFont.load_default()


def centred(draw, y, text, f, fill):
    w = draw.textlength(text, font=f)
    draw.text(((256 - w) / 2, y), text, font=f, fill=fill)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__ or "make_icon.py <version> <output.jpg>")
    version, out = sys.argv[1], sys.argv[2]
    rng = random.Random(2)  # the same grain every time

    im = Image.new("RGB", (256, 256))
    px = im.load()
    for y in range(256):
        for x in range(256):
            d = ((x - 128) ** 2 + (y - 110) ** 2) ** 0.5 / 181
            base = max(0.0, 1.0 - d)
            n = rng.randint(-10, 10)
            px[x, y] = (max(0, min(255, int(28 + 70 * base) + n)), max(0, int(4 + 6 * base) + n // 3), max(0, 6 + n // 3))
    # Scratches: thin dark streaks falling down the ground.
    streaks = Image.new("L", (256, 256), 0)
    sd = ImageDraw.Draw(streaks)
    for _ in range(70):
        x = rng.randint(0, 255)
        y = rng.randint(-40, 200)
        sd.line([(x, y), (x + rng.randint(-3, 3), y + rng.randint(20, 90))], fill=rng.randint(40, 110), width=1)
    streaks = streaks.filter(ImageFilter.GaussianBlur(0.6))
    im = Image.composite(Image.new("RGB", (256, 256), (8, 0, 0)), im, streaks)

    draw = ImageDraw.Draw(im)
    centred(draw, 48, "F.E.A.R. 2", font("DejaVuSans-Bold.ttf", 40), (238, 232, 226))
    centred(draw, 100, "PROJECT ORIGIN", font("DejaVuSans.ttf", 17), (215, 190, 185))
    # The NX badge.
    draw.rounded_rectangle([88, 136, 168, 176], radius=8, fill=(196, 30, 30))
    centred(draw, 139, "NX", font("DejaVuSans-Bold.ttf", 27), (255, 255, 255))
    # The version strip.
    draw.rectangle([0, 214, 255, 255], fill=(14, 10, 10))
    draw.line([(0, 214), (255, 214)], fill=(196, 30, 30), width=2)
    centred(draw, 222, f"v{version}", font("DejaVuSansMono-Bold.ttf", 22), (240, 240, 240))
    im.save(out, "JPEG", quality=92)


if __name__ == "__main__":
    main()
