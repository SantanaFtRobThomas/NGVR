// wtdesk's page: guns from /api/catalog, the queue and the game's status from /api/state once a second, commands by POST.
'use strict';
const $ = (id) => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };

let catalog = { guns: [], stamp: '' };
let state = null;
let selected = null;         // the gun picked on the left
let filter = 'open';
const rows = new Map();      // queue id -> its row's elements, kept so a note being typed isn't lost

async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} : { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  const j = await r.json();
  if (!r.ok) throw new Error(j.error || r.statusText);
  return j;
}

let badUntil = 0;            // an error stays up this long before the game's answers show again
function say(text, bad, quiet) {
  if (quiet && Date.now() < badUntil) return;
  const a = $('answer');
  a.textContent = text;
  a.classList.toggle('bad', !!bad);
  if (bad) badUntil = Date.now() + 8000;
}

async function run(what, fn) {
  try { return await fn(); } catch (e) { say(what + ': ' + e.message, true); return null; }
}

// ---- Guns --------------------------------------------------------------------------------------------------------------------

async function loadCatalog() {
  catalog = await api('/api/catalog');
  const plugins = [...new Set(catalog.guns.map((g) => g.plugin))].sort();
  const sel = $('plugin'), was = sel.value;
  sel.replaceChildren(el('option', '', 'every plugin'));
  sel.firstChild.value = '';
  for (const p of plugins) { const o = el('option', '', p); o.value = p; sel.append(o); }
  sel.value = plugins.includes(was) ? was : '';
  $('source').textContent = catalog.guns.length ? 'From ' + catalog.source : 'No catalog.json or parts.json in the folder yet.';
  const asked = new URLSearchParams(location.search).get('gun');   // ?gun=plugin|id picks it, for a bookmark
  const key = selected ? selected.key : asked ? asked.toLowerCase() : null;
  selected = key ? catalog.guns.find((g) => g.key === key) || null : null;
  drawGuns();
  drawConfig();
}

function drawGuns() {
  const q = $('search').value.trim().toLowerCase(), plugin = $('plugin').value;
  const list = $('gunList');
  list.replaceChildren();
  let n = 0;
  for (const g of catalog.guns) {
    if (plugin && g.plugin !== plugin) continue;
    if (q && !(g.name.toLowerCase().includes(q) || g.edid.toLowerCase().includes(q) || g.key.includes(q))) continue;
    const li = el('li', selected && selected.key === g.key ? 'sel' : '');
    li.append(el('span', '', g.name), el('span', 'plugin', g.plugin));
    li.title = g.key + (g.edid ? '  ' + g.edid : '');
    li.onclick = () => { selected = g; drawGuns(); drawConfig(); };
    list.append(li);
    if (++n >= 400) { list.append(el('li', 'dim', 'More: narrow the search.')); break; }
  }
  $('gunCount').textContent = catalog.guns.length ? `(${catalog.guns.length})` : '';
}

function fillParts(sel, options, slot) {
  sel.replaceChildren();
  options.forEach((o, i) => {
    const opt = el('option', '', o.label + (i === 0 ? ' (stock)' : ''));
    opt.value = i === 0 ? '' : o.key;   // the stock part is left out of the config, as the queue's own entries do
    opt.title = o.key || 'none';
    sel.append(opt);
  });
  sel.disabled = options.length < 2;
  sel.title = options.length < 2 ? `This gun has one ${slot} choice` : '';
}

function drawConfig() {
  const g = selected;
  $('cfgName').textContent = g ? g.name : 'Pick a gun';
  $('cfgKey').textContent = g ? g.key + (g.edid ? '  ·  ' + g.edid : '') : '';
  if (g) { fillParts($('scope'), g.scopes, 'scope'); fillParts($('magazine'), g.magazines, 'magazine'); }
  else { $('scope').replaceChildren(); $('magazine').replaceChildren(); $('scope').disabled = $('magazine').disabled = true; }
  drawButtons();
}

// ---- The game ----------------------------------------------------------------------------------------------------------------

function features() { return state && state.status ? state.status.features : []; }
function can(what) { return state && state.answering && features().includes(what); }

