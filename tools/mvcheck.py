#!/usr/bin/env python3
"""mvcheck.py DUMPDIR [--composed] - how far the left eye's motion vectors, as borrowing gives them to the right eye, are from the right eye's own.

Reads eye0/eye1 -depth.raw, -motion.raw and -camera.txt from a dump made with [Debug] bDumpDepth=1 and [DLSS] on.

Without --composed (a run with borrowing off, so the right eye's vectors are the game's own): for every right pixel the left eye also
saw, the left eye's vector at the nearest left pixel (what the compose copies) against the right eye's, and the same with the
correction for the eyes' different places last frame and this: (right's previous - right's current) - (left's previous - left's
current) for that point, from each eye's camera. Also the camera-only prediction against the right eye's own, which checks the
convention (current with the second position from +0x210, previous with the third).

With --composed (a run with borrowing and the correction on): the right eye's composed vectors against the corrected prediction,
which checks the shader does what this does.

Vectors are as the game stores them: previous minus current, in fractions of the picture. Errors are printed in pixels.
Needs numpy, and PIL for the borrow mask (borrow-mask.png, which tools/testrun.sh keeps) that splits borrowed pixels from drawn.
"""
import os, struct, sys
import numpy as np

UNITS_PER_METRE = 70.0
FIRST_PERSON = 0.01


def read_depth(p):
    d = open(p, 'rb').read()
    magic, w, h, fmt = struct.unpack_from('<4I', d, 0)
    if magic != 0x315a474e: sys.exit(f"{p}: not an NGVR depth dump")
    return np.frombuffer(d[16:16 + w * h * 4], dtype='<f4').reshape(h, w).astype(np.float64)


def read_motion(p):
    d = open(p, 'rb').read()
    magic, w, h, fmt = struct.unpack_from('<4I', d, 0)
    if magic != 0x314d474e: sys.exit(f"{p}: not an NGVR motion dump")
    return np.frombuffer(d[16:16 + w * h * 4], dtype='<f2').reshape(h, w, 2).astype(np.float64)


def read_camera(p):
    c = {}
    for line in open(p):
        k, *v = line.split()
        if k in ('proj', 'viewproj', 'pos', 'current', 'previous'): c[k] = np.array([float(x) for x in v])
    for k in ('proj', 'viewproj', 'current', 'previous'): c[k] = c[k].reshape(4, 4)
    return c


def uv(clip):
    with np.errstate(divide='ignore', invalid='ignore'):
        return np.stack([(clip[:, 0] / clip[:, 3] + 1) * 0.5, (1 - clip[:, 1] / clip[:, 3]) * 0.5], axis=1)


def project(world, m, pos):
    rel = world - pos
    return np.concatenate([rel, np.ones((rel.shape[0], 1))], axis=1) @ m


def stats(name, err_px, dist_m):
    print(f"{name:<34} mean {err_px.mean():6.3f} px  95% {np.percentile(err_px, 95):6.3f}  max {err_px.max():7.3f}", end='')
    for lo, hi in ((0, 2), (2, 5), (5, 20), (20, np.inf)):
        b = (dist_m >= lo) & (dist_m < hi)
        if b.any(): print(f"  |{lo}-{hi} m: {err_px[b].mean():.3f}", end='')
    print()


