#!/usr/bin/env python3
"""parallax.py LEFT.bmp RIGHT.bmp [BANDS] - the horizontal shift between two eye dumps, per band of rows.

Real stereo shifts near rows (the bottom) more than far ones (the horizon). A positive shift means the right eye's
content sits that many pixels to the LEFT of the left eye's (R[x] matches L[x+s]), which is correct stereo; negative
means the eyes are swapped or mirrored. A flat picture in both eyes shifts the same at every row. Needs numpy.
"""
import struct, sys
import numpy as np

def bmp(p):
    d = open(p, 'rb').read()
    off = struct.unpack_from('<I', d, 10)[0]; w = struct.unpack_from('<i', d, 18)[0]; h = struct.unpack_from('<i', d, 22)[0]
    row = (w * 3 + 3) & ~3
    a = np.frombuffer(d[off:off + row * h], dtype=np.uint8).reshape(h, row)[:, :w * 3].reshape(h, w, 3)[::-1].astype(np.float32)
    return a.mean(axis=2)

def best_shift(a, b, maxs=60):
    w = a.shape[1]; best = None
    for s in range(-maxs, maxs + 1):
        x, y = (a[:, s:], b[:, :w - s]) if s >= 0 else (a[:, :w + s], b[:, -s:])
        x = x - x.mean(); y = y - y.mean()
        c = (x * y).sum() / np.sqrt((x * x).sum() * (y * y).sum() + 1e-6)
        if best is None or c > best[1]: best = (s, c)
    return best

def main(a):
    L = bmp(a[0]); R = bmp(a[1]); bands = int(a[2]) if len(a) > 2 else 6
    h, w = L.shape
    print(f"{w}x{h}; mean abs difference {np.abs(L - R).mean():.2f}")
    print("band rows        shift(px) corr   (positive: the right eye's content is that far to the left, as it should be)")
    for i in range(bands):
        y0, y1 = i * h // bands, (i + 1) * h // bands
        s, c = best_shift(L[y0:y1], R[y0:y1])
        print(f"{i:<4} {y0:4d}-{y1:4d}   {s:+4d}      {c:.3f}")

if __name__ == '__main__': main(sys.argv[1:])