function drawGame() {
  const p = $('game');
  if (!state) { p.textContent = '…'; p.className = 'pill'; return; }
  if (state.answering) { p.textContent = 'Game answering'; p.className = 'pill on'; }
  else if (state.gameRunning) { p.textContent = 'Game running, not answering'; p.className = 'pill warn'; p.title = 'An NGVR.dll without the desktop link, [WeaponTest] bEnabled or bDesktop 0, or the game still loading'; }
  else { p.textContent = 'Game not running'; p.className = 'pill'; p.title = 'Verdicts go straight into results.json'; }
  $('folder').textContent = state.folder;
  const s = state.status, h = s ? s.hand : null, t = $('handText');
  t.replaceChildren();
  if (h && h.weapon) {
    t.append(el('b', '', h.name), ` · ${h.scopeName} · ${h.magazineName}`);
    t.append(el('span', 'dim', h.queue ? `  ·  ${h.queue}` : '  ·  put in hand by the keys'));
    const read = h.readDone ? `magazine holds ${h.capacity}` : 'not read back yet';
    const ammo = s.ammo && s.ammo.carried >= 0 ? `${s.ammo.carried} ${s.ammo.name} carried` : '';
    t.append(el('div', 'dim small', [read, ammo, s.engaged ? 'panel up' : 'panel away'].filter(Boolean).join('  ·  ')));
    if (h.differs) t.append(el('div', 'differs', h.differs));
  } else if (s) {
    t.textContent = 'Nothing in hand from the test yet.';
  } else {
    t.textContent = state.gameRunning ? 'The game isn\'t answering, so what\'s in hand isn\'t known.' : 'The game isn\'t running.';
  }
  for (const [id, verb] of [['ammoBtn', 'ammo'], ['nextBtn', 'next'], ['againBtn', 'again'], ['closeBtn', 'close']]) $(id).disabled = !can(verb);
  // A gun the keys put in hand: judged here by its gun, with no queue id.
  const byKeys = s && h && h.weapon && !h.queue && h.readDone;
  $('keysVerdict').hidden = !byKeys;
  if (byKeys) $('keysText').textContent = `In hand by the keys: ${h.name} · ${h.scopeName} · ${h.magazineName}`;
  $('keysOk').disabled = $('keysNok').disabled = !can('verdict');
  if (state.last) {
    if (state.answer !== null && state.answer !== undefined) say(`${state.last.do}${state.last.id ? ' ' + state.last.id : ''}: ${state.answer}`, false, true);
    else if (state.answering) say(`${state.last.do}${state.last.id ? ' ' + state.last.id : ''}: sent, waiting for the game…`, false, true);
  }
}

function drawButtons() {
  const g = selected;
  $('addBtn').disabled = !g;
  $('addHandBtn').disabled = !g || !can('build');
  $('addHandBtn').title = can('build') ? '' : 'The game isn\'t answering';
}

// ---- The queue ---------------------------------------------------------------------------------------------------------------

function lastVerdict(c) { return c.verdicts.length ? c.verdicts[c.verdicts.length - 1] : null; }

function shown(c) {
  const v = lastVerdict(c);
  if (filter === 'open') return !v;
  if (filter === 'nok') return v && v.verdict === 'NOK';
  if (filter === 'here') return c.madeHere;
  return true;
}

function makeRow(c) {
  const tr = el('tr');
  const r = { tr, id: el('div', 'id'), name: el('div'), parts: el('div', 'parts'), why: el('div', 'why'), verdict: el('td'), note: el('input', 'note'),
    hand: el('button', '', 'Put in hand'), ok: el('button', 'ok', 'OK'), nok: el('button', 'nok', 'NOK'), remove: el('button', '', '×') };
  r.note.placeholder = 'Note';
  r.note.title = 'What\'s wrong, for a NOK; saved with the verdict';
  r.remove.title = 'Take it out of the queue';
  const first = el('td'); first.append(r.id);
  const second = el('td'); second.append(r.name, r.parts, r.why);
  const noteCell = el('td', 'notecell'); noteCell.append(r.note);
  const acts = el('td', 'acts'); acts.append(r.hand, r.ok, r.nok, r.remove);
  tr.append(first, second, r.verdict, noteCell, acts);
  r.hand.onclick = () => run('Put in hand', async () => { await api('/api/command', { do: 'build', id: c.id, ammo: +$('cfgAmmo').value }); say(`build ${c.id}: sent`); });
  const judge = (v) => run(v, async () => {
    const out = await api('/api/verdict', { id: r.cfg.id, weapon: r.cfg.weapon, verdict: v, note: r.note.value.trim() });
    say(out.via === 'file' ? `${v} written for ${r.cfg.id} (${out.result}); the game is shut` : `${v} ${r.cfg.id}: sent`);
    r.note.value = '';
    poll();
  });
  r.ok.onclick = () => judge('OK');
  r.nok.onclick = () => judge('NOK');
  r.remove.onclick = () => run('Take out', async () => {
    if (!confirm(`Take ${r.cfg.id} out of the queue? Its verdicts stay in results.json.`)) return;
    await api('/api/queue/remove', { id: r.cfg.id });
    poll();
  });
  return r;
}

