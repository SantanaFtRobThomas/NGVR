#!/usr/bin/python3
"""build.py [--data DIR] [--out FILE] [--no-dlc] [--install PLUGINS_TXT] - NGVR's test cell: NGVRTestCell.esp, a light plugin with one flat
interior cell, `coc NGVRTestCell`, that has one of everything NGVR gets tested against.

Nothing from the game is in this script or the repo: it reads the game's own masters at build time for the base forms it places (by
their editor ids) and for DebugRange's layout, and writes the plugin into the game's Data folder (or --out). With --install it also adds
"*NGVRTestCell.esp" to the end of the load order (Plugins.txt), after a copy of that file is kept beside it as Plugins.txt.ngvr-before.

The cell:

  The range       DebugRange as the game ships it (coc DebugRange): its floor, 27 T-posed target dummies on a diagonal 256 units apart in
                  each axis (the game's DebugShootingRangeNPC, with its hit tracker script), their walls and barricades, the weapons and
                  armour benches and the four DEBUG_HandmadeGuns lockers by the firing point. The player arrives at the same COC marker,
                  facing north up the range. The sky shows and the weather is the game's pick per load, as in DebugRange: pass `fw 2B52A`
                  for repeatable pictures. The dummies here (and the three melee ones in the yard) are as the game has them, neutral
                  until hit: the plugin the user plays with is built so, as hostile ones are in combat from the load, which keeps the
                  workbenches from being used (the user, 2026-11-20). --hostile-raiders makes them hostile from the load, for the enemy
                  bar's tests: in combat with the player but unarmed and still T-posed, with no navmesh to move on.
  The yard        South of the firing point, behind the barricades, two more rows of floor. Three rows, east from x 0, each thing facing
                  south (rot 0, approached from the south):
                    y -700   the workbenches: weapons A, armour, chemistry, cooking stove, power armour station, the robot workbench
                             (Automatron), the workshop bench, and a T-60 suit with a fusion core.
                    y -1050  the containers: footlocker, locker, desk, safe (locked, novice), filing cabinet, toolbox, ammo box, cooler,
                             bin, mailbox, till, first aid box, suitcase; then a desk (x 1258) with two holotapes in it, a voice log and
                             Grognak, and a third, a voice log, loose on top; then a table with a comic (Grognak the Barbarian), a
                             bobblehead (Repair) and a note long enough for several pages of the book menu. Picking up the comic or
                             the bobblehead gives its bonus in that save, as anywhere.
                    y -1400  a wall with a wall terminal, a desk with a desk terminal, a table of loose things, more loose things on the
                             floor, the talker, three T-posed dummies at arm's length for melee, and a dead raider (a dead grenadier: no gun).
                    y -1650  the traps: a tripwire (x 600) and a pressure plate (x 1100), each setting off a string of can chimes
                             hung behind it, the game's alarm (a noise, no harm). East of them, from x 1500, the locked row: a wall
                             terminal and three desk terminals, then a safe, a footlocker, a locker, an ammo box and a toolbox, all
                             locked at novice. Picking needs bobby pins: `bat ngvr-range` gives the player 50.
  The workshop    The cell is a workshop as Home Plate is: an interior workshop bench (WorkshopWorkbenchInterior) owned by the player, the
                  cell's location listing it as its workshop. Building works anywhere in the cell.
  Terminals       Two of NGVR's own, the wall one and the desk one, each with a short entry, a long one that has to scroll, and a submenu.
  The talker      Test Talker, a settler who talks: activate them (from within the game's reach, about 2 m) and the dialogue menu offers
                  four lines, two short, one long and one long enough to wrap. Picking one ends the talk; activate them again for
                  more. The lines are unvoiced, so the greeting and the replies (short and long) flash by without staying up.
                  Essential, unarmed and cowardly, with SpeedMult 0: a hit makes them cower where they stand, never come after
                  the player.
  Ownership       The cell is the player's, so taking things isn't stealing.

The arena    The yard's east end (x 3200 to 6000, y -1760 to -800) has the cell's only navmesh, so an actor there walks. It's
                  two islands, none from x 4880 to 5160, so the grenadier can't back off out of its range.
                  `bat ngvr-raider` (tools/testcell/ngvr-raider.txt) puts the player there with a melee raider that comes at
                  them, and `bat ngvr-settler-arena` (tools/testcell/ngvr-settler-arena.txt) with a ghoul settler standing free, out of any
                  furniture, for NGVR's PLANCK keys (the dummies stand in T-pose furniture, which those leave alone). For grenades: `bat ngvr-crate` (tools/testcell/ngvr-crate.txt) puts the player on the west one of four shipping
                  crates east of it, 176 high, in a corner of two more stacked on them; from there each `bat ngvr-grenadier` places a raider with frag grenades and no gun ahead of them.
                  It can't reach the crates, so it stands off and throws. Everywhere else the dummies stand where they are put, and a companion brought here won't walk.
                  Outside the cell: `bat ngvr-sanctuary` (coc SanctuaryExt), `bat ngvr-settler-here` or `bat ngvr-settler` (the farmer settler
                  237B66 where the player stands: the arena one's position is under DebugRange's floor, the play test of 3 December) and `bat ngvr-localleader` (Local Leader 1, 4D88D, and a workshop settler, WorkshopNPC 20593: the farmer has no
                  WorkshopNPCScript. Added to a workshop by `cqf WorkshopParent "WorkshopParentScript.AddActorToWorkshopPUBLIC" REF 250FE`, sjr2).
                  `bat ngvr-rain`: fw 1CA7E4 (CommonwealthRain) rains at once (pud6); setweather did not for the user (30b 21).
                  `bat ngvr-vertibird` (outdoors in the Commonwealth, `bat ngvr-sanctuary` first from the main menu): a Vertibird to ride. It
                  allows the Brotherhood's signal grenade before their quests do, puts Red Rocket and Diamond City on the map, gives
                  five grenades and sets one's smoke (5691A) off at your feet: step off it, the Vertibird lands there about 50 s later.
                  The console's placeatme puts nothing down at any distance but 0 (vbr5), and AddToMap works only on a map marker with
                  a script of its own, as those two have (vbr7).

The plugin is light (ESL-flagged), its own form ids 0x800 up. Masters: Fallout4.esm, and DLCRobot.esm for the robot workbench (left out
with --no-dlc or when it's missing).
"""
import argparse
import math
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import esp  # noqa: E402

GAME_DATA = '/run/media/callum/gam/steamapps/common/Fallout 4/Data'
NAME = 'NGVRTestCell.esp'
DEBUG_RANGE = 0x9BD2A           # Fallout4.esm's DebugRange cell
SOUTH = 0.0                     # rot z for a thing whose front faces south (-y)
NORTH_FACING_SOUTH = math.pi    # an actor's heading to face south
TILE = 512

ARENA_X1 = 6000.0   # the arena navmesh's east end: east of it, to the floor's end at 6912, the grenadier's crates stand off it
ARENA_GAP = (4880.0, 5160.0)   # no navmesh between: the arena is two islands, the raider's west of it and the grenadier's east
GRENADIER_CRATE = (6450.0, -1280.0)   # the second of the four shipping crates, 176 high; `bat ngvr-crate` puts the player on the first (6266 -1380)
GRENADIER_ATTACK_RADIUS = 2048   # units: the grenadier attacks a player inside this
GRENADIER_COUNT = 5   # the grenadier's frag grenades: it throws without using them up, so these are only what its body leaves

