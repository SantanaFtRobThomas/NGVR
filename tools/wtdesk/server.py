#!/usr/bin/env python3
"""wtdesk: the weapon test's desktop tool, a page to run beside the game ([WeaponTest] in NGVR-dev.ini).

Pick a gun and its scope and magazine, put it in the queue and in your hand with ammo, and judge each queued config OK or NOK with a
note. It works through the weapon test's folder (Data/F4SE/Plugins/NGVR-WeaponTest):

  catalog.json  every gun and its parts, written by the game when the test starts (parts.json, from tools/magpose/wtparts.py, if not)
  slots.json    each gun's other attach points (a muzzle, a barrel) and the mods that fit, from tools/magpose/wtparts.py --only-slots;
                without it only the scope and magazine are offered
  queue.json    the configs to test; this tool adds to it and takes away what it added, keeping the rest as it is
  results.json  every verdict; written by the game, and by this tool only while the game isn't running
  command.json  this tool's commands to the game ([WeaponTest] bDesktop), rewritten every 2 s while a page is open, so the game knows
  status.json   the game's answer: what's in hand, what its read-back found, the panel's lines, and the answer to the last command

The game builds and judges: a verdict given here while the game runs goes to the game, for the config in hand, and is saved with what
the game read back from the gun. With the game shut it's written into results.json here, with nothing read back.

Other mods are offered only when the game's NGVR.dll builds them: the running game says so in status.json, and with the game shut the
installed NGVR.dll beside the folder is looked in for the list it would send (--dll names another).

    python3 -I tools/wtdesk/server.py [--folder DIR] [--port 8766] [--dll FILE] [--open]

Then open http://127.0.0.1:8766/ (--open does). NGVR_GAME names the game's folder as build.sh reads it.
"""
import argparse
import copy
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import webbrowser
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
WEB = os.path.join(HERE, 'web')
DEFAULT_GAME = os.environ.get('NGVR_GAME', '/run/media/callum/gam/steamapps/common/Fallout 4')   # as build.sh
DEFAULT_FOLDER = os.path.join(DEFAULT_GAME, 'Data', 'F4SE', 'Plugins', 'NGVR-WeaponTest')
PING_SECONDS = 2.0       # the command file rewritten this often while a page is open (the game counts the tool gone after 6 s)
PAGE_SECONDS = 10.0      # a page that hasn't asked for this long is taken to be shut
ANSWER_SECONDS = 6.0     # status.json older than this: the game isn't answering
VERDICTS = ('OK', 'NOK')


def now_ms():
    return int(time.time() * 1000)


def explosive_count(body):
    """An explosive's stack from a request, 1 to 100, or None."""
    n = body.get('count')
    if n is None:
        return None
    n = int(n)
    if not 1 <= n <= 100:
        raise ValueError('count from 1 to 100')
    return n


def command_text(c):
    """The command file's text, as the game's ParseCommand reads it (tests/data/wtdesk-command.json is one): ping, serial and do first,
    then whichever of id, weapon, verdict, note, ammo, ammoForm (the kind to give) and count (an explosive's stack) the command has."""
    out = {'ping': int(c['ping']), 'serial': int(c['serial']), 'do': c.get('do', '')}
    for k in ('id', 'weapon', 'verdict', 'note', 'ammo', 'ammoForm', 'count'):
        if c.get(k) is not None:
            out[k] = int(c[k]) if k in ('ammo', 'count') else c[k]
    return json.dumps(out, ensure_ascii=False)


def read_status(text):
    """status.json as the game writes it (src/WeaponTestLogic.h StatusJson; tests/data/wtdesk-status.json is one). None if unreadable."""
    try:
        s = json.loads(text)
    except ValueError:
        return None
    if not isinstance(s, dict) or s.get('version') != 1:
        return None
    s.setdefault('hand', {})
    s.setdefault('ammo', {})
    s.setdefault('panel', [])
    s.setdefault('features', [])
    return s