function updateRow(r, c) {
  r.cfg = c;
  const inHand = !!(state && state.status && state.status.hand.queue === c.id);
  r.tr.classList.toggle('inhand', inHand);
  r.id.textContent = c.id;
  r.name.textContent = c.name;
  r.parts.textContent = `${c.scopeLabel} · ${c.magazineLabel}`;
  r.why.textContent = c.problem ? 'Can\'t be built: ' + c.problem : c.why;
  r.why.classList.toggle('bad', !!c.problem);
  const v = lastVerdict(c);
  r.verdict.replaceChildren();
  if (v) {
    r.verdict.append(el('span', 'verdict ' + v.verdict, v.verdict));
    if (c.verdicts.length > 1) r.verdict.append(el('span', 'dim small', ` ×${c.verdicts.length}`));
    if (v.note) r.verdict.append(el('div', 'vnote', v.note));
    r.verdict.title = v.time + (v.build ? '  ·  ' + v.build : '');
  } else {
    r.verdict.append(el('span', 'dim', 'none yet'));
  }
  const answering = state && state.answering, shut = state && !state.answering && !state.gameRunning;
  r.hand.disabled = !can('build') || !!c.problem;
  r.hand.title = can('build') ? '' : 'The game isn\'t answering';
  const judgeable = (answering && can('verdict') && inHand) || shut;
  r.ok.disabled = r.nok.disabled = !judgeable;
  r.ok.title = r.nok.title = judgeable ? (shut ? 'Written into results.json now: the game is shut' : '') : answering ? 'Put it in hand first' : 'The game is running but not answering: judge it in game';
  r.remove.hidden = !c.madeHere;
}

function drawQueue() {
  const body = $('rows');
  const list = state ? state.queue.filter(shown) : [];
  const want = new Set(list.map((c) => c.id));
  for (const [id, r] of rows) if (!want.has(id)) { r.tr.remove(); rows.delete(id); }
  let before = null;
  for (let i = list.length - 1; i >= 0; i--) {   // placed from the end, each before the one after it: rows already in place aren't moved
    const c = list[i];
    let r = rows.get(c.id);
    if (!r) { r = makeRow(c); rows.set(c.id, r); }
    updateRow(r, c);
    if (r.tr.nextSibling !== before || r.tr.parentNode !== body) body.insertBefore(r.tr, before);
    before = r.tr;
  }
  const all = state ? state.queue.length : 0, open = state ? state.queue.filter((c) => !c.verdicts.length).length : 0;
  $('queueCount').textContent = `(${list.length} shown, ${open} of ${all} not judged)`;
  $('queueProblem').textContent = state && state.queueProblem ? state.queueProblem : '';
}

// ---- Polling and the buttons -------------------------------------------------------------------------------------------------

async function poll() {
  try {
    state = await api('/api/state');
    if (state.catalog !== catalog.stamp) await loadCatalog();
    drawGame();
    drawButtons();
    drawQueue();
  } catch (e) {
    say('The tool\'s server isn\'t answering: ' + e.message, true);
  }
}

function addConfig(build) {
  if (!selected) return;
  run('Add', async () => {
    const out = await api('/api/queue', { weapon: selected.key, scope: $('scope').value, magazine: $('magazine').value, why: $('why').value.trim(), build, ammo: +$('cfgAmmo').value });
    say(`${out.id} added to the queue${build ? ' and sent to the game to put in hand' : ''}`);
    if (filter !== 'all' && filter !== 'here' && filter !== 'open') setFilter('open');
    poll();
  });
}

function setFilter(f) {
  filter = f;
  for (const b of $('filters').children) b.classList.toggle('on', b.dataset.f === f);
  drawQueue();
}

function keysVerdict(v) {
  const h = state && state.status ? state.status.hand : null;
  if (!h) return;
  run(v, async () => { await api('/api/verdict', { id: '', weapon: h.weapon, verdict: v, note: $('keysNote').value.trim() }); $('keysNote').value = ''; say(`${v} ${h.name}: sent`); poll(); });
}

$('search').oninput = drawGuns;
$('plugin').onchange = drawGuns;
$('addBtn').onclick = () => addConfig(false);
$('addHandBtn').onclick = () => addConfig(true);
$('ammoBtn').onclick = () => run('Ammo', () => api('/api/command', { do: 'ammo', ammo: +$('ammoN').value }));
$('nextBtn').onclick = () => run('Next', () => api('/api/command', { do: 'next', ammo: +$('cfgAmmo').value }));
$('againBtn').onclick = () => run('Again', () => api('/api/command', { do: 'again', ammo: +$('cfgAmmo').value }));
$('closeBtn').onclick = () => run('Put away', () => api('/api/command', { do: 'close' }));
$('keysOk').onclick = () => keysVerdict('OK');
$('keysNok').onclick = () => keysVerdict('NOK');
for (const b of $('filters').children) b.onclick = () => setFilter(b.dataset.f);

poll();
setInterval(poll, 1000);