# The long note's text: several pages of the book menu.
NOTE_LONG = (
    "NGVR test note. This note is long on purpose, so the book menu has to turn its pages.\n\n" +
    "\n\n".join(f"Part {i} of 8. The quick brown fox jumps over the lazy dog, and the five boxing wizards jump quickly. Pack my box "
                "with five dozen liquor jugs. How vexingly quick daft zebras jump. Sphinx of black quartz, judge my vow. The job "
                "requires extra pluck and zeal from every young wage earner. A wizard's job is to vex chumps quickly in fog."
                for i in range(1, 9)) +
    "\n\nThe end of the note. If you can read this line, every page turned.")

TERMINAL_LONG = (
    "This entry is long on purpose, so the terminal has to scroll.\n\n" +
    "\n\n".join(f"Paragraph {i}. The quick brown fox jumps over the lazy dog, and the five boxing wizards jump quickly. "
                "Pack my box with five dozen liquor jugs. How vexingly quick daft zebras jump." for i in range(1, 9)) +
    "\n\nThe end of the long entry.")

# The talker's four lines: (the prompt the menu shows, what the player says, the reply).
LINES = {
    'PTOP': ("Hi.", "Hi.", "Hello."),
    'NTOP': ("Bye.", "Bye.", "Goodbye, then. Come back whenever there's something to test."),
    'NETO': ("Tell me about this place, all of it, from the range at the north end to the yard at the south.",
             "Tell me about this place, all of it, from the range at the north end to the yard at the south.",
             "It's a test cell. The range runs north from the barricades. Behind you there are the workbenches, the containers, the "
             "terminals, the loose things and the dummies. Every one of them is something the VR mod has to get right, so look at it "
             "with both eyes and see whether it's where it should be."),
    'QTOP': ("Why are you here, and why is this option so long that it has to wrap over more than one line in the menu?",
             "Why are you here, and why is this option so long that it has to wrap over more than one line in the menu?",
             "To talk."),
}


def u32(v):
    return struct.pack('<I', v)


def f32(v):
    return struct.pack('<f', v)


class Masters:
    """The base forms the cell uses, by editor id, from the masters, with form ids as this plugin sees them."""

    def __init__(self, data, dlc):
        types = {'FURN', 'CONT', 'STAT', 'MSTT', 'MISC', 'TERM', 'NPC_', 'FACT', 'KYWD', 'LCRT', 'CELL', 'REFR', 'ACHR', 'OTFT', 'AVIF', 'ACTI', 'NOTE',
                 'BOOK', 'WEAP', 'LVLI'}
        self.names = ['Fallout4.esm']
        self.plugins = {'Fallout4.esm': esp.Plugin(os.path.join(data, 'Fallout4.esm'), types, {DEBUG_RANGE})}
        if dlc and os.path.exists(os.path.join(data, 'DLCRobot.esm')):
            self.names.append('DLCRobot.esm')
            self.plugins['DLCRobot.esm'] = esp.Plugin(os.path.join(data, 'DLCRobot.esm'), {'FURN'})
        self.by_edid = {}
        for name in self.names:
            for r in self.plugins[name].records:
                e = r.edid()
                if e and e not in self.by_edid:
                    self.by_edid[e] = (name, r)

    def here(self, name, fid):
        """A master's form id (its top byte indexes its own masters) as this plugin numbers it."""
        p = self.plugins[name]
        idx = fid >> 24
        owner = p.masters[idx] if idx < len(p.masters) else name
        return (self.names.index(owner) << 24) | (fid & 0xFFFFFF)

    def has(self, edid):
        return edid in self.by_edid

    def rec(self, edid):
        if edid not in self.by_edid:
            raise SystemExit(f"{edid} isn't in {', '.join(self.names)}")
        return self.by_edid[edid][1]

    def fid(self, edid):
        name, r = self.by_edid[edid] if edid in self.by_edid else (None, self.rec(edid))
        return self.here(name, r.form_id)

    def bounds(self, edid):
        """The base form's object bounds: (x1, y1, z1), (x2, y2, z2)."""
        b = struct.unpack('<6h', self.rec(edid).first('OBND'))
        return b[:3], b[3:]


class Builder:
    def __init__(self, m):
        self.m = m
        self.top = len(m.names) << 24
        self.next = 0x800
        self.persistent = []
        self.temporary = []

    def new(self):
        fid = self.top | self.next
        self.next += 1
        if self.next > 0x1000:
            raise SystemExit("more than 2048 forms: too many for a light plugin")
        return fid

    def place(self, base, pos, rot=(0.0, 0.0, 0.0), persistent=False, extra=(), vmad=None, rtype='REFR', flags=0, fid=None, edid=None):
        """A reference to base (an editor id, or a form id as this plugin numbers it) at pos, turned by rot (radians). With edid, the
        reference is persistent and named, so it's easy to find in a plugin viewer. The console can't take a reference's editor id
        ("Invalid reference"): select one with `ngvr.prid BASE`, the nearest of a base form, then `activate player`."""
        fid = fid or self.new()
        persistent = persistent or edid is not None
        subs = [('EDID', esp.zstr(edid))] if edid else []
        subs += [('VMAD', vmad)] if vmad else []
        subs.append(('NAME', u32(self.m.fid(base) if isinstance(base, str) else base)))
        subs += list(extra)
        subs.append(('DATA', struct.pack('<6f', *pos, *rot)))
        (self.persistent if persistent else self.temporary).append(esp.Rec(rtype, fid, subs, flags | (0x400 if persistent else 0)))
        return fid


# A navmesh (NAVM's NVNM, version 15), as Fallout4.esm's DebugRange has its own (A3A6B, read 2026-11-20): the version, a magic number,
# the parent world (0 inside) and cell; the vertices (float x, y, z); the triangles, 21 bytes each: three vertex indices, the
# neighbour across each edge (v0-v1, v1-v2, v2-v0; -1 none), a height (FLT_MAX for none) and five bytes every one of DebugRange's
# 530 has as 00 00 08 00 00 but for cover bits; counter-clockwise seen from above. Then the edge links to other navmeshes, the door
# triangles, the cover edges, the cover triangles and the waypoints (none here), and a lookup grid: a divisor, each cell's size, the
# mesh's lowest and highest corner (the top z FLT_MAX), and for each grid cell, x fastest, the triangles whose box meets it.
NAVMESH_MAGIC = 0xA5E9A03C
FLT_MAX = 3.4028234663852886e38


