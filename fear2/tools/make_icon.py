#!/usr/bin/env python3
# fear2-nx - the Homebrew Menu icon (256x256 JPEG) with the build's version on it.
# When a dumped default.xex image (image.bin) is provided, extracts the Xbox 360 title icon PNG from its
# embedded XDBF resource (entry namespace 5, id 0x8000); otherwise falls back to procedural artwork so no
# copyrighted game art is committed to the repository.
#
#   make_icon.py <version> <output.jpg> [image.bin]
# CMake runs it when it configures (fear2/CMakeLists.txt); needs Pillow and the DejaVu fonts.
import io
import os
import random
import struct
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


def extract_xex_title_icon(image_path):
    """Extract the Xbox 360 title icon PNG (XDBF namespace 5, id 0x8000) from a dumped XEX image."""
    if not image_path or not os.path.isfile(image_path):
        return None
    data = open(image_path, "rb").read()
    off = 0
    best_png = None
    while True:
        idx = data.find(b"XDBF", off)
        if idx == -1 or idx + 24 > len(data):
            break
        off = idx + 4
        magic, version, entry_max, entry_cnt, free_max, free_cnt = struct.unpack_from(">4sIIIII", data, idx)
        if version != 0x00010000 or entry_cnt == 0 or entry_cnt > entry_max or entry_max > 4096:
            continue
        entries_off = idx + 24
        data_base = entries_off + entry_max * 18 + free_max * 8
        if data_base >= len(data):
            continue
        for i in range(entry_cnt):
            ns, eid, eoff, esize = struct.unpack_from(">HQII", data, entries_off + i * 18)
            if ns != 2 or esize < 8:  # namespace 2 = XDBF Image
                continue
            pos = data_base + eoff
            if pos + esize > len(data):
                continue
            blob = data[pos : pos + esize]
            if not blob.startswith(b"\x89PNG\r\n\x1a\n"):
                continue
            if eid == 0x8000:  # XDBF Title Icon
                return blob
            if best_png is None:
                best_png = blob
    return best_png


def make_fallback_bg():
    rng = random.Random(2)  # the same grain every time
    im = Image.new("RGB", (256, 256))
    px = im.load()
    for y in range(256):
        for x in range(256):
            d = ((x - 128) ** 2 + (y - 110) ** 2) ** 0.5 / 181
            base = max(0.0, 1.0 - d)
            n = rng.randint(-10, 10)
            px[x, y] = (
                max(0, min(255, int(28 + 70 * base) + n)),
                max(0, int(4 + 6 * base) + n // 3),
                max(0, 6 + n // 3),
            )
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
    draw.rounded_rectangle([88, 136, 168, 176], radius=8, fill=(196, 30, 30))
    centred(draw, 139, "NX", font("DejaVuSans-Bold.ttf", 27), (255, 255, 255))
    return im


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__ or "make_icon.py <version> <output.jpg> [image.bin]")
    version, out = sys.argv[1], sys.argv[2]
    image_path = sys.argv[3] if len(sys.argv) == 4 else None

    png_bytes = extract_xex_title_icon(image_path)
    if png_bytes:
        src = Image.open(io.BytesIO(png_bytes)).convert("RGBA")
        im = src.resize((256, 256), Image.Resampling.LANCZOS).convert("RGB")
        draw = ImageDraw.Draw(im)
        f = font("DejaVuSansMono-Bold.ttf", 16)
        label = f"v{version}"
        tw = int(draw.textlength(label, font=f))
        pad_x, pad_y = 8, 4
        x1, y0 = 250, 6
        x0, y1 = x1 - tw - pad_x * 2, y0 + 18 + pad_y * 2
        draw.rounded_rectangle([x0, y0, x1, y1], radius=5, fill=(14, 10, 10), outline=(196, 30, 30), width=2)
        draw.text((x0 + pad_x, y0 + pad_y), label, font=f, fill=(240, 240, 240))
    else:
        im = make_fallback_bg()
        draw = ImageDraw.Draw(im)
        draw.rectangle([0, 214, 255, 255], fill=(14, 10, 10))
        draw.line([(0, 214), (255, 214)], fill=(196, 30, 30), width=2)
        centred(draw, 222, f"v{version}", font("DejaVuSansMono-Bold.ttf", 22), (240, 240, 240))
    im.save(out, "JPEG", quality=92)


if __name__ == "__main__":
    main()