def label(option, options):
    """An option's label as the game's panel gives it (WeaponTestLogic.h Label): its name, with its editor ID (or key) when another
    option there has the same name; 'none' for the empty one."""
    if not option.get('key'):
        return 'none'
    ident = option.get('edid') or option['key']
    name = option.get('name') or ''
    if not name:
        return ident
    if sum(1 for o in options if (o.get('name') or '') == name) > 1:
        return '%s (%s)' % (name, ident)
    return name


def normal_key(key):
    """A form's key as NGVR writes it (WeaponTestLogic.h NormalKey): the plugin in lower case, | and six hex digits."""
    key = (key or '').strip()
    if '|' not in key:
        return key
    plugin, ident = key.rsplit('|', 1)
    plugin, ident = plugin.strip(), ident.strip()
    if ident[:2].lower() == '0x':
        ident = ident[2:]
    try:
        v = int(ident, 16)
    except ValueError:
        return key
    if not plugin or not ident or len(ident) > 8:
        return key
    return '%s|%06x' % (plugin.lower(), v)


def game_running():
    """Whether Fallout4.exe runs on this machine, as far as can be told."""
    try:
        if os.name == 'nt':
            out = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq Fallout4.exe', '/NH'], capture_output=True, text=True, timeout=5).stdout
            return 'Fallout4.exe' in out
        return subprocess.run(['pgrep', '-x', 'Fallout4.exe'], capture_output=True, timeout=5).returncode == 0
    except (OSError, subprocess.SubprocessError):
        return False


class Cached:
    """A JSON file read again only when it changes."""
    def __init__(self, path):
        self.path = path
        self.stamp = None
        self.value = None
        self.error = ''

    def get(self):
        try:
            st = os.stat(self.path)
            stamp = (st.st_mtime_ns, st.st_size)
        except OSError:
            self.stamp, self.value, self.error = None, None, ''
            return None
        if stamp != self.stamp:
            self.stamp = stamp
            try:
                with open(self.path, encoding='utf-8') as f:
                    self.value = json.load(f)
                self.error = ''
            except (OSError, ValueError) as e:
                self.value, self.error = None, str(e)
        return self.value


def write_whole(path, text):
    tmp = path + '.wtdesk-tmp'
    with open(tmp, 'w', encoding='utf-8', newline='') as f:
        f.write(text)
    os.replace(tmp, path)


