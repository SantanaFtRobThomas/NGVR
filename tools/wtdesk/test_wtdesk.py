#!/usr/bin/env python3
"""test_wtdesk.py: the desktop tool's checks, on a scratch folder of its own (never the game's).

The command file is held to tests/data/wtdesk-command.json and the status file to tests/data/wtdesk-status.json, the same texts the
game's tests/WeaponTestTests.cpp reads and writes, so the two sides agree. Then the queue, verdicts with the game shut, answering and
running but not answering, and the HTTP API.

    python3 -I tools/wtdesk/test_wtdesk.py
"""
import json
import os
import shutil
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import server  # noqa: E402

failed = 0


def check(cond, what):
    global failed
    if not cond:
        failed += 1
        print('FAILED:', what)


def data(name):
    with open(os.path.join(REPO, 'tests', 'data', name), encoding='utf-8') as f:
        return f.read()


CATALOG = {'made': '2026-11-29 14:00:00', 'scopeSlot': 'ap_gun_Scope', 'magazineSlot': 'ap_gun_Mag', 'guns': 2, 'combinations': 3,
           'weapons': [
               {'key': 'fallout4.esm|004822', 'name': '10mm Pistol', 'edid': 'w10mm', 'combinations': 2, 'stock': ['fallout4.esm|04a7d5'],
                'scopes': [{'key': '', 'name': '', 'edid': ''}],
                'magazines': [{'key': 'fallout4.esm|04a7d5', 'name': 'Standard Magazine', 'edid': ''},
                              {'key': 'fallout4.esm|18e5a8', 'name': 'Large Magazine', 'edid': 'mod_10mm_Mag_Large'}]},
               {'key': 'fallout4.esm|0df42e', 'name': 'Assault Rifle', 'edid': '', 'combinations': 1, 'stock': [],
                'scopes': [{'key': 'fallout4.esm|0a0a0a', 'name': 'Sights', 'edid': 'a'}, {'key': 'fallout4.esm|0b0b0b', 'name': 'Sights', 'edid': 'b'}],
                'magazines': [{'key': '', 'name': '', 'edid': ''}]}]}
QUEUE = {'configs': [{'id': 'q1', 'weapon': 'Fallout4.esm|4822', 'scope': '', 'magazine': '', 'why': 'by hand'}], 'note': 'kept'}
SLOTS = {'made': '2026-11-29 14:30:00', 'guns': {'Fallout4.esm|004822': {'name': '10mm Pistol', 'slots': [
    {'slot': 'ap_gun_Muzzle', 'name': 'Muzzle', 'stock': 'fallout4.esm|0c0c0c',
     'mods': [{'key': 'fallout4.esm|0c0c0c', 'name': 'No Muzzle', 'edid': ''}, {'key': 'Fallout4.esm|47A8D', 'name': 'Suppressor', 'edid': 's'}]},
    {'slot': 'ap_gun_Barrel', 'name': 'Barrel', 'stock': '',
     'mods': [{'key': 'fallout4.esm|0d0d0d', 'name': 'Long Barrel', 'edid': ''}]}]}}}


def fake_dll(path, features):
    with open(path, 'wb') as f:
        f.write(b'MZ\0\0' + b'x' * 100 + json.dumps(features).encode() + b'\0' + b'y' * 50)