def navmesh(cell, x0, x1, y0, y1, nx, ny, z=0.0, divisor=4):
    """A flat rectangle of floor at height z, nx by ny squares of two triangles each."""
    vx = [x0 + (x1 - x0) * i / nx for i in range(nx + 1)]
    vy = [y0 + (y1 - y0) * j / ny for j in range(ny + 1)]
    verts = [(x, y, z) for y in vy for x in vx]
    v = lambda i, j: j * (nx + 1) + i
    tris = []   # (a, b, c) counter-clockwise
    for j in range(ny):
        for i in range(nx):
            tris.append((v(i, j), v(i + 1, j), v(i + 1, j + 1)))
            tris.append((v(i, j), v(i + 1, j + 1), v(i, j + 1)))
    by_edge = {}
    for t, (a, b, c) in enumerate(tris):
        for e in ((a, b), (b, c), (c, a)):
            by_edge.setdefault(frozenset(e), []).append(t)
    out = struct.pack('<IIII', 15, NAVMESH_MAGIC, 0, cell) + struct.pack('<I', len(verts))
    out += b''.join(struct.pack('<3f', *p) for p in verts)
    out += struct.pack('<I', len(tris))
    for t, (a, b, c) in enumerate(tris):
        nb = [next((o for o in by_edge[frozenset(e)] if o != t), -1) for e in ((a, b), (b, c), (c, a))]
        out += struct.pack('<3H3hf', a, b, c, *nb, FLT_MAX) + bytes([0, 0, 8, 0, 0])
    out += struct.pack('<5I', 0, 0, 0, 0, 0)   # edge links, doors, cover, cover triangles, waypoints
    cw, ch = (x1 - x0) / divisor, (y1 - y0) / divisor
    out += struct.pack('<I2f3f3f', divisor, cw, ch, x0, y0, z, x1, y1, FLT_MAX)
    for gy in range(divisor):
        for gx in range(divisor):
            cx0, cy0 = x0 + gx * cw, y0 + gy * ch
            inside = [t for t, tri in enumerate(tris)
                      if max(verts[k][0] for k in tri) >= cx0 and min(verts[k][0] for k in tri) <= cx0 + cw
                      and max(verts[k][1] for k in tri) >= cy0 and min(verts[k][1] for k in tri) <= cy0 + ch]
            out += struct.pack('<I', len(inside)) + struct.pack(f'<{len(inside)}H', *inside)
    return out


def copy_range(b, m):
    """DebugRange's references, as they are, with ids of this plugin's own; links between them kept."""
    src = [r for r in m.plugins['Fallout4.esm'].records if r.type in ('REFR', 'ACHR') and r.parent == DEBUG_RANGE]
    new = {r.form_id: b.new() for r in src}
    for r in src:
        subs = []
        for st, d in r.subs:
            if st == 'NAME':
                d = u32(m.here('Fallout4.esm', struct.unpack('<I', d)[0]))
            elif st == 'XLKR':
                kw, ref = struct.unpack('<II', d)
                d = struct.pack('<II', m.here('Fallout4.esm', kw) if kw else 0, new.get(ref, ref))
            elif st in ('EDID',):
                continue
            subs.append((st, d))
        rec = esp.Rec(r.type, new[r.form_id], subs, r.flags & 0x400)
        (b.persistent if r.flags & 0x400 else b.temporary).append(rec)
    xs = sorted({struct.unpack('<6f', r.first('DATA'))[0] for r in src if r.first('NAME') == u32(0x24744)})
    return xs, len(src)


def terminal(m, fid, edid, like, title, items):
    """A terminal record: the model and markers of the game's `like`, NGVR's own name and menu. items: (label, text) for a page of
    text, (label, form id) for a submenu."""
    keep = {'OBND', 'MODL', 'MODT', 'KSIZ', 'KWDA', 'PNAM', 'FNAM', 'COCT', 'MNAM', 'WBDT', 'XMRK', 'SNAM'}
    subs = [('EDID', esp.zstr(edid))]
    for st, d in m.rec(like).subs:
        if st == 'OBND':
            subs.append((st, d))
            subs.append(('FULL', esp.zstr(title)))
        elif st in keep:
            subs.append((st, d))
    subs.append(('BSIZ', u32(1)))
    subs.append(('BTXT', esp.zstr(f"NGVR TEST TERMINAL\n{title}")))
    subs.append(('ISIZ', u32(len(items))))
    for i, (label, what) in enumerate(items, 1):
        subs.append(('ITXT', esp.zstr(label)))
        if isinstance(what, int):
            subs += [('ANAM', bytes([4])), ('ITID', struct.pack('<H', i)), ('TNAM', u32(what))]
        else:
            subs += [('ANAM', bytes([8])), ('ITID', struct.pack('<H', i)), ('UNAM', esp.zstr(what))]
    return esp.Rec('TERM', fid, subs)


def holotapes(m, fid, edid, like, name, notes):
    """A container with the game's `like` model, named name, that holds one of each of notes (holotapes, by editor id) and nothing
    else. The name is this plugin's own: the master's FULL is an index into its strings files, which this plugin hasn't (hbd1 showed
    it as two bytes of nonsense)."""
    subs = [('EDID', esp.zstr(edid))]
    for st, d in m.rec(like).subs:
        if st in ('EDID', 'COCT', 'CNTO', 'COED', 'VMAD'):
            continue
        if st == 'FULL':
            subs.append((st, esp.zstr(name)))
            continue
        if st == 'DATA':   # the container's items go before its flags and weight, as the game writes them
            subs.append(('COCT', u32(len(notes))))
            subs += [('CNTO', struct.pack('<Ii', m.fid(n), 1)) for n in notes]
        subs.append((st, d))
    return esp.Rec('CONT', fid, subs)


def long_note(m, fid, edid, like, name, text):
    """A note (BOOK) with the game's `like` paper model and sounds, named name, that reads text. Its name and text are this plugin's
    own, as with holotapes(); its description (CNAM) empty."""
    subs = []
    for st, d in m.rec(like).subs:
        if st == 'EDID':
            d = esp.zstr(edid)
        elif st == 'FULL':
            d = esp.zstr(name)
        elif st == 'DESC':
            d = esp.zstr(text)
        elif st == 'CNAM':
            d = esp.zstr('')
        subs.append((st, d))
    return esp.Rec('BOOK', fid, subs)


