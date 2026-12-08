#!/usr/bin/env python3
"""Generate the synthetic test images for the image plugin host and
harness tests. Outputs into work/image-test/ by default (ignored);
regenerate any time with: python3 image/make-test-images.py [dir]"""
import binascii
import os
import struct
import sys
import zlib

from PIL import Image


def write_interlaced_png(path, im):
    """Manual Adam7 PNG (Pillow's save ignores interlace=1)."""
    w, h = im.size
    passes = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
              (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]
    raw = bytearray()
    px = im.load()
    for x0, y0, dx, dy in passes:
        y = y0
        while y < h:
            raw.append(0)  # filter: none
            x = x0
            while x < w:
                raw.extend(bytes(px[x, y]))
                x += dx
            y += dy

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", binascii.crc32(tag + data) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 1)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", ihdr))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw))))
        f.write(chunk(b"IEND", b""))


def quadrants(w, h):
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            if y < h // 2:
                px[x, y] = (255, 0, 0) if x < w // 2 else (0, 255, 0)
            else:
                px[x, y] = (0, 0, 255) if x < w // 2 else (255, 255, 0)
    return im


def gradient(w, h):
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = (x * 255 // (w - 1), y * 255 // (h - 1), 128)
    return im


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "work/image-test"
    os.makedirs(out, exist_ok=True)
    q = quadrants(320, 240)
    q.save(os.path.join(out, "quad.png"))
    q.save(os.path.join(out, "quad.bmp"))
    q.save(os.path.join(out, "quad.gif"))
    q.save(os.path.join(out, "quad.jpg"), quality=95)          # baseline
    q.save(os.path.join(out, "quad_prog.jpg"), quality=95, progressive=True)
    gradient(640, 480).save(os.path.join(out, "grad.jpg"), quality=92)
    gradient(640, 480).save(os.path.join(out, "grad.png"))
    quadrants(100, 80).save(os.path.join(out, "small.png"))    # fit-native
    quadrants(120, 480).save(os.path.join(out, "tall.png"))    # pillarbox fit
    q.convert("L").save(os.path.join(out, "gray.jpg"), quality=90)
    # Oversize dimensions (tiny compressed file): probe must reject.
    Image.new("RGB", (5000, 100), (10, 20, 30)).save(os.path.join(out, "huge.png"))
    # True Adam7-interlaced PNG (manual writer above).
    write_interlaced_png(os.path.join(out, "quad_interlaced.png"), q)
    # Palette PNG, RGBA PNG (alpha composite checks), 16-bit gray PNG.
    q.convert("P", palette=Image.ADAPTIVE, colors=4).save(os.path.join(out, "quad_pal.png"))
    rgba = Image.new("RGBA", (320, 240))
    rp = rgba.load()
    for yy in range(240):
        for xx in range(320):
            if yy < 120:
                rp[xx, yy] = (255, 0, 0, 255) if xx < 160 else (0, 255, 0, 128)
            else:
                rp[xx, yy] = (0, 0, 255, 255) if xx < 160 else (255, 255, 0, 0)
    rgba.save(os.path.join(out, "quad_rgba.png"))
    g16 = Image.new("I;16", (256, 256))
    gp = g16.load()
    for yy in range(256):
        for xx in range(256):
            gp[xx, yy] = (xx * 257)  # horizontal 0..65535 ramp
    g16.save(os.path.join(out, "gray16.png"))
    print(f"test images in {out}:")
    for name in sorted(os.listdir(out)):
        print(f"  {name} ({os.path.getsize(os.path.join(out, name))} B)")


if __name__ == "__main__":
    main()