class Desk:
    def __init__(self, folder, running=game_running, dll=None):
        self.folder = folder
        self.running = running
        self.dll = dll or os.path.join(os.path.dirname(folder), 'NGVR.dll')
        self.dll_features = (None, [])
        self.lock = threading.Lock()
        self.files = {n: Cached(os.path.join(folder, n + '.json')) for n in ('catalog', 'parts', 'queue', 'results', 'slots')}
        self.command = None        # the last command written: what each ping keeps
        self.page_seen = 0.0       # when a page last asked for the state
        self.backed_up = False     # queue.json kept aside before this run's first change
        self.results_backed_up = False
        self.made_here = set()     # queue ids this tool added this run
        self.running_at = (0.0, False)
        self.catalog_cache = (None, None)

    def path(self, name):
        return os.path.join(self.folder, name)

    # ---- The catalog ---------------------------------------------------------------------------------------------------------
    def catalog(self):
        """Every gun with its stock mods, scopes and magazines (the stock part first), from catalog.json, or parts.json without it."""
        cat, parts, slots = self.files['catalog'].get(), self.files['parts'].get(), self.files['slots'].get()
        stamp = (self.files['catalog'].stamp, self.files['parts'].stamp, self.files['slots'].stamp)
        if self.catalog_cache[0] == stamp:
            return self.catalog_cache[1]
        guns, source = [], ''
        if isinstance(cat, dict) and isinstance(cat.get('weapons'), list):
            source = 'catalog.json (%s)' % cat.get('made', '?')
            for w in cat['weapons']:
                guns.append({'key': w.get('key', ''), 'name': w.get('name', ''), 'edid': w.get('edid', ''), 'kind': w.get('kind', 'gun'), 'stock': w.get('stock', []),
                             'scopes': w.get('scopes') or [{'key': ''}], 'magazines': w.get('magazines') or [{'key': ''}]})
        elif isinstance(parts, dict) and isinstance(parts.get('guns'), dict):
            # Without the game's catalog the stock part isn't known: "stock" here is the part the game's default template puts on.
            source = 'parts.json (%s); start the weapon test in game once for catalog.json' % parts.get('made', '?')
            for key, w in parts['guns'].items():
                guns.append({'key': normal_key(key), 'name': w.get('name', ''), 'edid': w.get('edid', ''), 'kind': 'gun', 'stock': [],
                             'scopes': [{'key': ''}] + (w.get('scopes') or []), 'magazines': [{'key': ''}] + (w.get('magazines') or [])})
        by_gun = slots.get('guns', {}) if isinstance(slots, dict) and isinstance(slots.get('guns'), dict) else {}
        by_gun = {normal_key(k): v for k, v in by_gun.items()}
        for g in guns:
            g['plugin'] = g['key'].split('|')[0]
            for slot in ('scopes', 'magazines'):
                for o in g[slot]:
                    o['key'] = normal_key(o.get('key', ''))
                    o['label'] = label(o, g[slot])
            g['slots'] = []
            for s in (by_gun.get(g['key']) or {}).get('slots', []):
                mods = [dict(m, key=normal_key(m.get('key', ''))) for m in s.get('mods', []) if m.get('key')]
                if not any(m['key'] != normal_key(s.get('stock', '')) for m in mods):
                    continue   # the stock part alone: nothing to pick
                for m in mods:
                    m['label'] = label(m, mods)
                g['slots'].append({'slot': s.get('slot', ''), 'name': s.get('name') or s.get('slot', ''), 'stock': normal_key(s.get('stock', '')),
                                   'mods': mods})
        if slots:
            source += '; other slots from slots.json (%s)' % slots.get('made', '?')
        guns.sort(key=lambda g: (g['name'].lower(), g['key']))
        out = {'source': source, 'guns': guns, 'stamp': '%s/%s/%s' % stamp, 'haveSlots': bool(by_gun)}
        self.catalog_cache = (stamp, out)
        return out

    def gun(self, key):
        key = normal_key(key)
        return next((g for g in self.catalog()['guns'] if g['key'] == key), None)

    # ---- The queue and results -----------------------------------------------------------------------------------------------
    def queue_doc(self):
        q = self.files['queue'].get()
        if q is None:
            if os.path.exists(self.path('queue.json')):
                raise ValueError('queue.json can\'t be read: %s' % self.files['queue'].error)
            return {'configs': []}
        if isinstance(q, list):
            return {'configs': q}
        if not isinstance(q, dict) or not isinstance(q.get('configs'), list):
            raise ValueError('queue.json has no "configs" list')
        return q

    def results(self):
        r = self.files['results'].get()
        return r if isinstance(r, list) else []

    def write_queue(self, doc):
        path = self.path('queue.json')
        if not self.backed_up and os.path.exists(path):
            shutil.copy2(path, path + '.before-wtdesk')   # this run's first change kept aside
            self.backed_up = True
        write_whole(path, json.dumps(doc, indent=1, ensure_ascii=False) + '\n')
        self.files['queue'].stamp = None

    def new_id(self, configs):
        ids = {c.get('id') for c in configs if isinstance(c, dict)}
        base = time.strftime('desk-%m%d-%H%M%S')
        n, ident = 1, base
        while ident in ids:
            n += 1
            ident = '%s-%d' % (base, n)
        return ident

    def add_config(self, weapon, scope, magazine, why, mods=()):
        g = self.gun(weapon)
        if g is None:
            raise ValueError('no gun %s in the catalog' % weapon)
        scope, magazine = normal_key(scope), normal_key(magazine)
        if scope and not any(o['key'] == scope for o in g['scopes']):
            raise ValueError('%s has no scope %s' % (g['name'], scope))
        if magazine and not any(o['key'] == magazine for o in g['magazines']):
            raise ValueError('%s has no magazine %s' % (g['name'], magazine))
        keep, used = [], set()
        for key in (normal_key(m) for m in mods or ()):
            slot = next((s for s in g['slots'] if any(m['key'] == key for m in s['mods'])), None)
            if slot is None:
                raise ValueError('%s has no slot for the mod %s' % (g['name'], key))
            if slot['slot'] in used:
                raise ValueError('two mods for %s\'s %s' % (g['name'], slot['name']))
            used.add(slot['slot'])
            if key != slot['stock']:
                keep.append(key)
        if keep and 'mods' not in self.features():
            raise ValueError('the game\'s NGVR.dll doesn\'t build other mods: install one that does, or queue the scope and magazine only')
        with self.lock:
            doc = copy.deepcopy(self.queue_doc())
            ident = self.new_id(doc['configs'])
            entry = {'id': ident, 'weapon': g['key'], 'scope': scope, 'magazine': magazine}
            if keep:
                entry['mods'] = keep
            entry['why'] = why or ''
            doc['configs'].append(entry)
            self.write_queue(doc)
            self.made_here.add(ident)
        return ident

    def remove_config(self, ident):
        with self.lock:
            doc = copy.deepcopy(self.queue_doc())
            before = len(doc['configs'])
            doc['configs'] = [c for c in doc['configs'] if not (isinstance(c, dict) and c.get('id') == ident)]
            if len(doc['configs']) == before:
                raise ValueError('no config %s in the queue' % ident)
            self.write_queue(doc)

    def queue_view(self):
        """The queue's configs with their parts' labels and their verdicts, the latest last."""
        verdicts = {}
        for r in self.results():
            if isinstance(r, dict) and r.get('queue'):
                verdicts.setdefault(r['queue'], []).append({k: r.get(k) for k in ('id', 'time', 'verdict', 'note', 'capacity', 'matched', 'build')})
        out = []
        for c in self.queue_doc()['configs']:
            if not isinstance(c, dict):
                continue
            g = self.gun(c.get('weapon', ''))
            row = {'id': c.get('id', ''), 'weapon': normal_key(c.get('weapon', '')), 'scope': normal_key(c.get('scope', '')),
                   'magazine': normal_key(c.get('magazine', '')), 'why': c.get('why', ''), 'verdicts': verdicts.get(c.get('id', ''), []),
                   'madeHere': c.get('id') in self.made_here or str(c.get('id', '')).startswith('desk-'),
                   'mods': [normal_key(m) for m in c.get('mods', []) if isinstance(m, str) and m.strip()] if isinstance(c.get('mods'), list) else []}
            row['modLabels'] = []
            for key in row['mods']:
                found = next(((s, m) for s in (g or {}).get('slots', []) for m in s['mods'] if m['key'] == key), None)
                row['modLabels'].append('%s: %s' % (found[0]['name'], found[1]['label']) if found else key)
            if g is None:
                row.update(name=row['weapon'], scopeLabel=row['scope'] or 'stock', magazineLabel=row['magazine'] or 'stock',
                           problem='no such gun in the catalog')
            else:
                row['name'] = g['name']
                for slot, field in (('scopes', 'scope'), ('magazines', 'magazine')):
                    key = row[field]
                    o = next((o for o in g[slot] if o['key'] == key), None) if key else g[slot][0]
                    row[field + 'Label'] = (o['label'] if o else key) + ('' if key else ' (stock)')
                    if key and o is None:
                        row['problem'] = '%s has no %s %s' % (g['name'], field, key)
            out.append(row)
        return out

    def results_to_write(self):
        """results.json read afresh to add to: none yet is an empty list, but one that's there and can't be read is never written
        over, so a verdict can't drop the others."""
        path = self.path('results.json')
        try:
            with open(path, encoding='utf-8') as f:
                text = f.read()
        except FileNotFoundError:
            return []
        except (OSError, UnicodeDecodeError) as e:
            raise ValueError('results.json can\'t be read (%s): nothing written; give the verdict in game' % e)
        if not text.strip():
            return []
        try:
            r = json.loads(text)
        except ValueError as e:
            raise ValueError('results.json can\'t be read (%s): nothing written; give the verdict in game' % e)
        if not isinstance(r, list):
            raise ValueError('results.json isn\'t a list: nothing written; give the verdict in game')
        return r

    def write_result(self, row, verdict, note):
        """A verdict written into results.json here, as the game writes one (WeaponTestLogic.h ResultJson), with nothing read back.
        Only while the game isn't running: the game holds the file in memory once it has read it."""
        g = self.gun(row['weapon'])
        scope_o = next((o for o in g['scopes'] if o['key'] == row['scope']), g['scopes'][0]) if g else {'key': row['scope']}
        mag_o = next((o for o in g['magazines'] if o['key'] == row['magazine']), g['magazines'][0]) if g else {'key': row['magazine']}
        with self.lock:
            results = self.results_to_write()
            ms = now_ms()
            entry = {'id': 'r%d-%d' % (ms, len(results) + 1), 'time': time.strftime('%Y-%m-%d %H:%M:%S'), 'build': 'wtdesk, the game shut',
                     'queue': row['id'], 'weapon': row['weapon'], 'weaponName': row['name'],
                     'scope': scope_o.get('key', ''), 'scopeName': scope_o.get('label', scope_o.get('key', '')),
                     'magazine': mag_o.get('key', ''), 'magazineName': mag_o.get('label', mag_o.get('key', '')),
                     'verdict': verdict, 'note': note, 'capacity': -1, 'matched': True, 'mods': []}
            if row.get('mods'):
                entry['asked'] = list(row['mods'])
            results.append(entry)
            path = self.path('results.json')
            if not self.results_backed_up and os.path.exists(path):
                shutil.copy2(path, path + '.before-wtdesk')   # this run's first verdict here: the file as it was, kept once
                self.results_backed_up = True
            write_whole(path, json.dumps(results, indent=1, ensure_ascii=False) + '\n')
            self.files['results'].stamp = None
        return entry['id']

    # ---- The game ------------------------------------------------------------------------------------------------------------
    def installed_features(self):
        """What the installed NGVR.dll's desktop link does, from the list it sends (WeaponTestLogic.h kDeskFeatures), read from the
        DLL's bytes; [] when it isn't there or has no link."""
        try:
            st = os.stat(self.dll)
        except OSError:
            return []
        stamp = (st.st_mtime_ns, st.st_size)
        if self.dll_features[0] != stamp:
            found = []
            try:
                with open(self.dll, 'rb') as f:
                    data = f.read()
                at = data.find(b'["build", "next"')
                if at >= 0:
                    end = data.find(b']', at)
                    found = json.loads(data[at:end + 1].decode('ascii'))
            except (OSError, ValueError, UnicodeDecodeError):
                found = []
            self.dll_features = (stamp, found)
        return self.dll_features[1]

    def features(self):
        """What the game's link does: the running game's word for it, else the installed NGVR.dll's."""
        s = self.status()
        if self.answering(s):
            return s.get('features', [])
        return self.installed_features()

    def status(self):
        try:
            with open(self.path('status.json'), encoding='utf-8') as f:
                s = read_status(f.read())
        except OSError:
            return None
        return s

    def answering(self, s):
        return bool(s) and time.time() * 1000 - float(s.get('time', 0)) <= ANSWER_SECONDS * 1000

    def game_is_running(self):
        at, was = self.running_at
        if time.time() - at > 3:
            self.running_at = (time.time(), self.running())
        return self.running_at[1]

    def send(self, **c):
        """A command, written as the next: its serial after any before it."""
        with self.lock:
            ms = now_ms()
            serial = max(ms, int(self.command['serial']) + 1) if self.command else ms
            self.command = dict(c, ping=ms, serial=serial)
            write_whole(self.path('command.json'), command_text(self.command))
        return serial

    def ping(self):
        """The last command written again with a new ping, while a page is open: the game writes status.json only while it's pinged."""
        if time.time() - self.page_seen > PAGE_SECONDS:
            return
        with self.lock:
            c = dict(self.command) if self.command else {'serial': 0, 'do': ''}
            c['ping'] = now_ms()
            self.command = c
            write_whole(self.path('command.json'), command_text(c))

    def verdict(self, ident, weapon, verdict, note):
        if verdict not in VERDICTS:
            raise ValueError('a verdict is OK or NOK')
        s = self.status()
        if self.answering(s):
            if 'verdict' not in s.get('features', []):
                raise ValueError('the game\'s NGVR.dll takes no verdicts from here')
            hand = s.get('hand', {})
            if hand.get('queue', '') != ident or (weapon and hand.get('weapon') != weapon):
                raise ValueError('%s isn\'t in hand: put it in hand first' % (ident or weapon))
            return {'via': 'game', 'serial': self.send(**{'do': 'verdict', 'id': ident, 'weapon': weapon or hand.get('weapon', ''),
                                                          'verdict': verdict, 'note': note})}
        if self.game_is_running():
            raise ValueError('the game is running but not answering (an NGVR.dll without the desktop link, [WeaponTest] bDesktop=0, '
                             'or the test off): give the verdict in game with its keys')
        row = next((r for r in self.queue_view() if r['id'] == ident), None)
        if row is None:
            raise ValueError('no config %s in the queue' % ident)
        return {'via': 'file', 'result': self.write_result(row, verdict, note)}

    def state(self):
        self.page_seen = time.time()
        s = self.status()
        answering = self.answering(s)
        try:
            queue, problem = self.queue_view(), ''
        except ValueError as e:
            queue, problem = [], str(e)
        last = self.command if self.command and self.command.get('do') else None
        answer = None
        if s and last and float(s.get('answered', 0)) == float(last['serial']):
            answer = s.get('answer', '')
        bad = self.files['results'].error
        if bad:
            problem = (problem + '; ' if problem else '') + 'results.json can\'t be read (%s): its verdicts aren\'t shown' % bad
        return {'folder': self.folder, 'catalog': self.catalog()['stamp'], 'queue': queue, 'queueProblem': problem,
                'features': s.get('features', []) if answering else self.installed_features(),
                'status': s if answering else None, 'answering': answering, 'gameRunning': self.game_is_running(),
                'statusAge': (time.time() * 1000 - float(s.get('time', 0))) / 1000 if s else None,
                'last': {'do': last.get('do'), 'id': last.get('id', ''), 'serial': last['serial']} if last else None, 'answer': answer}


