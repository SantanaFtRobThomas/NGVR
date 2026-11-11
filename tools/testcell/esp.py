"""esp.py - read and write Fallout 4 plugins, as much as the test cell needs (tools/testcell/build.py).

Reading: Plugin(path) walks every group and keeps each record's type, form id, flags, subrecords and where it sits (the cell or world
it belongs to, for references). Writing: Rec and Group build the bytes of records and groups; Writer lays out a plugin file.

The format, as Fallout 4 plugins have it: a record is a 24-byte header (type, data size, flags, form id, version control, form version,
unknown) and its subrecords, each a 4-byte type, a 16-bit size and the data (XXXX first when the data is over 65535 bytes); a record
with flag 0x00040000 is zlib-compressed after a 32-bit uncompressed size. A group is GRUP, its whole size, a 4-byte label, a 32-bit
group type, and 8 more bytes, then its contents.
"""
import struct
import zlib

COMPRESSED = 0x00040000


class Record:
    def __init__(self, rtype, form_id, flags, body, parent=None):
        self.type = rtype
        self.form_id = form_id
        self.flags = flags
        self.parent = parent   # the cell, topic or quest it belongs to: a reference's cell, a response's topic, a scene's quest
        self.subs = []
        if flags & COMPRESSED:
            body = zlib.decompress(body[4:])
        o, big = 0, None
        while o + 6 <= len(body):
            st = body[o:o + 4].decode('latin-1')
            sz = struct.unpack_from('<H', body, o + 4)[0]
            o += 6
            if big is not None:
                sz, big = big, None
            if st == 'XXXX':
                big = struct.unpack_from('<I', body, o)[0]
                o += sz
                continue
            self.subs.append((st, body[o:o + sz]))
            o += sz

    def first(self, st):
        return next((d for t, d in self.subs if t == st), None)

    def all(self, st):
        return [d for t, d in self.subs if t == st]

    def edid(self):
        d = self.first('EDID')
        return d.split(b'\0', 1)[0].decode('cp1252', 'replace') if d is not None else ''


# The top group each record type lives under, where it isn't its own.
HOME = {'REFR': 'CELL', 'ACHR': 'CELL', 'PGRE': 'CELL', 'PHZD': 'CELL', 'NAVM': 'CELL', 'LAND': 'WRLD', 'DIAL': 'QUST', 'INFO': 'QUST',
        'SCEN': 'QUST', 'DLBR': 'QUST'}


class Plugin:
    """Every record of the types in a_types (None for all), and for cell children which cell they belong to. With a_cells, only those
    cells' children are read (references in the world's cells are skipped: give the cells' form ids)."""

    def __init__(self, path, a_types=None, a_cells=None):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        rtype, size, flags = struct.unpack_from('<4sII', d, 0)
        assert rtype == b'TES4', path
        self.flags = flags
        self.header = Record('TES4', 0, flags, d[24:24 + size])
        self.masters = [m.split(b'\0', 1)[0].decode('cp1252') for m in self.header.all('MAST')]
        self.types = set(a_types) if a_types else None
        self.tops = {HOME.get(t, t) for t in self.types} if self.types else None
        self.cells = set(a_cells) if a_cells is not None else None
        self.records = []
        self.by_id = {}
        self._walk(24 + size, len(d), None)

    def _walk(self, o, end, cell):
        d = self.data
        while o < end:
            rtype = d[o:o + 4].decode('latin-1')
            size = struct.unpack_from('<I', d, o + 4)[0]
            if rtype == 'GRUP':
                label, gtype = struct.unpack_from('<II', d, o + 8)
                if gtype == 0 and self.tops is not None and d[o + 8:o + 12].decode('latin-1') not in self.tops:
                    o += size
                    continue
                if gtype == 6 and self.cells is not None and label not in self.cells:
                    o += size
                    continue
                # 6 (cell children), 7 (topic children), 8 (persistent), 9 (temporary), 10 (quest children): label is the form id of
                # the cell, topic or quest they belong to
                inner = label if gtype in (6, 7, 8, 9, 10) else cell
                self._walk(o + 24, o + size, inner)
                o += size
                continue
            flags, fid = struct.unpack_from('<II', d, o + 8)
            if self.types is None or rtype in self.types:
                r = Record(rtype, fid, flags, d[o + 24:o + 24 + size], cell)
                self.records.append(r)
                self.by_id[fid] = r
            o += 24 + size

    def of(self, rtype):
        return [r for r in self.records if r.type == rtype]


def wstr(text):
    b = text.encode('cp1252')
    return struct.pack('<H', len(b)) + b


def vmad(scripts):
    """A VMAD of scripts given as [(name, {property: value})]: bools, ints, floats and strings (the only kinds the test cell sets)."""
    out = struct.pack('<hhH', 6, 2, len(scripts))
    for name, props in scripts:
        out += wstr(name) + b'\0' + struct.pack('<H', len(props))
        for pn, v in props.items():
            if isinstance(v, bool):
                body = bytes([5, 1]) + bytes([v])
            elif isinstance(v, int):
                body = bytes([3, 1]) + struct.pack('<i', v)
            elif isinstance(v, float):
                body = bytes([4, 1]) + struct.pack('<f', v)
            else:
                body = bytes([2, 1]) + wstr(v)
            out += wstr(pn) + body
    return out


def sub(st, data):
    if len(data) > 0xFFFF:
        return b'XXXX' + struct.pack('<HI', 4, len(data)) + st.encode() + struct.pack('<H', 0) + data
    return st.encode() + struct.pack('<H', len(data)) + data


def zstr(text):
    return text.encode('cp1252') + b'\0'


class Rec:
    """A record to write: its type, form id, flags and subrecords in order."""

    def __init__(self, rtype, form_id, subs, flags=0, version=131):
        self.type = rtype
        self.form_id = form_id
        self.subs = subs   # [(type, bytes)]
        self.flags = flags
        self.version = version

    def bytes(self):
        body = b''.join(sub(t, d) for t, d in self.subs)
        return struct.pack('<4sIIIIHH', self.type.encode(), len(body), self.flags, self.form_id, 0, self.version, 0) + body


class Group:
    """A group to write: its label (4 bytes: a record type, or a form id or block number packed little-endian), its type, contents."""

    def __init__(self, label, gtype, items):
        self.label = label if isinstance(label, bytes) else struct.pack('<I', label)
        self.gtype = gtype
        self.items = items

    def bytes(self):
        inner = b''.join(i.bytes() for i in self.items)
        return b'GRUP' + struct.pack('<I', 24 + len(inner)) + self.label + struct.pack('<IIHH', self.gtype, 0, 0, 0) + inner
