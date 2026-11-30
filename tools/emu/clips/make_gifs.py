#!/usr/bin/env python3
"""Turn raw 466x466 RGB frame dumps from companion_clips into animated GIFs.

    make_gifs.py <in.rgb> <out.gif> <fps> <label> [size]

Pillow only. Frames are scaled to `size` (default 360) and given a small caption
outside the round panel. One shared palette is built from the whole clip so the
small saturated cues (a berry, a heart) are not averaged away per frame.
"""
import sys
from PIL import Image, ImageDraw

W = 466
src, dst, fps, label = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
size = int(sys.argv[5]) if len(sys.argv) > 5 else 360
raw = open(src, "rb").read()
n = len(raw) // (W * W * 3)
frames = []
for i in range(n):
    im = Image.frombytes("RGB", (W, W), raw[i * W * W * 3:(i + 1) * W * W * 3])
    d = ImageDraw.Draw(im)
    d.text((10, 8), label, fill=(255, 255, 255))
    d.text((10, W - 20), "t=%4.1fs" % (i / fps), fill=(200, 200, 200))
    frames.append(im.resize((size, size), Image.LANCZOS))
# shared palette: sample every few frames, stacked into one tall image
step = max(1, n // 12)
sample = Image.new("RGB", (size, size * len(frames[::step])))
for k, f in enumerate(frames[::step]):
    sample.paste(f, (0, k * size))
pal = sample.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
out = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
out[0].save(dst, save_all=True, append_images=out[1:], duration=int(1000 / fps), loop=0, optimize=False, disposal=1)
print("%s: %d frames, %.1f s" % (dst, n, n / fps))
