#!/usr/bin/env python3
"""svgshape.py - the user's quest marker drawings (markers/*.svg) as polygon outlines for src/MarkerShapes.h.

Reads each SVG's <polygon points> and <path d> (straight lines only: M, L, H, V, Z, absolute or relative), takes every contour, and
places the whole shape in the marker picture's square (QuestMarkersLogic.h): its own bounds, not the artboard's, so the page size
doesn't matter; its height from v 0.14 to 0.86 (the picture's point, kPointBelowMiddle, at its bottom middle) and its width kept in
proportion, centred. The fill is even-odd, so an inner contour is a hole (the hollow marker's).

  python3 tools/svgshape.py > src/MarkerShapes.h
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHAPES = [("kFilledMarker", ROOT / "markers" / "filled-marker.svg"), ("kHollowMarker", ROOT / "markers" / "hollow-marker.svg")]
TOP, TIP = 0.14, 0.86


def contours_of_path(d):
    out, cur, x, y, start = [], [], 0.0, 0.0, None
    tokens = re.findall(r"[MmLlHhVvZz]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", d)
    i, cmd = 0, None
    while i < len(tokens):
        t = tokens[i]
        if re.fullmatch(r"[A-Za-z]", t):
            cmd = t
            i += 1
            if cmd in "Zz":
                if cur:
                    out.append(cur)
                cur = []
                if start:
                    x, y = start
                continue
        if cmd is None:
            raise ValueError("path data starts without a command")
        if cmd in "MmLl":
            nx, ny = float(tokens[i]), float(tokens[i + 1])
            i += 2
            if cmd.islower():
                nx, ny = x + nx, y + ny
            if cmd in "Mm":
                if cur:
                    out.append(cur)
                cur = []
                start = (nx, ny)
                cmd = "l" if cmd == "m" else "L"   # pairs after a moveto are linetos
            x, y = nx, ny
            cur.append((x, y))
        elif cmd in "Hh":
            v = float(tokens[i]); i += 1
            x = x + v if cmd == "h" else v
            cur.append((x, y))
        elif cmd in "Vv":
            v = float(tokens[i]); i += 1
            y = y + v if cmd == "v" else v
            cur.append((x, y))
        else:
            raise ValueError(f"unsupported path command {cmd}: straight lines only")
    if cur:
        out.append(cur)
    return out


def contours_of(svg):
    out = []
    for el in ET.parse(svg).getroot().iter():
        tag = el.tag.split("}")[-1]
        if tag == "polygon":
            nums = [float(v) for v in re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", el.get("points", ""))]
            out.append(list(zip(nums[0::2], nums[1::2])))
        elif tag == "path":
            out.extend(contours_of_path(el.get("d", "")))
    out = [[p for k, p in enumerate(c) if k == 0 or p != c[k - 1]] for c in out]
    out = [c[:-1] if len(c) > 1 and c[0] == c[-1] else c for c in out]
    return [c for c in out if len(c) >= 3]


def placed(contours):
    xs = [p[0] for c in contours for p in c]
    ys = [p[1] for c in contours for p in c]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    scale = (TIP - TOP) / (y1 - y0)
    if (x1 - x0) * scale > 0.96:   # a wide shape: its width fits instead, its bottom still on the point
        scale = 0.96 / (x1 - x0)
    cx = (x0 + x1) / 2
    return [[(0.5 + (x - cx) * scale, TIP - (y1 - y) * scale) for x, y in c] for c in contours]


def main():
    lines = ["// MarkerShapes.h - made by tools/svgshape.py from the user's drawings in markers/ (the user's own, kept in the repo). Don't edit:",
             "// run `python3 tools/svgshape.py > src/MarkerShapes.h` after changing them. Each shape's contours in the marker picture's u and v,",
             "// 0 to 1 across and down, its bottom middle at (0.5, 0.86); filled even-odd (QuestMarkersLogic.h Shape).",
             "#pragma once", "", "#include <array>", "", "namespace ngvr::markers", "{",
             "    struct Point { float u, v; };"]
    for name, svg in SHAPES:
        cs = placed(contours_of(svg))
        pts = [p for c in cs for p in c]
        lens = [len(c) for c in cs]
        lines.append(f"    // {svg.relative_to(ROOT).as_posix()}: {len(cs)} contour(s), {len(pts)} points")
        lines.append(f"    inline constexpr std::array<Point, {len(pts)}> {name}Points{{ {{")
        for k in range(0, len(pts), 4):
            lines.append("        " + " ".join(f"Point{{ {u:.5f}f, {v:.5f}f }}," for u, v in pts[k:k + 4]))
        lines.append("    } };")
        lines.append(f"    inline constexpr std::array<int, {len(lens)}> {name}Contours{{ {', '.join(map(str, lens))} }};")
    lines.append("}")
    sys.stdout.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
