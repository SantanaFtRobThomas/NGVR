"""devini.py merge INI [DEV]: put each developer's setting from DEV (default NGVR-dev.ini beside this repo's NGVR.ini) that INI
doesn't have into INI, at the end of its section (the section added at the end if INI has none), so a test run can set it as it sets
any other. Settings INI already has are left as they are. Keeps INI's line endings. Prints how many it added.

devini.py keys [DEV]: each setting in DEV as Section.key, one a line (for ConfigDev.h)."""
import os, sys

NOTE = '; Developers\' settings at their defaults, from NGVR-dev.ini (tools/devini.py), where each is explained.'
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def entries(text):
    """(section, key, value) for each setting line, in order; a comment starts at ';' or '#' after whitespace, as NGVR's reader."""
    out, section = [], ''
    for line in text.splitlines():
        s = line.strip()
        if not s or s[0] in ';#':
            continue
        if s.startswith('['):
            section = s[1:s.find(']')].strip() if ']' in s else s[1:].strip()
            continue
        if '=' in s:
            k, v = s.split('=', 1)
            out.append((section, k.strip(), v.strip()))
    return out


def merge(ini_path, dev_path):
    raw = open(ini_path, 'rb').read().decode('utf-8')
    eol = '\r\n' if '\r\n' in raw else '\n'
    lines = raw.split(eol)
    have = {(s.lower(), k.lower()) for s, k, _ in entries(raw)}
    missing = {}   # section -> its settings INI lacks, in DEV's order
    for section, key, value in entries(open(dev_path, 'rb').read().decode('utf-8')):
        if (section.lower(), key.lower()) not in have:
            missing.setdefault(section, []).append(f'{key}={value}')
    # Each section's as one block after a blank line and a comment of their own, so none takes a neighbour's help on the menu.
    for section, new in missing.items():
        block = ['', NOTE] + new
        at, cur, found = None, '', False
        for i, line in enumerate(lines):
            s = line.strip()
            if s.startswith('['):
                cur = s[1:s.find(']')].strip() if ']' in s else s[1:].strip()
                if cur.lower() == section.lower():
                    found, at = True, i + 1
                continue
            if found and cur.lower() == section.lower() and s and s[0] not in ';#' and '=' in s:
                at = i + 1
        if at is None:
            while lines and lines[-1] == '':
                lines.pop()
            lines += ['', f'[{section}]'] + block[1:] + ['']
        else:
            lines[at:at] = block
    open(ini_path, 'wb').write(eol.join(lines).encode('utf-8'))
    print(f'devini: {sum(len(v) for v in missing.values())} developer setting(s) added to {os.path.basename(ini_path)}')


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1] not in ('merge', 'keys'):
        sys.exit(__doc__)
    if sys.argv[1] == 'merge':
        merge(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else os.path.join(HERE, 'NGVR-dev.ini'))
    else:
        for s, k, _ in entries(open(sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'NGVR-dev.ini'), 'rb').read().decode('utf-8')):
            print(f'{s}.{k}')
