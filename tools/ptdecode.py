#!/usr/bin/env python3
# tools/ptdecode.py LOG [--all]: [Debug] sPixelTrace's lines from the image-space part on (all of them with --all), each hex value decoded by its format.
import re, struct, sys

def half(h):
    s = -1.0 if h & 0x8000 else 1.0
    e = (h >> 10) & 0x1f
    f = h & 0x3ff
    if e == 0: return s * f * 2.0 ** -24
    if e == 31: return float('nan') if f else s * float('inf')
    return s * (1 + f / 1024) * 2.0 ** (e - 15)

def small(bits, mb):
    e = (bits >> mb) & 0x1f
    m = bits & ((1 << mb) - 1)
    if e == 0: return m * 2.0 ** (-14 - mb)
    if e == 31: return float('nan') if m else float('inf')
    return (1 + m / (1 << mb)) * 2.0 ** (e - 15)

def decode(hexs, fmt):
    b = bytes.fromhex(hexs)
    if fmt == 26:
        v = struct.unpack('<I', b[:4])[0]
        return '(%.4g %.4g %.4g)' % (small(v & 0x7ff, 6), small((v >> 11) & 0x7ff, 6), small(v >> 22, 5))
    if fmt == 10:
        return '(%s)' % ' '.join('%.4g' % half(struct.unpack('<H', b[i:i + 2])[0]) for i in range(0, 8, 2))
    if fmt in (2,):
        return '(%s)' % ' '.join('%.4g' % struct.unpack('<f', b[i:i + 4])[0] for i in range(0, 16, 4))
    if fmt == 41:
        return '%.4g' % struct.unpack('<f', b[:4])[0]
    if fmt == 34:
        return '(%.4g %.4g)' % (half(struct.unpack('<H', b[0:2])[0]), half(struct.unpack('<H', b[2:4])[0]))
    if fmt in (28, 29, 87, 91):
        return '(%s)' % ' '.join(str(x) for x in b[:4])
    return hexs

fmts = {}
on = False
for line in open(sys.argv[1], errors='replace'):
    if 'pixeltrace:' not in line: continue
    m = re.search(r'(colour|depth) target ([0-9a-f]+): (\d+)x(\d+), format (\d+)', line)
    if m: fmts[m.group(2)[-4:].lstrip('0') or '0'] = int(m.group(5))
    if 'image-space next' in line: on = True
    if not on and '--all' not in sys.argv: continue
    t = line.split('pixeltrace: ', 1)[1].rstrip()
    t = re.sub(r'colour ([0-9a-f]+)=([0-9a-f]+)', lambda m: 'colour %s=%s' % (m.group(1), decode(m.group(2), fmts.get(m.group(1).lstrip('0') or '0', -1))), t)
    t = re.sub(r't(\d+) ([0-9a-f]+) (\d+)x(\d+) f(\d+)=([0-9a-f]+)', lambda m: 't%s %s %sx%s f%s=%s' % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5), decode(m.group(6), int(m.group(5)))), t)
    print(t[:900])