def talk(b, m, talker_base, talker_ref):
    """The talker's quest: an alias for the talker, a greeting that starts a scene, and the scene's four lines with a reply each."""
    quest, scene, greet = b.new(), b.new(), b.new()
    items = []

    def topic(edid, data, subtype, infos):
        fid = b.new()
        items.append(esp.Rec('DIAL', fid, [('EDID', esp.zstr(edid)), ('PNAM', f32(50.0)), ('QNAM', u32(quest)), ('DATA', data),
                                          ('SNAM', subtype), ('TIFC', u32(len(infos)))]))
        items.append(esp.Group(fid, 7, infos))
        return fid

    def info(text, prompt=None, start=None, conditions=(), goodbye=False):
        subs = [('ENAM', struct.pack('<HH', 1 if goodbye else 0, 0)),
                ('TRDA', struct.pack('<IB3xBBH', 0xFFFFFFFF, 1, 0, 1, 0) + struct.pack('<ii', -1, -1)),
                ('NAM1', esp.zstr(text)), ('NAM2', b'\0'), ('NAM3', b'\0'), ('NAM4', b'\0')]
        subs += [('CTDA', c) for c in conditions]
        if prompt is not None:
            subs.append(('RNAM', esp.zstr(prompt)))
        if start is not None:
            subs.append(('TSCE', u32(start)))
        subs += [('NAM0', b'\0'), ('INAM', u32(1))]
        return esp.Rec('INFO', b.new(), subs)

    # GetIsID (72) == the talker, run on the speaker.
    is_talker = struct.pack('<B3xfHHIIIIi', 0x00, 1.0, 72, 0, talker_base, 0, 0, 0, -1)
    topic('NGVRTestTalkGreeting', bytes([0, 7, 0x74, 0]), b'GREE',
          [info("Hello. Pick a line, any line.", start=scene, conditions=[is_talker])])
    player, reply = {}, {}
    for key, (prompt, said, answer) in LINES.items():
        player[key] = topic(f'NGVRTestTalk{key}', bytes([0, 2, 0x0E, 0]), b'SCEN', [info(said, prompt=prompt)])
        # A reply ends the talk: one that started the scene again left the dialogue menu open and hidden (run tc16).
        reply[key] = topic(f'NGVRTestTalk{key}Reply', bytes([0, 2, 0x0E, 0]), b'SCEN', [info(answer, goodbye=(key == 'NTOP'))])
    npc = {'PTOP': 'NPOT', 'NTOP': 'NNGT', 'NETO': 'NNUT', 'QTOP': 'NQUT'}
    ssubs = [('EDID', esp.zstr('NGVRTestTalkScene')), ('FNAM', u32(0x24)), ('HNAM', b''), ('NAM0', b'\0'), ('NEXT', b''), ('NEXT', b''),
             ('WNAM', u32(350)), ('HNAM', b''),
             ('ALID', u32(0)), ('LNAM', u32(0)), ('DNAM', u32(0x0A)),
             ('ANAM', struct.pack('<H', 3)), ('NAM0', b'\0'), ('ALID', u32(0)), ('INAM', u32(1)), ('FNAM', u32(0x00028000)),
             ('SNAM', u32(0)), ('ENAM', u32(0))]
    ssubs += [(k, u32(player[k])) for k in LINES]
    ssubs += [(npc[k], u32(reply[k])) for k in LINES]
    ssubs += [('DTGT', u32(0)), ('ANAM', b''), ('PNAM', u32(quest)), ('INAM', u32(1)), ('VNAM', u32(3) * 4), ('XNAM', u32(0))]
    items.append(esp.Rec('SCEN', scene, ssubs))
    qsubs = [('EDID', esp.zstr('NGVRTestTalk')),
             ('DNAM', struct.pack('<HBBII', 0x0011, 70, 0, 0, 0)),   # start game enabled, as the game's DN054 is
             ('NEXT', b''), ('ANAM', u32(1)),
             ('ALST', u32(0)), ('ALID', esp.zstr('Talker')), ('FNAM', u32(0)), ('ALFR', u32(talker_ref)), ('VTCK', u32(0)), ('ALED', b'')]
    return esp.Group(b'QUST', 0, [esp.Rec('QUST', quest, qsubs), esp.Group(quest, 10, items)])


