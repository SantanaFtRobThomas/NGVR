#!/usr/bin/env python3
"""warpeye.py DUMPDIR [OUTDIR] - what drawing only the left eye and warping it by depth would get wrong in the right eye.

Reads eye0/eye1-colour.bmp, -depth.raw and -camera.txt from a dump made with [Debug] bDumpDepth=1. For every right-eye
pixel it takes the right eye's own depth to find the surface, projects that surface into the left eye and asks:
  outside     the left eye's picture doesn't reach that far, so a warp has nothing to take there
  hidden      the left eye saw something nearer at that spot, so the surface was never drawn (a disocclusion hole)
  seen        the left eye drew it; the colour difference there is what a perfect warp still gets wrong (shine, glass,
              particles, fog, anything whose look depends on where you stand)
This is the best case for a warp: a real one has only the left eye's depth and has to guess where the holes are.
Prints the shares overall and by distance, and writes warped.png (holes magenta, outside cyan) and error.png.
Needs numpy, and ImageMagick for the PNGs.
"""
import os, struct, subprocess, sys
import numpy as np

UNITS_PER_METRE = 70.0


def read_bmp(p):
    d = open(p, 'rb').read()
    off = struct.unpack_from('<I', d, 10)[0]; w = struct.unpack_from('<i', d, 18)[0]; h = struct.unpack_from('<i', d, 22)[0]
    row = (w * 3 + 3) & ~3
    a = np.frombuffer(d[off:off + row * h], dtype=np.uint8).reshape(h, row)[:, :w * 3].reshape(h, w, 3)[::-1]
    return a[:, :, ::-1].astype(np.float32)   # RGB, top row first


def write_bmp(p, rgb):
    h, w, _ = rgb.shape
    row = (w * 3 + 3) & ~3
    out = bytearray(54 + row * h)
    struct.pack_into('<2sIHHI', out, 0, b'BM', len(out), 0, 0, 54)
    struct.pack_into('<IiiHHIIiiII', out, 14, 40, w, h, 1, 24, 0, row * h, 0, 0, 0, 0)
    bgr = np.clip(rgb, 0, 255).astype(np.uint8)[::-1, :, ::-1]
    for y in range(h):
        out[54 + y * row:54 + y * row + w * 3] = bgr[y].tobytes()
    open(p, 'wb').write(out)


def read_depth(p):
    d = open(p, 'rb').read()
    magic, w, h, fmt = struct.unpack_from('<4I', d, 0)
    if magic != 0x315a474e: sys.exit(f"{p}: not an NGVR depth dump")
    return np.frombuffer(d[16:16 + w * h * 4], dtype='<f4').reshape(h, w).astype(np.float64), fmt


def read_camera(p):
    c = {}
    for line in open(p):
        k, *v = line.split()
        if k in ('proj', 'viewproj', 'pos', 'up', 'right', 'forward'): c[k] = np.array([float(x) for x in v])
    c['proj'] = c['proj'].reshape(4, 4); c['viewproj'] = c['viewproj'].reshape(4, 4)
    return c


def view_z(d, proj):
    """Distance along the view axis from a depth value: row vectors, z_clip = P22 z + P32, w = P23 z."""
    p22, p32, p23 = proj[2, 2], proj[3, 2], proj[2, 3]
    with np.errstate(divide='ignore', invalid='ignore'):
        z = p32 / (d * p23 - p22)
    return np.where(d >= 1.0 - 1e-7, np.inf, z)