# ---- The page and its API ------------------------------------------------------------------------------------------------------

class Handler(BaseHTTPRequestHandler):
    desk = None
    TYPES = {'.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8'}

    def log_message(self, fmt, *args):
        pass

    def reply(self, code, body, kind='application/json; charset=utf-8'):
        data = body if isinstance(body, bytes) else json.dumps(body, ensure_ascii=False).encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == '/api/state':
            return self.reply(200, self.desk.state())
        if path == '/api/catalog':
            return self.reply(200, self.desk.catalog())
        name = 'index.html' if path in ('/', '') else path.lstrip('/')
        full = os.path.normpath(os.path.join(WEB, name))
        if not full.startswith(WEB + os.sep) or not os.path.isfile(full):
            return self.reply(404, {'error': 'not found'})
        with open(full, 'rb') as f:
            self.reply(200, f.read(), self.TYPES.get(os.path.splitext(full)[1], 'application/octet-stream'))

    def do_POST(self):
        path = urlparse(self.path).path
        try:
            n = int(self.headers.get('Content-Length', 0))
            body = json.loads(self.rfile.read(n) or b'{}') if n else {}
            if not isinstance(body, dict):
                raise ValueError('a JSON object, please')
            d = self.desk
            if path == '/api/queue':
                mods = body.get('mods') or []
                if not isinstance(mods, list) or not all(isinstance(m, str) for m in mods):
                    raise ValueError('mods: a list of plugin|id')
                ident = d.add_config(body.get('weapon', ''), body.get('scope', ''), body.get('magazine', ''), body.get('why', ''), mods)
                out = {'id': ident}
                if body.get('build'):
                    out['serial'] = d.send(**{'do': 'build', 'id': ident, 'ammo': body.get('ammo'), 'count': explosive_count(body)})
                return self.reply(200, out)
            if path == '/api/queue/remove':
                d.remove_config(body.get('id', ''))
                return self.reply(200, {'ok': True})
            if path == '/api/verdict':
                return self.reply(200, d.verdict(body.get('id', ''), normal_key(body.get('weapon', '')), body.get('verdict', ''), body.get('note', '')))
            if path == '/api/command':
                verb = body.get('do', '')
                if verb not in ('build', 'next', 'ammo', 'again', 'close'):
                    raise ValueError('no command %r' % verb)
                ammo = body.get('ammo')
                if ammo is not None:
                    ammo = int(ammo)
                    if not 0 <= ammo <= 100000:
                        raise ValueError('ammo from 0 to 100000')
                # Another kind of ammo to give, one the game's status offers for the gun in hand (it refuses any other).
                kind = normal_key(body.get('ammoForm') or '') if verb == 'ammo' else ''
                if kind and not re.fullmatch(r'[^|]+\|[0-9a-f]{6}', kind):
                    raise ValueError('ammoForm is plugin|id')
                return self.reply(200, {'serial': d.send(**{'do': verb, 'id': body.get('id') or None, 'ammo': ammo, 'ammoForm': kind or None,
                                                            'count': explosive_count(body)})})
            return self.reply(404, {'error': 'not found'})
        except (ValueError, TypeError, OSError) as e:
            return self.reply(400, {'error': str(e)})


