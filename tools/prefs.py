#!/usr/bin/env python3
"""prefs.py - read or set keys in the game's Fallout4Prefs.ini (in the Proton prefix), for test runs.

  prefs.py get Display "iSize W"
  prefs.py set Display "iSize W" 2624 Display "iSize H" 2860 Display iPresentInterval 0
  prefs.py restore            put back the backup made by the first 'set'

The first 'set' keeps a copy as Fallout4Prefs.ini.ngvr-backup next to the file; 'restore' copies it back.
"""
import re, shutil, sys
from pathlib import Path

PREFS = Path('/run/media/callum/gam/steamapps/compatdata/377160/pfx/drive_c/users/steamuser/Documents/My Games/Fallout4/Fallout4Prefs.ini')
BACKUP = PREFS.with_suffix('.ini.ngvr-backup')

def load():
    with open(PREFS, encoding='utf-8', errors='replace', newline='') as f: text = f.read()   # newline='': keep the game's CRLF
    return text, '\r\n' if '\r\n' in text else '\n'

def find(lines, section, key):
    cur = None
    for i, l in enumerate(lines):
        m = re.match(r'\s*\[(.+?)\]', l)
        if m: cur = m.group(1).lower(); continue
        if cur == section.lower():
            m = re.match(r'\s*([^=;#]+?)\s*=\s*(.*)$', l)
            if m and m.group(1).lower() == key.lower(): return i, m.group(2)
    return None, None

def main(a):
    if not a: raise SystemExit(__doc__)
    if a[0] == 'restore':
        if not BACKUP.exists(): raise SystemExit('no backup')
        shutil.copy2(BACKUP, PREFS); print('restored'); return
    text, nl = load(); lines = text.split(nl)
    if a[0] == 'get':
        _, v = find(lines, a[1], a[2]); print(v if v is not None else '(missing)'); return
    if a[0] == 'set':
        if not BACKUP.exists(): shutil.copy2(PREFS, BACKUP)
        for section, key, value in zip(a[1::3], a[2::3], a[3::3]):
            i, old = find(lines, section, key)
            if i is None:
                # append to the section, creating it at the end if absent
                try: s = next(j for j, l in enumerate(lines) if re.match(r'\s*\[' + re.escape(section) + r'\]', l, re.I))
                except StopIteration: lines += [f'[{section}]']; s = len(lines) - 1
                lines.insert(s + 1, f'{key}={value}'); print(f'{section}/{key}: (missing) -> {value}')
            else:
                lines[i] = f'{key}={value}'; print(f'{section}/{key}: {old} -> {value}')
        with open(PREFS, 'w', encoding='utf-8', newline='') as f: f.write(nl.join(lines))
        return
    raise SystemExit(__doc__)

if __name__ == '__main__': main(sys.argv[1:])