def main(a):
    src = a[0]; out = a[1] if len(a) > 1 else src
    colL = read_bmp(os.path.join(src, 'eye0-colour.bmp')); colR = read_bmp(os.path.join(src, 'eye1-colour.bmp'))
    dL, fmt = read_depth(os.path.join(src, 'eye0-depth.raw')); dR, _ = read_depth(os.path.join(src, 'eye1-depth.raw'))
    camL = read_camera(os.path.join(src, 'eye0-camera.txt')); camR = read_camera(os.path.join(src, 'eye1-camera.txt'))
    h, w = dR.shape
    if colR.shape[:2] != (h, w) or colL.shape[:2] != dL.shape: sys.exit(f"colour {colR.shape[:2]} and depth {dR.shape} differ in size: run with DLSS off")
    print(f"eye {w}x{h}, depth format {fmt}")
    pos = int(a[2]) if len(a) > 2 else 0   # which of the 12 floats from +0x210 start the eye position
    pL = camL['pos'][pos:pos + 3]; pR = camR['pos'][pos:pos + 3]
    print(f"eye positions L {np.round(pL, 2)} R {np.round(pR, 2)}, apart {np.linalg.norm(pR - pL):.2f} units = {np.linalg.norm(pR - pL) / UNITS_PER_METRE * 1000:.1f} mm")

    # Each right pixel's surface, in world space relative to the right eye.
    zR = view_z(dR, camR['proj'])
    sky = ~np.isfinite(zR)
    zc = np.where(sky, 1e7, zR)
    ys, xs = np.mgrid[0:h, 0:w]
    nx = (xs + 0.5) / w * 2 - 1; ny = 1 - (ys + 0.5) / h * 2
    dc = np.where(sky, 1.0, dR)
    wv = zc * camR['proj'][2, 3]
    clip = np.stack([nx * wv, ny * wv, dc * wv, wv], axis=-1).reshape(-1, 4)
    hR = clip @ np.linalg.inv(camR['viewproj'])
    rel = hR[:, :3] / hR[:, 3:4]
    world = rel + pR
    # ...and where the left eye has it.
    relL = world - pL
    cl = np.concatenate([relL, np.ones((relL.shape[0], 1))], axis=1) @ camL['viewproj']
    with np.errstate(divide='ignore', invalid='ignore'):
        ux = (cl[:, 0] / cl[:, 3] + 1) / 2 * w - 0.5
        uy = (1 - cl[:, 1] / cl[:, 3]) / 2 * h - 0.5
    zexp = cl[:, 3] / camL['proj'][2, 3]
    ux = ux.reshape(h, w); uy = uy.reshape(h, w); zexp = zexp.reshape(h, w)
    hl, wl = dL.shape
    outside = ~((ux > -0.5) & (ux < wl - 0.5) & (uy > -0.5) & (uy < hl - 0.5)) & ~sky
    ix = np.clip(np.floor(ux).astype(np.int64), 0, wl - 2); iy = np.clip(np.floor(uy).astype(np.int64), 0, hl - 2)
    zL = view_z(dL, camL['proj'])
    # Seen if any of the four nearest left pixels holds this surface: no nearer than 2% plus a centimetre.
    tol = zexp * 0.02 + 0.7
    seen = np.zeros((h, w), bool)
    for oy in (0, 1):
        for ox in (0, 1):
            zn = zL[iy + oy, ix + ox]
            seen |= ~(zn < zexp - tol)
    hidden = ~seen & ~outside & ~sky
    seen = seen & ~outside & ~sky
    # The colour a perfect warp would put there: the left eye's, sampled where the surface lands.
    fx = np.clip(ux - ix, 0, 1)[..., None]; fy = np.clip(uy - iy, 0, 1)[..., None]
    warped = (colL[iy, ix] * (1 - fx) * (1 - fy) + colL[iy, ix + 1] * fx * (1 - fy) + colL[iy + 1, ix] * (1 - fx) * fy + colL[iy + 1, ix + 1] * fx * fy)
    err = np.abs(warped - colR).mean(axis=2)
    total = h * w
    print(f"sky {sky.mean() * 100:.1f}%  outside {outside.mean() * 100:.2f}%  hidden {hidden.mean() * 100:.2f}%  seen {seen.mean() * 100:.1f}%")
    e = err[seen]
    print(f"where seen: colour error mean {e.mean():.2f} of 255; over 16: {(e > 16).mean() * 100:.2f}%  over 32: {(e > 32).mean() * 100:.2f}%  over 64: {(e > 64).mean() * 100:.2f}%")
    m = zR / UNITS_PER_METRE
    bands = [(0, 1), (1, 3), (3, 10), (10, 30), (30, 60), (60, 120), (120, np.inf)]
    print("distance m    share   hidden  outside  error>32")
    for lo, hi in bands:
        b = (m >= lo) & (m < hi) & ~sky
        n = b.sum()
        if n == 0: continue
        print(f"{lo:>4}-{hi:<6} {n / total * 100:6.2f}%  {hidden[b].mean() * 100:6.2f}%  {outside[b].mean() * 100:6.2f}%  {(err[b & seen] > 32).mean() * 100 if (b & seen).any() else 0:6.2f}%")
    for cut in (55, 113):
        print(f"past {cut} m, sky included: {((m >= cut) | sky).mean() * 100:.1f}% of the picture")
    pic = warped.copy()
    pic[hidden] = (255, 0, 255); pic[outside] = (0, 255, 255)
    os.makedirs(out, exist_ok=True)
    write_bmp(os.path.join(out, 'warped.bmp'), pic)
    write_bmp(os.path.join(out, 'error.bmp'), np.repeat(np.clip(err * 4, 0, 255)[..., None], 3, axis=2))
    write_bmp(os.path.join(out, 'real-right.bmp'), colR)
    for n in ('warped', 'error', 'real-right'):
        subprocess.run(['magick', os.path.join(out, n + '.bmp'), '-resize', '1000x', os.path.join(out, n + '.png')], check=False)
        os.remove(os.path.join(out, n + '.bmp'))


if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    main(sys.argv[1:])