def pinger(desk, stop):
    while not stop.wait(PING_SECONDS):
        try:
            desk.ping()
        except OSError as e:
            print('wtdesk: the command file couldn\'t be written: %s' % e, file=sys.stderr)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--folder', default=DEFAULT_FOLDER, help="the weapon test's folder (Data/F4SE/Plugins/NGVR-WeaponTest)")
    ap.add_argument('--port', type=int, default=8766)
    ap.add_argument('--dll', help="the installed NGVR.dll, looked in for what its link does (default: beside the folder)")
    ap.add_argument('--open', action='store_true', help='open the page in the browser')
    a = ap.parse_args(argv)
    if not os.path.isdir(a.folder):
        sys.exit('no folder %s: give the weapon test\'s folder with --folder, or the game\'s with NGVR_GAME' % a.folder)
    desk = Desk(os.path.abspath(a.folder), dll=a.dll)
    Handler.desk = desk
    server = ThreadingHTTPServer(('127.0.0.1', a.port), Handler)
    stop = threading.Event()
    threading.Thread(target=pinger, args=(desk, stop), daemon=True).start()
    url = 'http://127.0.0.1:%d/' % a.port
    print('wtdesk: %s, for %s (Ctrl+C stops it)' % (url, desk.folder))
    if a.open:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        server.server_close()


if __name__ == '__main__':
    main()