def main():
    # ---- The files both sides read -----------------------------------------------------------------------------------------------
    golden = data('wtdesk-command.json')
    c = json.loads(golden)
    check(server.command_text(c) == golden, 'the command file as the game reads it: %r' % server.command_text(c))
    s = server.read_status(data('wtdesk-status.json'))
    check(s is not None, 'the status file read')
    check(s['hand']['queue'] == 'desk-1129-140501' and s['hand']['capacity'] == 24 and not s['hand']['matched'], 'the status file\'s hand')
    check(s['hand']['differs'] == 'BUILD DIFFERS: no Reflex "Sight" on it', 'the status file\'s differs')
    check(s['answered'] == s['done'] == 1795920000123 and s['answer'].startswith('NOK recorded'), 'the status file\'s answer')
    check(s['hand']['asked'] == ['fallout4.esm|047a8d'] and 'mods' in s['features'], 'the status file\'s mods asked')
    check('verdict' in s['features'] and s['ammo']['carried'] == 124 and len(s['panel']) == 2, 'the status file\'s features, ammo, panel')
    kinds = s['ammo']['kinds']
    check('ammoKinds' in s['features'] and len(kinds) == 2 and kinds[0]['current'] and kinds[1]['name'] == '10mm "Hollow Point"'
          and kinds[1]['form'] == 'loadsofammo.esm|000b61' and kinds[1]['carried'] == 0, 'the status file\'s ammo kinds')
    check(server.read_status('{"version": 2}') is None and server.read_status('nope') is None, 'other status files refused')
    check(server.normal_key('Fallout4.esm|4822') == 'fallout4.esm|004822' and server.normal_key('x.esp|0x1F') == 'x.esp|00001f', 'keys')
    opts = CATALOG['weapons'][1]['scopes']
    check(server.label(opts[0], opts) == 'Sights (a)' and server.label({'key': ''}, opts) == 'none', 'labels as the panel')

    folder = tempfile.mkdtemp(prefix='wtdesk-test-')
    try:
        with open(os.path.join(folder, 'catalog.json'), 'w') as f:
            json.dump(CATALOG, f)
        with open(os.path.join(folder, 'queue.json'), 'w') as f:
            json.dump(QUEUE, f)
        running = {'yes': False}
        dll = os.path.join(folder, 'NGVR.dll')
        fake_dll(dll, ['build', 'next', 'verdict', 'ammo', 'again', 'close'])
        desk = server.Desk(folder, running=lambda: running['yes'], dll=dll)

        # ---- The queue -------------------------------------------------------------------------------------------------------------
        ident = desk.add_config('fallout4.esm|004822', '', 'Fallout4.esm|18E5A8', 'large magazine')
        q = json.load(open(os.path.join(folder, 'queue.json')))
        check(q['note'] == 'kept' and q['configs'][0]['id'] == 'q1' and len(q['configs']) == 2, 'the queue kept as it was')
        check(q['configs'][1] == {'id': ident, 'weapon': 'fallout4.esm|004822', 'scope': '', 'magazine': 'fallout4.esm|18e5a8',
                                  'why': 'large magazine'}, 'the config added: %r' % q['configs'][1])
        check(os.path.exists(os.path.join(folder, 'queue.json.before-wtdesk')), 'the queue kept aside first')
        try:
            desk.add_config('fallout4.esm|004822', 'fallout4.esm|999999', '', '')
            check(False, 'a part the gun has no refused')
        except ValueError:
            pass
        view = {r['id']: r for r in desk.queue_view()}
        check(view[ident]['magazineLabel'] == 'Large Magazine' and view[ident]['scopeLabel'] == 'none (stock)', 'the labels: %r' % view[ident])
        check(view['q1']['weapon'] == 'fallout4.esm|004822' and not view['q1']['madeHere'], 'a hand-written config')

        # ---- Other mods: offered from slots.json, queued only when the game's NGVR.dll builds them ------------------------------------
        check(desk.catalog()['guns'][0]['slots'] == [] and not desk.catalog()['haveSlots'], 'no slots without slots.json')
        with open(os.path.join(folder, 'slots.json'), 'w') as f:
            json.dump(SLOTS, f)
        g = desk.gun('fallout4.esm|004822')
        check(desk.catalog()['haveSlots'] and [s['name'] for s in g['slots']] == ['Muzzle', 'Barrel'], 'the slots read: %r' % g['slots'])
        check(g['slots'][0]['mods'][1]['key'] == 'fallout4.esm|047a8d' and g['slots'][0]['mods'][1]['label'] == 'Suppressor', 'a slot\'s mod')
        try:
            desk.add_config('fallout4.esm|004822', '', '', '', ['fallout4.esm|047a8d'])
            check(False, 'other mods refused while the plugin doesn\'t build them')
        except ValueError as e:
            check('doesn\'t build other mods' in str(e), 'why: %s' % e)
        fake_dll(dll, ['build', 'next', 'verdict', 'ammo', 'again', 'close', 'mods'])
        os.utime(dll, ns=(time.time_ns() + 10 ** 9, time.time_ns() + 10 ** 9))
        check('mods' in desk.state()['features'], 'the installed plugin\'s features read again as it changes')
        with_mods = desk.add_config('fallout4.esm|004822', '', '', 'quiet', ['fallout4.esm|0d0d0d', 'fallout4.esm|047A8D'])
        q = json.load(open(os.path.join(folder, 'queue.json')))
        check(q['configs'][-1] == {'id': with_mods, 'weapon': 'fallout4.esm|004822', 'scope': '', 'magazine': '',
                                   'mods': ['fallout4.esm|0d0d0d', 'fallout4.esm|047a8d'], 'why': 'quiet'}, 'a config with mods: %r' % q['configs'][-1])
        stock_only = desk.add_config('fallout4.esm|004822', '', '', '', ['fallout4.esm|0c0c0c'])
        check('mods' not in json.load(open(os.path.join(folder, 'queue.json')))['configs'][-1], 'the stock part asked for: no mods')
        for bad in (['fallout4.esm|0c0c0c', 'fallout4.esm|047a8d'], ['fallout4.esm|999999']):
            try:
                desk.add_config('fallout4.esm|004822', '', '', '', bad)
                check(False, 'refused: %r' % bad)
            except ValueError:
                pass
        row = next(r for r in desk.queue_view() if r['id'] == with_mods)
        check(row['modLabels'] == ['Barrel: Long Barrel', 'Muzzle: Suppressor'], 'the mods\' labels: %r' % row['modLabels'])
        desk.remove_config(with_mods)
        desk.remove_config(stock_only)
        with_mods = desk.add_config('fallout4.esm|004822', '', '', '', ['fallout4.esm|047a8d'])

        # ---- Commands --------------------------------------------------------------------------------------------------------------
        serial = desk.send(**{'do': 'build', 'id': ident, 'ammo': 50})
        cmd = json.load(open(os.path.join(folder, 'command.json')))
        check(cmd['do'] == 'build' and cmd['id'] == ident and cmd['ammo'] == 50 and cmd['serial'] == serial, 'the build command')
        check(desk.send(**{'do': 'close'}) > serial, 'serials go up')
        desk.page_seen = time.time()
        desk.ping()
        again = json.load(open(os.path.join(folder, 'command.json')))
        check(again['do'] == 'close' and again['serial'] == desk.command['serial'] and again['ping'] >= cmd['ping'], 'a ping keeps the command')

        # ---- Verdicts --------------------------------------------------------------------------------------------------------------
        # A results.json that's there but can't be read is never written over.
        rpath = os.path.join(folder, 'results.json')
        for bad in ('[{"id": "r1", "note": "cut off', b'\xff\xfe not text', '{"id": "r1"}'):
            with open(rpath, 'wb') as f:
                f.write(bad if isinstance(bad, bytes) else bad.encode())
            try:
                desk.verdict(with_mods, '', 'OK', '')
                check(False, 'a verdict refused over an unreadable results.json: %r' % bad)
            except ValueError as e:
                check('nothing written' in str(e), 'why: %s' % e)
            check(open(rpath, 'rb').read() == (bad if isinstance(bad, bytes) else bad.encode()), 'the unreadable file left as it was')
            if bad != '{"id": "r1"}':
                check('results.json can\'t be read' in desk.state()['queueProblem'], 'the page told: %r' % desk.state()['queueProblem'])
        os.remove(rpath)
        out = desk.verdict(with_mods, '', 'OK', '')   # the game shut: into results.json here, with the mods asked for
        text = open(rpath, encoding='utf-8').read()
        res = json.loads(text)
        check(out['via'] == 'file' and len(res) == 1 and res[0]['asked'] == ['fallout4.esm|047a8d'], 'a verdict on mods with the game shut')
        # As tests/data/wtdesk-results.json, which the game's WeaponTestTests reads: the same text but for the id, time and queue.
        golden = json.loads(data('wtdesk-results.json'))
        for k in ('id', 'time', 'queue'):
            res[0][k] = golden[0][k]
        check(json.dumps(res, indent=1, ensure_ascii=False) + '\n' == data('wtdesk-results.json'), 'the results file as the game reads it')
        out = desk.verdict(with_mods, '', 'NOK', 'second')
        check(len(json.load(open(rpath))) == 2, 'a second verdict added to the first')
        check(len(json.load(open(rpath + '.before-wtdesk'))) == 1, 'the file kept aside once a run, before the first change')
        desk.remove_config(with_mods)
        os.remove(rpath)
        os.remove(rpath + '.before-wtdesk')
        desk.results_backed_up = False
        desk.files['results'].stamp = None
        out = desk.verdict(ident, '', 'NOK', 'sits low')
        res = json.load(open(os.path.join(folder, 'results.json')))
        check(out['via'] == 'file' and len(res) == 1, 'a verdict with the game shut')
        r = res[0]
        check(r['queue'] == ident and r['verdict'] == 'NOK' and r['note'] == 'sits low' and r['magazineName'] == 'Large Magazine'
              and r['capacity'] == -1 and r['mods'] == [], 'its entry: %r' % r)
        check(set(r) == {'id', 'time', 'build', 'queue', 'weapon', 'weaponName', 'scope', 'scopeName', 'magazine', 'magazineName',
                         'verdict', 'note', 'capacity', 'matched', 'mods'}, 'the fields the game writes')
        check(desk.queue_view()[1]['verdicts'][-1]['verdict'] == 'NOK', 'the verdict shown on its config')
        running['yes'] = True
        desk.running_at = (0.0, False)
        try:
            desk.verdict(ident, '', 'OK', '')
            check(False, 'a verdict while the game runs and doesn\'t answer refused')
        except ValueError:
            pass
        # The game answering: with the config in hand the verdict goes to it, without it it's refused.
        status = json.loads(data('wtdesk-status.json'))
        status['time'] = server.now_ms()
        status['hand']['queue'] = ident
        with open(os.path.join(folder, 'status.json'), 'w') as f:
            json.dump(status, f)
        out = desk.verdict(ident, '', 'OK', 'fine')
        cmd = json.load(open(os.path.join(folder, 'command.json')))
        check(out['via'] == 'game' and cmd['do'] == 'verdict' and cmd['id'] == ident and cmd['weapon'] == 'fallout4.esm|004822'
              and cmd['verdict'] == 'OK' and cmd['note'] == 'fine', 'a verdict sent to the game: %r' % cmd)
        try:
            desk.verdict('q1', '', 'OK', '')
            check(False, 'a verdict on a config not in hand refused')
        except ValueError:
            pass
        st = desk.state()
        check(st['answering'] and st['status']['hand']['queue'] == ident and st['answer'] is None, 'the state with the game answering')
        status['answered'] = desk.command['serial']
        status['answer'] = 'OK recorded as r1'
        with open(os.path.join(folder, 'status.json'), 'w') as f:
            json.dump(status, f)
        check(desk.state()['answer'] == 'OK recorded as r1', 'the answer to the last command shown')
        status['time'] = server.now_ms() - 10000
        with open(os.path.join(folder, 'status.json'), 'w') as f:
            json.dump(status, f)
        check(not desk.state()['answering'], 'an old status isn\'t the game answering')
        desk.remove_config(ident)
        check([c['id'] for c in json.load(open(os.path.join(folder, 'queue.json')))['configs']] == ['q1'], 'a config taken out')

        # ---- The HTTP API ----------------------------------------------------------------------------------------------------------
        server.Handler.desk = desk
        httpd = server.ThreadingHTTPServer(('127.0.0.1', 0), server.Handler)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        base = 'http://127.0.0.1:%d' % httpd.server_address[1]

        def call(path, body=None):
            req = urllib.request.Request(base + path, data=None if body is None else json.dumps(body).encode(),
                                         headers={'Content-Type': 'application/json'})
            try:
                with urllib.request.urlopen(req, timeout=5) as resp:
                    return resp.status, json.loads(resp.read())
            except urllib.error.HTTPError as e:
                return e.code, json.loads(e.read())

        code, cat = call('/api/catalog')
        check(code == 200 and len(cat['guns']) == 2 and cat['guns'][0]['name'] == '10mm Pistol', 'the catalog over HTTP')
        code, out = call('/api/queue', {'weapon': 'fallout4.esm|0df42e', 'scope': 'fallout4.esm|0b0b0b', 'build': True, 'ammo': 30})
        check(code == 200 and out['id'].startswith('desk-') and out['serial'] > 0, 'added and sent over HTTP: %r' % out)
        check(json.load(open(os.path.join(folder, 'command.json')))['id'] == out['id'], 'its build command')
        code, out = call('/api/command', {'do': 'next', 'ammo': 100, 'count': 10})
        cmd = json.load(open(os.path.join(folder, 'command.json')))
        check(code == 200 and cmd['ammo'] == 100 and cmd['count'] == 10, 'rounds and an explosive count apart: %r' % cmd)
        code, out = call('/api/command', {'do': 'next', 'count': 0})
        check(code == 400, 'a count of 0 refused')
        code, out = call('/api/command', {'do': 'ammo', 'ammo': 20, 'ammoForm': 'LoadsOfAmmo.esm|B61'})
        cmd = json.load(open(os.path.join(folder, 'command.json')))
        check(code == 200 and cmd['ammo'] == 20 and cmd['ammoForm'] == 'loadsofammo.esm|000b61', 'another kind of ammo asked: %r' % cmd)
        code, out = call('/api/command', {'do': 'ammo', 'ammoForm': 'no plugin'})
        check(code == 400, 'an ammo kind that isn\'t plugin|id refused')
        code, out = call('/api/command', {'do': 'ammo', 'ammo': 20})
        check(code == 200 and 'ammoForm' not in json.load(open(os.path.join(folder, 'command.json'))), 'the gun\'s own ammo with no kind')
        code, out = call('/api/command', {'do': 'explode'})
        check(code == 400, 'an unknown command refused')
        code, st = call('/api/state')
        check(code == 200 and len(st['queue']) == 2, 'the state over HTTP')
        with urllib.request.urlopen(base + '/', timeout=5) as resp:
            check(b'Weapon test desk' in resp.read(), 'the page served')
        code, _ = call('/../server.py')
        check(code == 404, 'nothing outside web/ served')
        httpd.shutdown()
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    print('test_wtdesk: %s' % ('passed' if not failed else '%d failed' % failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