def main(a):
    src = a[0]; composed = '--composed' in a
    dL = read_depth(os.path.join(src, 'eye0-depth.raw')); dR = read_depth(os.path.join(src, 'eye1-depth.raw'))
    mL = read_motion(os.path.join(src, 'eye0-motion.raw')); mR = read_motion(os.path.join(src, 'eye1-motion.raw'))
    cL = read_camera(os.path.join(src, 'eye0-camera.txt')); cR = read_camera(os.path.join(src, 'eye1-camera.txt'))
    h, w = dR.shape
    if mR.shape[:2] != (h, w) or mL.shape[:2] != dL.shape: sys.exit(f"motion {mR.shape[:2]} and depth {dR.shape} differ in size")
    print(f"eye {w}x{h}")
    for n, c in (('L', cL), ('R', cR)):
        p = c['pos']
        print(f"{n}: position {np.round(p[0:3], 2)}, current {np.round(p[3:6], 2)}, previous {np.round(p[6:9], 2)}: moved {np.linalg.norm(p[3:6] - p[6:9]):.2f} units")

    # Each right pixel's surface in the world, from the right eye's depth.
    ys, xs = np.mgrid[0:h, 0:w]
    sky = dR >= 1.0 - 1e-7
    nx = (xs + 0.5) / w * 2 - 1; ny = 1 - (ys + 0.5) / h * 2
    clip = np.stack([nx, ny, dR, np.ones_like(dR)], axis=-1).reshape(-1, 4)
    hR = clip @ np.linalg.inv(cR['viewproj'])
    with np.errstate(divide='ignore', invalid='ignore'):
        world = hR[:, :3] / hR[:, 3:4] + cR['pos'][0:3]
    # Where the left eye has it, and whether it saw it there.
    cl = project(world, cL['viewproj'], cL['pos'][0:3])
    luv = uv(cl)
    lx = np.floor(luv[:, 0] * w).astype(np.int64); ly = np.floor(luv[:, 1] * h).astype(np.int64)
    inside = (lx >= 0) & (lx < w) & (ly >= 0) & (ly < h) & (cl[:, 3] > 0)
    lxc = np.clip(lx, 0, w - 1); lyc = np.clip(ly, 0, h - 1)
    p22, p32, p23 = cL['proj'][2, 2], cL['proj'][3, 2], cL['proj'][2, 3]
    with np.errstate(divide='ignore', invalid='ignore'):
        zl = p32 / (dL[lyc, lxc] * p23 - p22)
    zexp = cl[:, 3] / p23
    # The first person is drawn squashed against the near plane (depth under fBorrowFirstPersonDepth, 0.01) and moves with the head; it's
    # never borrowed, so it's left out.
    world_px = (dR.reshape(-1) >= FIRST_PERSON) & (dL[lyc, lxc].reshape(-1) >= FIRST_PERSON)
    seen = inside & (np.abs(zl - zexp) < zexp * 0.01 + 0.7) & ~sky.reshape(-1) & world_px
    dist = (zexp / UNITS_PER_METRE)[seen]

    # The vectors.
    left = mL[lyc, lxc].reshape(-1, 2)[seen]
    right = mR.reshape(-1, 2)[seen]
    W = world[seen]
    camR = uv(project(W, cR['previous'], cR['pos'][6:9])) - uv(project(W, cR['current'], cR['pos'][3:6]))
    camL = uv(project(W, cL['previous'], cL['pos'][6:9])) - uv(project(W, cL['current'], cL['pos'][3:6]))
    fixed = left + camR - camL
    px = np.array([w, h], dtype=np.float64)
    e = lambda a, b: np.linalg.norm((a - b) * px, axis=1)
    print(f"right pixels the left eye saw: {seen.mean() * 100:.1f}% of the eye, {seen.sum()}")
    print(f"right eye's own vectors: mean length {np.linalg.norm(right * px, axis=1).mean():.3f} px")
    if composed:
        stats("composed against corrected", e(right, fixed), dist)
        stats("composed against the left's copy", e(right, left), dist)
        mask_path = os.path.join(src, 'borrow-mask.png')
        if os.path.exists(mask_path):
            from PIL import Image
            borrowed = (np.asarray(Image.open(mask_path).convert('L')) > 200).reshape(-1)[seen]
            print(f"borrowed, not sky: {borrowed.mean() * 100:.1f}% of those")
            stats("  borrowed: against corrected", e(right[borrowed], fixed[borrowed]), dist[borrowed])
            stats("  borrowed: against the left's copy", e(right[borrowed], left[borrowed]), dist[borrowed])
            stats("  drawn: against corrected", e(right[~borrowed], fixed[~borrowed]), dist[~borrowed])
    else:
        stats("the left's copy (borrowing now)", e(left, right), dist)
        stats("corrected", e(fixed, right), dist)
        stats("camera only, right eye", e(camR, right), dist)
        stats("camera only, left eye", e(camL, left), dist)


if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    main(sys.argv[1:])