def build(m, hostile=False):
    b = Builder(m)
    cell, location = b.new(), b.new()
    xs, copied = copy_range(b, m)

    # Two more rows of floor south of DebugRange's, for the yard.
    for y in (-1024, -1536):
        for x in xs:
            b.place('IndBldShellInMidFlrOnlyBg01', (x, y, 0.0))

    # Row W: the workbenches and the suit.
    benches = [('workbenchWeaponsA', 'Weapons'), ('WorkbenchArmorA', 'Armor'), ('WorkbenchChemistryA', 'Chemistry'),
               ('WorkbenchCookingStove', 'Cooking'), ('WorkbenchPowerArmor', 'PowerArmorStation')]
    if m.has('WorkbenchRobot'):
        benches.append(('WorkbenchRobot', 'Robot'))
    x = 0.0
    for e, name in benches:
        b.place(e, (x, -700.0, 0.0), (0.0, 0.0, SOUTH), edid=f'NGVRTest{name}BenchRef')
        x += 350.0
    workshop = b.place('WorkshopWorkbenchInterior', (x, -700.0, 0.0), (0.0, 0.0, SOUTH), edid='NGVRTestWorkshopRef',
                       vmad=esp.vmad([('workshopscript', {'OwnedByPlayer': True, 'MaxTriangles': 1000000, 'MaxDraws': 1000})]))
    b.place('PowerArmorFurnitureT60', (x + 400.0, -700.0, 0.0), (0.0, 0.0, SOUTH), edid='NGVRTestPowerArmorRef')

    # Row C: the containers. The safe is locked, at the lowest level (XLOC level 0, as most of the game's safes that aren't harder).
    containers = ['FootLocker01', 'Prewar_Locker_01', 'OfficeDesk01', 'Loot_Prewar_Safe', 'OfficeFileCabinet02', 'Loot_Toolbox',
                  'Loot_AmmoBox', 'Loot_Prewar_Cooler', 'Prewar_TrashCan', 'Prewar_Mailbox', 'CashRegisterContainer',
                  'Loot_Prewar_Medkit_Chems', 'Loot_Prewar_Suitcase_Clothes']
    x = 0.0
    for e in containers:
        lo, hi = m.bounds(e)
        x += -lo[0] + 40.0
        extra = [('XLOC', bytes(16))] if e == 'Loot_Prewar_Safe' else []
        b.place(e, (x, -1050.0, 0.0), (0.0, 0.0, SOUTH), extra=extra, edid=f"NGVRTest{e.replace('Loot_', '').replace('_', '')}Ref")
        x += hi[0]
    row_c_end = x

    # Row T. The wall terminal on a wall's south face; the desk terminal on a desk. The wall's model is a flat panel at its own x -112
    # (bounds x -112 to -112, y -128 to 128): turned a quarter (as DebugRange turns them), the panel faces south at the reference's y + 112.
    # Both terminals' models stand on the floor at their origin, the wall one's back at its y 0 and its screen 86 to 135 up, the desk one
    # 56 up, a desk's height.
    sub_wall, wall_term, desk_term, sub_desk = b.new(), b.new(), b.new(), b.new()
    lo, hi = m.bounds('BldConcSmWall01')
    b.place('BldConcSmWall01', (0.0, -1400.0 + lo[0], 0.0), (0.0, 0.0, math.pi / 2))
    b.place(wall_term, (0.0, -1400.0, 0.0), (0.0, 0.0, SOUTH), edid='NGVRTestTerminalWallRef')
    desk_x = 400.0
    b.place('OfficeDesk01', (desk_x, -1400.0, 0.0), (0.0, 0.0, SOUTH))
    b.place(desk_term, (desk_x, -1400.0, 0.0), (0.0, 0.0, SOUTH), edid='NGVRTestTerminalDeskRef')

    # A table of loose things, and more on the floor.
    table_x = 800.0
    lo, hi = m.bounds('MetalTable01')
    b.place('MetalTable01', (table_x, -1400.0, 0.0))
    on_table = ['TinCan01', 'BottleEmpty01', 'Baseball_PreWar', 'TeddyBear', 'Toaster_01_Prewar', 'ToyCar', 'Plate_02_Dinner',
                'Lightbulb', 'ToyWoodenBlock01', 'ToyWoodenBlock02', 'CookingPan01', 'LunchBoxKids01']
    span = (hi[0] - lo[0]) - 20.0
    for i, e in enumerate(on_table):
        px = table_x + lo[0] + 10.0 + span * (i % 6 + 0.5) / 6.0
        py = -1400.0 + (lo[1] + hi[1]) / 2.0 + (12.0 if i < 6 else -12.0)
        b.place(e, (px, py, float(hi[2]) + 8.0))
    floor = ['Tire01', 'TrafficCone', 'BowlingBall01', 'BasketBall01', 'Globe_02_clean', 'Typewriter', 'Shovel01', 'TinCan01']
    for i, e in enumerate(floor):
        b.place(e, (1150.0 + 70.0 * i, -1400.0 + (40.0 if i % 2 else -40.0), 10.0))

    # The talker, three dummies for melee, a dead raider.
    talker_base = b.new()
    talker = b.place(talker_base, (1900.0, -1400.0, 0.0), (0.0, 0.0, NORTH_FACING_SOUTH), rtype='ACHR', edid='NGVRTestTalkerRef')
    for i in range(3):
        pose = b.place('Tpose', (2300.0 + 150.0 * i, -1400.0, 0.0), (0.0, 0.0, NORTH_FACING_SOUTH), persistent=True)
        b.place('DebugShootingRangeNPC', (2300.0 + 150.0 * i, -1400.0, 0.0), (0.0, 0.0, NORTH_FACING_SOUTH), rtype='ACHR',
                extra=[('XLCM', u32(0)), ('XLKR', struct.pack('<II', 0, pose))], edid=f'NGVRTestDummy{i + 1}Ref')
    b.place('LvlRaider', (2900.0, -1400.0, 0.0), (0.0, 0.0, NORTH_FACING_SOUTH), rtype='ACHR', flags=0x200,  # starts dead
            edid='NGVRTestDeadRaiderRef')

    # The location: what makes the cell a workshop, as Home Plate's location lists its bench, and a centre marker.
    centre = b.place('XMarker', (1000.0, -1000.0, 0.0), persistent=True,
                     extra=[('XLRT', u32(m.fid('LocationCenterMarker')))]) if m.has('XMarker') else None

    # The talker's record: the game's range dummy without its hit tracker or T-pose package, named and essential. Its looks come
    # from one fixed settler (EncWorkshopNPCMaleFarmer01b, template flag traits alone): the dummy's own template is a levelled raider
    # list, a different man or woman each load. A copy of the settler's own record wouldn't do, as the game finds a face's prebuilt
    # mesh by the form id of the NPC whose traits it uses. The settler's inventory isn't taken, as it carries a pipe gun
    # (LL_PipeGun): the talker wears the settler's outfit (WastelanderOutfit, levelled, so it changes) and carries nothing. Cowardly
    # rather than the dummy's foolhardy, and with SpeedMult 0, it doesn't fight when hit: it cowers where it stands, and never comes
    # after the player (the user, 2026-11-12; runs tkb0 to tkb3). Once a fight ends it still steps back from the player, about 90 units.
    nsubs = []
    for st, d in m.rec('DebugShootingRangeNPC').subs:
        if st in ('VMAD', 'PKID', 'TPTA'):
            continue
        if st == 'EDID':
            d = esp.zstr('NGVRTestTalker')
        if st == 'TPLT':
            d = u32(m.fid('EncWorkshopNPCMaleFarmer01b'))
        if st == 'ACBS':
            flags, = struct.unpack_from('<I', d, 0)
            d = struct.pack('<I', flags | 0x02) + d[4:14] + struct.pack('<H', 0x0001) + d[16:]
        if st == 'PRPS':
            speed = m.fid('SpeedMult')
            props = [struct.unpack_from('<If', d, i) for i in range(0, len(d), 8)]
            if not any(av == speed for av, _ in props):
                raise SystemExit("the range dummy's PRPS has no SpeedMult to set")
            d = b''.join(struct.pack('<If', av, 0.0 if av == speed else v) for av, v in props)
        if st == 'AIDT':
            d = d[:1] + bytes([0]) + d[2:]   # confidence: cowardly
        if st == 'DPLT':
            nsubs.append(('DOFT', u32(m.fid('WastelanderOutfit'))))
        nsubs.append((st, d))
        if st == 'OBND':
            nsubs.append(('FULL', esp.zstr('Test Talker')))
    if not any(st == 'DOFT' for st, _ in nsubs):
        raise SystemExit("the talker's outfit wasn't placed: the range dummy has no DPLT")
    npc = esp.Rec('NPC_', talker_base, nsubs)

    terms = [
        terminal(m, wall_term, 'NGVRTestTerminalWall', 'DefaultTerminalWall', 'The wall terminal',
                 [('Short entry', 'A short entry.'), ('Long entry', TERMINAL_LONG), ('Submenu', sub_wall)]),
        terminal(m, sub_wall, 'NGVRTestTerminalWallSub', 'DefaultTerminalWall', 'The wall terminal: submenu',
                 [('Sub one', 'The first page of the submenu.'), ('Sub two', 'The second page of the submenu.')]),
        terminal(m, desk_term, 'NGVRTestTerminalDesk', 'DefaultTerminalDesk', 'The desk terminal',
                 [('Short entry', 'A short entry.'), ('Long entry', TERMINAL_LONG), ('Submenu', sub_desk)]),
        terminal(m, sub_desk, 'NGVRTestTerminalDeskSub', 'DefaultTerminalDesk', 'The desk terminal: submenu',
                 [('Sub one', 'The first page of the submenu.'), ('Sub two', 'The second page of the submenu.')]),
    ]

    lcsr = struct.pack('<IIIhh', m.fid('WorkshopRefType'), workshop, cell, 0x7FFF, 0x7FFF)
    if centre:
        lcsr += struct.pack('<IIIhh', m.fid('LocationCenterMarker'), centre, cell, 0x7FFF, 0x7FFF)
    lctn = esp.Rec('LCTN', location, [('EDID', esp.zstr('NGVRTestCellLocation')), ('LCSR', lcsr), ('FULL', esp.zstr('NGVR Test Cell')),
                                      ('KSIZ', u32(1)), ('KWDA', u32(m.fid('LocTypeInteriorCell'))), ('ANAM', f32(1.0))])

    rng = m.plugins['Fallout4.esm'].by_id[DEBUG_RANGE]
    csubs = [('EDID', esp.zstr('NGVRTestCell')), ('FULL', esp.zstr('NGVR Test Cell')), ('DATA', rng.first('DATA'))]
    for st in ('XCLL', 'LTMP', 'XCLW', 'XCIM'):
        if rng.first(st) is not None:
            csubs.append((st, rng.first(st)))
    csubs.append(('XLCN', u32(location)))
    csubs.append(('XOWN', struct.pack('<III', m.fid('PlayerFaction'), 0, 0)))
    cell_rec = esp.Rec('CELL', cell, csubs)
    obj = cell & 0xFFFFFF
    cells = esp.Group(b'CELL', 0, [esp.Group(obj % 10, 2, [esp.Group((obj // 10) % 10, 3, [
        cell_rec, esp.Group(cell, 6, [esp.Group(cell, 8, b.persistent), esp.Group(cell, 9, b.temporary)])])])])

    groups = [esp.Group(b'NPC_', 0, [npc]), esp.Group(b'TERM', 0, terms), cells, talk(b, m, talker_base, talker),
              esp.Group(b'LCTN', 0, [lctn])]

    # The raiders hostile: the range's 27 dummies and the three melee ones are the game's DebugShootingRangeNPC, in RaiderFaction,
    # which has no relation to PlayerFaction at all, so the game counts them neutral (GetFactionRelation player 0, IsHostileToActor 0)
    # until they're hit or told to fight (`startcombat 14`). The game's IsHostileToActor wants both an enemy relation and an aggressive
    # actor: aggression 1 alone left the relation neutral (hr0, hr1), PlayerEnemyFaction alone made it enemy but not hostile (hr2).
    # They take NGVRTestRaider instead: the same record, also in PlayerEnemyFaction (the game's own faction that's an enemy of
    # PlayerFaction both ways) and aggressive (AIDT aggression 1; the template's flags 0x1c8b leave AI data to the record), so they're
    # hostile from the load. Its form id comes before the traps' and the rows after them, so with --hostile-raiders each of those is
    # one higher than in the plugin built without, the one installed.
    if hostile:
        dummy = m.fid('DebugShootingRangeNPC')
        raider = b.new()
        rsubs = []
        for st, d in m.rec('DebugShootingRangeNPC').subs:
            if st == 'EDID':
                d = esp.zstr('NGVRTestRaider')
            elif st == 'AIDT':
                d = bytes([1]) + d[1:]
            rsubs.append((st, d))
            if st == 'SNAM' and not any(s == 'SNAM' and struct.unpack_from('<I', x)[0] == m.fid('PlayerEnemyFaction') for s, x in rsubs[:-1]):
                rsubs.append(('SNAM', struct.pack('<Ib', m.fid('PlayerEnemyFaction'), 0)))
        groups[0].items.append(esp.Rec('NPC_', raider, rsubs))
        moved = 0
        for r in b.persistent + b.temporary:
            if r.type == 'ACHR':
                for i, (st, d) in enumerate(r.subs):
                    if st == 'NAME' and d == u32(dummy):
                        r.subs[i] = ('NAME', u32(raider))
                        moved += 1
        print(f"{moved} dummies take NGVRTestRaider (base {raider & 0xFFF:03X}), in PlayerEnemyFaction and aggressive, so hostile from the load")
    # Row X: the traps, for [Physics] bHandsSetOffTraps (the user, 2026-11-19: "Add a pressure plate and tripwire to the test cell so I
    # can test this"). The game's handmade tripwire (178 long, 20 high, along x) and its pressure plate, each setting off a string of
    # can chimes, the alarm the game hangs by its traps (its origin at the top, 166 above its lowest can): a noise and a swing, no
    # harm. Each chimes reference names its trigger as its activate parent (XAPD, then XAPR: the parent and a delay), as the game's own
    # traps do (Fallout4.esm 185DF1 and 1875A2). Their ids come after every other, so those stay as they were.
    wire = b.place('TrapTripWire_Handmade', (600.0, -1650.0, 0.0), edid='NGVRTestTripwireRef')
    plate = b.place('TrapTrigPlate01', (1100.0, -1650.0, 0.0), edid='NGVRTestPressurePlateRef')
    for trigger, x, name in ((wire, 600.0, 'Tripwire'), (plate, 1100.0, 'PressurePlate')):
        b.place('TrapCanChimes01', (x, -1750.0, 175.0), extra=[('XAPD', bytes([0])), ('XAPR', struct.pack('<If', trigger, 0.0))],
                edid=f'NGVRTest{name}ChimesRef')
    # The arena: a navmesh on the yard's empty east end (x 3200 to ARENA_X1, y -1760 to -800, past the dead raider), so an actor there can
    # walk: a raider placed by tools/testcell/ngvr-raider.txt comes at the player (the play test of 2026-11-20: "The raider doesn't
    # attack"; rdr1 hit only from 105 units, where it stood). Only there: the range's dummies and the yard's melee ones keep standing
    # where they're put, with no navmesh under them. Its form id comes after every other.
    arena = b.new()
    # It ends at ARENA_GAP: the grenadier's island east of the gap is made last (below).
    b.temporary.append(esp.Rec('NAVM', arena, [('NVNM', navmesh(cell, 3200.0, ARENA_GAP[0], -1760.0, -800.0, 6, 3)), ('MNAM', b'')]))
    # Row L: novice locks, for [Terminal] bSkipHacking and [Lockpick] bSkip and bVR (the user, 2026-11-20: "put some locked computers
    # and cases with novice level in the testcell"). XLOC level 0 is novice, as the yard's safe has it. The terminals are NGVR's own,
    # whose first page says it was unlocked; several of each, as a lock stays open in a save once picked. Their ids come after every
    # other.
    locked_wall, locked_desk = b.new(), b.new()
    terms.append(terminal(m, locked_wall, 'NGVRTestTerminalLockedWall', 'DefaultTerminalWall', 'The locked wall terminal',
                          [('Unlocked', 'This terminal was locked at novice.')]))
    terms.append(terminal(m, locked_desk, 'NGVRTestTerminalLockedDesk', 'DefaultTerminalDesk', 'A locked desk terminal',
                          [('Unlocked', 'This terminal was locked at novice.')]))
    novice = [('XLOC', bytes(16))]
    lx = 1500.0
    lo, hi = m.bounds('BldConcSmWall01')
    b.place('BldConcSmWall01', (lx, -1650.0 + lo[0], 0.0), (0.0, 0.0, math.pi / 2))
    locked = [b.place(locked_wall, (lx, -1650.0, 0.0), (0.0, 0.0, SOUTH), extra=novice, edid='NGVRTestLockedTerminalWallRef')]
    for i in range(3):
        lx += 350.0
        b.place('OfficeDesk01', (lx, -1650.0, 0.0), (0.0, 0.0, SOUTH))
        locked.append(b.place(locked_desk, (lx, -1650.0, 0.0), (0.0, 0.0, SOUTH), extra=novice, edid=f'NGVRTestLockedTerminalDesk{i + 1}Ref'))
    lx += 200.0
    for e in ['Loot_Prewar_Safe', 'FootLocker01', 'Prewar_Locker_01', 'Loot_AmmoBox', 'Loot_Toolbox']:
        lo, hi = m.bounds(e)
        lx += -lo[0] + 40.0
        locked.append(b.place(e, (lx, -1650.0, 0.0), (0.0, 0.0, SOUTH), extra=novice,
                              edid=f"NGVRTestLocked{e.replace('Loot_', '').replace('_', '')}Ref"))
        lx += hi[0]
    if lx > 3150.0:
        raise SystemExit(f"the locked row reaches x {lx:.0f}, into the arena's navmesh at 3200")
    # A desk with two holotapes in it, a voice log and a Pip-Boy game, and a third, a voice log, loose on top, for the card's Play line
    # (the user's play test of 2026-11-22, item 1: "Place a holotape in the test cell so I can test this"), at the end of row C. Its
    # forms are the last made, so every earlier one keeps its id and the harness's recipes that name them still work.
    holotape_desk, holotape_ref = b.new(), b.new()
    lo, hi = m.bounds('OfficeDesk01')
    hx = row_c_end - lo[0] + 40.0
    b.place(holotape_desk, (hx, -1050.0, 0.0), (0.0, 0.0, SOUTH), fid=holotape_ref, edid='NGVRTestHolotapeDeskRef')
    loose = b.place('BoSHolotapeCITReconReport', (hx, -1050.0, hi[2] + 1.0), (0.0, 0.0, SOUTH), edid='NGVRTestLooseHolotapeRef')
    print(f"the holotape desk: base {holotape_desk & 0xFFF:03X}, reference {holotape_ref & 0xFFF:03X}, the loose holotape {loose & 0xFFF:03X}, "
          f"at ({hx:.0f} -1050), its top at z {hi[2]}")
    groups.insert(0, esp.Group(b'CONT', 0, [holotapes(m, holotape_desk, 'NGVRTestHolotapeDesk', 'OfficeDesk01', 'Desk',
                                                      ['BoSHolotapeGenericPersonalLog', 'Grognak_HolotapeGame'])]))
    # A table east of the holotape desk with a comic, a bobblehead and a long note (the user, 2026-11-26: "place a comic, bobblehead,
    # and also a multi-page note in the test cell"). The comic and the bobblehead open the featured item's menu as they're picked up,
    # the note the book menu. The note is this plugin's own, the game's paper note with its own text: a master's text is an index into
    # its strings files. These are the last forms made, so every earlier one keeps its id.
    note = b.new()
    tlo, thi = m.bounds('MetalTable01')
    tx = hx + hi[0] - tlo[0] + 60.0
    if tx + thi[0] > 3150.0:
        raise SystemExit(f"the comic table reaches x {tx + thi[0]:.0f}, into the arena's navmesh at 3200")
    b.place('MetalTable01', (tx, -1050.0, 0.0))
    span = (thi[0] - tlo[0]) - 20.0
    things = []
    for i, base in enumerate(['PerkMagGrognakTheBarbarian09', 'BobbleHead_Repair', note]):
        px = tx + tlo[0] + 10.0 + span * (i + 0.5) / 3.0
        things.append(b.place(base, (px, -1050.0 + (thi[1] + tlo[1]) / 2.0, float(thi[2]) + 2.0), (0.0, 0.0, SOUTH),
                              edid=['NGVRTestComicRef', 'NGVRTestBobbleheadRef', 'NGVRTestLongNoteRef'][i]))
    groups.insert(0, esp.Group(b'BOOK', 0, [long_note(m, note, 'NGVRTestLongNote', 'Vault81OldOverseerTerminalNote', 'NGVR Test Note',
                                                       NOTE_LONG)]))
    print(f"the comic table at ({tx:.0f} -1050), its top at z {thi[2]}: references for prid: comic {things[0] & 0xFFF:03X}, bobblehead "
          f"{things[1] & 0xFFF:03X}, note {things[2] & 0xFFF:03X} (the note's base {note & 0xFFF:03X}), the note {len(NOTE_LONG)} characters")
    # The grenadier, for catching thrown grenades (the user, 2026-11-26: "add a raider that throws grenades to see if I can catch
    # those"): the game's LvlRaiderGrenade (a pipe pistol and one frag grenade) with GRENADIER_COUNT frag grenades and no gun, so only
    # grenades come at the player. Its inventory its own (the template's flag 0x100 off: with it, grn1 had the template's one grenade
    # and pistol), and its AI data (0x10 off): the grenade raider's, very aggressive and foolhardy, with an attack radius as the game's
    # Aggro raiders have; with the template's, which has none, it took 24 s to notice the player 1600 units off (grn21). An NPC doesn't
    # use up what it throws (grn16: 50 before and after its throws). Not placed: `bat ngvr-grenadier` (tools/testcell/ngvr-grenadier.txt)
    # places one ahead of the player, who stands on the crate below (`bat ngvr-crate`) out of its reach, so it stands off and throws
    # (grn44; with the game's own settings it killed the player in 30 s, grn17); with the player on the floor it comes and punches
    # (grn4, grn10, grn33). Made before the crate, so every earlier form keeps its id.
    grenadier = b.new()
    gsubs, items = [], 0
    for st, d in m.rec('LvlRaiderGrenade').subs:
        if st == 'EDID':
            d = esp.zstr('NGVRTestGrenadier')
        elif st == 'ACBS':   # its inventory and AI data its own
            tflags, = struct.unpack_from('<H', d, 14)
            d = d[:14] + struct.pack('<H', tflags & ~0x110) + d[16:]
        elif st == 'AIDT':   # it attacks inside GRENADIER_ATTACK_RADIUS, as the game's Aggro raiders do (AIDT byte 6 and the attack radius)
            d = d[:6] + bytes([1]) + d[7:16] + struct.pack('<I', GRENADIER_ATTACK_RADIUS) + d[20:]
        elif st == 'CNTO':
            fid, n = struct.unpack('<Ii', d)
            if fid == m.fid('LL_PipeGun_Pistol_SemiAuto'):
                continue
            if fid == m.fid('fragGrenade'):
                d = struct.pack('<Ii', fid, GRENADIER_COUNT)
            items += 1
        gsubs.append((st, d))
        if st == 'OBND':
            gsubs.append(('FULL', esp.zstr('Test Grenadier')))
    gsubs = [(st, u32(items) if st == 'COCT' else d) for st, d in gsubs]
    next(g for g in groups if g.label == b'NPC_').items.append(esp.Rec('NPC_', grenadier, gsubs))
    # The yard's dead raider is a dead grenadier: as the game's LvlRaider it started dead with a gun of its own, and the grenadier
    # walked from the arena to it and came back with a pipe gun and .38 rounds (grx11, grx12, the body disabled by the crate bat; grx4,
    # grx5 the same walk). No pipe gun lay within 20 m of it (bdy1), so it came off the body. The grenadier's record carries none
    # (bdy0: none there either, the body still taken by a grip; grx14 to grx16 no walk). No new form: every id stays.
    dead = next(r for r in b.persistent if r.type == 'ACHR' and ('EDID', esp.zstr('NGVRTestDeadRaiderRef')) in r.subs)
    dead.subs = [('NAME', u32(grenadier)) if st == 'NAME' else (st, d) for st, d in dead.subs]
    # Shipping crates side by side east of the arena's navmesh, each 184 by 451 and 176 high, for the player to stand on while grenadiers throw at them (the play test of
    # 2026-11-27: "The first raider immediately found a gun, the second threw one grenade ... all subsequent ones just go for melee").
    # A navmesh never held the grenadier: it walked off it to a player on the floor and punched (grn30 to grn33). On the crate it can't
    # reach them, so it stands off 1000 to 1200 units and throws (grn44: eight grenades in 20 s, 112.5 each). `bat ngvr-crate` puts the
    # player there. From the crates too the grenadier walked to the dead raider for its gun and came back shooting (grx4, grx5, grx11,
    # grx12), till that body was made a grenadier's (above). `bat ngvr-grenadier`, run from there, places one ahead of them. On one crate a blast knocked the player off after
    # 20 s (grn45), so three; and the blasts push the player east along them (x 6450 to 6751 in 60 s, 18 grenades: grx20), off the
    # third's end to the floor behind it, where the grenadier can't see them ("can't see", visual -20 from 25) and stops throwing. So a
    # fourth east, to the floor's end, and the bat puts the player on the first: 644 units to be pushed, not 276; grx21, grx22 stayed on
    # (x 6587, 6476), seen to the end. It still went quiet after 17 and 11 hits in sight, as grx19 did on the crates. One bat can't do both: its lines run in one frame,
    # and its placeatme placed the grenadier where the player stood before the bat (grn39 to grn41). The last form made, so every
    # earlier one keeps its id.
    cx, cy = GRENADIER_CRATE
    for dx in (-184.0, 0.0, 184.0, 368.0):
        b.place('ShippingCrate01Blue', (cx + dx, cy, 0.0))
    # The grenadier's island: the arena east of ARENA_GAP, its own navmesh with none joining it to the raider's. On one navmesh to
    # x 3200 the grenadier backed off to 1,850 to 2,050 units from the player and stopped throwing there for good (grx24, grx25: one
    # launch every 2.8 s up to ~1,840, none past it even when it came back to 1,700; a move closer and it threw again at once). Its
    # grenades reach ~1,700 to 1,750 (the farthest hits 1,667 to 1,749 in grx24 to grx27; launches past that miss). From here it is
    # at most ~1,450 off. Made after every other form but the two crates below: a new form goes after those.
    island = b.new()
    b.temporary.append(esp.Rec('NAVM', island, [('NVNM', navmesh(cell, ARENA_GAP[1], ARENA_X1, -1760.0, -800.0, 3, 3)), ('MNAM', b'')]))
    # Throwing on, it pushed the player the length of the row and off the floor's end (grx26, grx27: 37 and 38 hits in 110 s, x 6266
    # to 6930). A fifth crate on the third, a wall at the player's back: they stopped against it at x 6517 (grx28, grx29), but the
    # push runs ~20 degrees north of east (y -1280 to -1199 over x 6266 to 6483), so they slid north along it, off the row's north
    # edge (y -1056) to the floor behind (y -1031; out of sight in grx29). A sixth, turned across the row on the first two along
    # that edge: the two walls make a corner, open to the south-west where the grenadier stands; the bat starts the player at y -1380.
    # The push ran east or north of east in all six runs on the island (grx26 to grx31); the grenadier's y was never read, so one
    # south of east, along the east wall and off the south edge 127 units from the start, isn't ruled out.
    # grx30, grx31: held at (6517 -1326) and (6517 -1265), 1,357 and 1,426 units off, 47 and 48 launches one every 2.8 s and 45 hits
    # each, to the end: the player's 5,000 extra health ran out at ~148 s.
    b.place('ShippingCrate01Blue', (cx + 184.0, cy, 176.0))
    b.place('ShippingCrate01Blue', (cx + 92.0 - 227.0, cy + 224.0 - 92.0, 176.0), (0.0, 0.0, math.pi / 2))
    print(f"the grenadier (NGVRTestGrenadier, 'Test Grenadier'): base {grenadier & 0xFFF:03X}, {GRENADIER_COUNT} frag grenades, no gun")
    print(f"the grenadier's four crates from x {cx - 276:.0f} to {cx + 460:.0f} at y {cy:.0f}, 176 high, a fifth on the third from x {cx + 92:.0f}, a sixth across the first two at y {cy + 40:.0f} to {cy + 224:.0f}; the arena's navmesh x 3200 to {ARENA_X1:.0f} with no navmesh from {ARENA_GAP[0]:.0f} to {ARENA_GAP[1]:.0f}")
    print(f"the locked row (novice), references for prid: {' '.join(f'{r & 0xFFF:03X}' for r in locked)}; it ends at x {lx:.0f}")
    print(f"{copied} references copied from DebugRange, {len(b.persistent) + len(b.temporary)} in the cell, forms 0x800 to {b.next - 1:#x}")
    print(f"for ngvr.prid, the low 12 bits of the runtime ids (FE, the light slot, then these): talker {talker_base & 0xFFF:03X}, "
          f"wall terminal {wall_term & 0xFFF:03X}, desk terminal {desk_term & 0xFFF:03X}; references (plain prid): talker {talker & 0xFFF:03X}, "
          f"workshop {workshop & 0xFFF:03X}, tripwire {wire & 0xFFF:03X}, pressure plate {plate & 0xFFF:03X}")
    return groups, b.next


