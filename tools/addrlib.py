#!/usr/bin/env python3
"""addrlib.py - read meh321's Address Library database (version-X-Y-Z-0.bin) for Fallout 4.

Usage:
  addrlib.py FILE                 summary
  addrlib.py FILE ID [ID...]      offset of each ID (and the VA at the preferred base 0x140000000)
  addrlib.py FILE --rev OFFSET    IDs whose offset matches (hex offset or VA)
  addrlib.py FILE --dump > out.tsv

Format (F4SE's versionlibdb.h): little-endian u64 count, then count pairs of (u64 id, u64 offset).
"""
import re, struct, sys

def read_db(path):
    d = open(path, 'rb').read()
    count, = struct.unpack_from('<Q', d, 0)
    if 8 + count * 16 != len(d):
        raise SystemExit(f"{path}: {count} entries don't match the file size {len(d)}")
    ids = dict(struct.iter_unpack('<QQ', d[8:]))
    m = re.search(r'version-(\d+)-(\d+)-(\d+)-(\d+)', path)
    ver = tuple(map(int, m.groups())) if m else (0, 0, 0, 0)
    return 'Fallout4.exe', ver, 8, ids

def main(a):
    if not a: raise SystemExit(__doc__)
    name, ver, psize, ids = read_db(a[0])
    base = 0x140000000
    if len(a) == 1:
        offs = ids.values()
        print(f"{name} {'.'.join(map(str, ver))}: {len(ids)} IDs, offsets {min(offs):#x}..{max(offs):#x}, max ID {max(ids)}")
    elif a[1] == '--dump':
        for i in sorted(ids): print(f"{i}\t{ids[i]:#x}")
    elif a[1] == '--rev':
        want = int(a[2], 16); want = want - base if want >= base else want
        print([i for i, off in ids.items() if off == want] or f"no ID at {want:#x}")
    else:
        for s in a[1:]:
            i = int(s); off = ids.get(i)
            print(f"{i}\t{off:#x}\t{base + off:#x}" if off is not None else f"{i}\tmissing")

if __name__ == '__main__': main(sys.argv[1:])
