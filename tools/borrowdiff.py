#!/usr/bin/env python3
"""borrowdiff.py ON OFF [OUTDIR] - how far [Stereo] bBorrowRightEye's right eye is from the right eye drawn in full.

ON and OFF are two runs' dump folders (shots/dumps/NAME) made with [Debug] bDumpDepth=1 and DLSS off, one with bBorrowRightEye=1 and
one without, at the same place. Two runs differ anyway: grass and trees move in the wind and shadows move with the clock. So each eye's
difference is printed, the left eye's being the runs' own noise, and then the right eye's is scored only where the scene held still: where
the left eye's difference stays under 3 over 120 columns and 8 rows either side, which covers the shift between the eyes. borrow-mask.png
in ON says which pixels were borrowed. Writes error0.png and error1.png, four times the difference, to OUTDIR if given.
Needs numpy, and ImageMagick.
"""
import os, struct, subprocess, sys
import numpy as np


def read_bmp(p):
    d = open(p, 'rb').read()
    off = struct.unpack_from('<I', d, 10)[0]; w = struct.unpack_from('<i', d, 18)[0]; h = struct.unpack_from('<i', d, 22)[0]
    row = (w * 3 + 3) & ~3
    a = np.frombuffer(d[off:off + row * h], dtype=np.uint8).reshape(h, row)[:, :w * 3].reshape(h, w, 3)[::-1]
    return a[:, :, ::-1].astype(np.float32)   # RGB, top row first


def read_grey(p, w, h):
    raw = subprocess.run(['magick', p, '-filter', 'point', '-resize', f'{w}x{h}!', '-depth', '8', 'gray:-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, dtype=np.uint8).reshape(h, w)


def spread(e, rx, ry):
    """Each pixel's largest value within rx columns and ry rows."""
    m = e.copy()
    for dx in range(-rx, rx + 1, 4): m = np.maximum(m, np.roll(e, dx, axis=1))
    out = m.copy()
    for dy in range(-ry, ry + 1, 2): out = np.maximum(out, np.roll(m, dy, axis=0))
    return out


def stats(v):
    return f"mean {v.mean():.2f}, over 8 {(v > 8).mean() * 100:.2f}%, over 16 {(v > 16).mean() * 100:.2f}%, over 32 {(v > 32).mean() * 100:.2f}%"


def main(a):
    on, off = a[0], a[1]
    out = a[2] if len(a) > 2 else None
    err = []
    for eye in (0, 1):
        x = read_bmp(os.path.join(on, f'eye{eye}-colour.bmp')); y = read_bmp(os.path.join(off, f'eye{eye}-colour.bmp'))
        if x.shape != y.shape: sys.exit(f"eye {eye}: the two runs' pictures differ in size")
        e = np.abs(x - y).mean(axis=2)
        err.append(e)
        print(f"eye {eye}, all pixels: {stats(e)}")
        if out:
            os.makedirs(out, exist_ok=True)
            h, w = e.shape
            ppm = os.path.join(out, f'error{eye}.ppm')
            with open(ppm, 'wb') as f:
                f.write(f"P6\n{w} {h}\n255\n".encode()); f.write(np.repeat(np.clip(e * 4, 0, 255).astype(np.uint8)[..., None], 3, axis=2).tobytes())
            subprocess.run(['magick', ppm, '-resize', '1000x', os.path.join(out, f'error{eye}.png')], check=False)
            os.remove(ppm)
    mask_path = os.path.join(on, 'borrow-mask.png')
    if not os.path.exists(mask_path): sys.exit(f"{mask_path} not found: was ON run with bBorrowRightEye=1 and bDumpDepth=1?")
    h, w = err[1].shape
    m = read_grey(mask_path, w, h)   # 0 drawn, 110 borrowed sky, 255 borrowed
    still = spread(err[0], 120, 8) < 3
    print(f"borrowed {(m > 50).mean() * 100:.1f}% of the right eye, still {still.mean() * 100:.1f}%")
    for name, sel in (("still, borrowed", still & (m > 50)), ("still, borrowed, not sky", still & (m > 200)), ("still, drawn", still & (m <= 50))):
        print(f"{name}: {sel.mean() * 100:.1f}% of the eye, {stats(err[1][sel])}")
    print(f"the left eye on the same still pixels: {stats(err[0][still])}")


if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    main(sys.argv[1:])