def count(items):
    n = 0
    for i in items:
        n += 1
        if isinstance(i, esp.Group):
            n += count(i.items)
    return n


def write(path, m, groups, next_id):
    body = b''.join(g.bytes() for g in groups)
    hsubs = [('HEDR', struct.pack('<fII', 1.0, count(groups), next_id)), ('CNAM', esp.zstr('NGVR')),
             ('SNAM', esp.zstr('NGVR test cell: coc NGVRTestCell. Built by tools/testcell/build.py.'))]
    for name in m.names:
        hsubs += [('MAST', esp.zstr(name)), ('DATA', bytes(8))]
    hsubs.append(('INTV', u32(0)))
    head = esp.Rec('TES4', 0, hsubs, flags=0x200).bytes()
    with open(path, 'wb') as f:
        f.write(head + body)


def install(plugins_txt):
    lines = open(plugins_txt, encoding='utf-8-sig').read().splitlines()
    if any(l.lstrip('*').lower() == NAME.lower() for l in lines):
        print(f"{NAME} is already in {plugins_txt}")
        return
    shutil.copyfile(plugins_txt, plugins_txt + '.ngvr-before')
    with open(plugins_txt, 'a', encoding='utf-8') as f:
        f.write(('' if not lines or open(plugins_txt, 'rb').read().endswith(b'\n') else '\n') + '*' + NAME + '\n')
    print(f"added *{NAME} to {plugins_txt}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--data', default=GAME_DATA)
    ap.add_argument('--out')
    ap.add_argument('--no-dlc', action='store_true')
    ap.add_argument('--install', metavar='PLUGINS_TXT')
    ap.add_argument('--hostile-raiders', action='store_true', help="the dummies hostile and in combat from the load, for the enemy bar's tests")
    ap.add_argument('--passive-raiders', action='store_true', help="the default: the dummies as the game has them, not hostile until hit")
    a = ap.parse_args()
    m = Masters(a.data, not a.no_dlc)
    if a.hostile_raiders and a.passive_raiders:
        raise SystemExit("--hostile-raiders and --passive-raiders together")
    groups, next_id = build(m, a.hostile_raiders)
    out = a.out or os.path.join(a.data, NAME)
    write(out, m, groups, next_id)
    print(f"wrote {out} ({os.path.getsize(out)} bytes), masters {', '.join(m.names)}")
    if a.install:
        install(a.install)


if __name__ == '__main__':
    main()
