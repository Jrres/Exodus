// EXODUS — authoritative multiplayer server.
// Serves the web client over HTTP and runs the shared simulation at 30 Hz,
// streaming per-player snapshots over WebSockets at 15 Hz.
'use strict';
const http = require('http');
const fs = require('fs');
const path = require('path');
const { WebSocketServer } = require('ws');
const Sim = require('../shared/sim');

const PORT = +process.env.PORT || 8080;
const ROOT = path.join(__dirname, '..');
const SAVE_FILE = process.env.SAVE_FILE || path.join(ROOT, 'data', 'save.json');
const TICK = 1 / 30;

// ------------------------------------------------------------------ save data
let save = { seed: (Math.random() * 1e9) | 0, players: {}, discoveries: {} };
try { save = Object.assign(save, JSON.parse(fs.readFileSync(SAVE_FILE, 'utf8'))); } catch (e) { /* fresh universe */ }
function writeSave() {
  for (const c of clients.values()) save.players[c.token] = sim.profileOf(sim.players.get(c.id));
  save.discoveries = sim.discoveries;
  fs.mkdirSync(path.dirname(SAVE_FILE), { recursive: true });
  fs.writeFileSync(SAVE_FILE + '.tmp', JSON.stringify(save));
  fs.renameSync(SAVE_FILE + '.tmp', SAVE_FILE);
}

const sim = new Sim({ seed: save.seed, discoveries: save.discoveries });
console.log('[exodus] universe seed', save.seed);

// ---------------------------------------------------------------- HTTP static
const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css', '.json': 'application/json', '.png': 'image/png', '.svg': 'image/svg+xml' };
const server = http.createServer((req, res) => {
  const url = decodeURIComponent((req.url || '/').split('?')[0]);
  if (url === '/api/ping') { res.writeHead(200, { 'content-type': 'application/json' }); res.end(JSON.stringify({ ok: true, players: sim.players.size })); return; }
  let rel = url === '/' ? '/client/index.html' : url;
  if (!rel.startsWith('/client/') && !rel.startsWith('/shared/')) rel = '/client' + rel;
  const file = path.normalize(path.join(ROOT, rel));
  if (!file.startsWith(ROOT + path.sep)) { res.writeHead(403); res.end(); return; }
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); res.end('not found'); return; }
    res.writeHead(200, { 'content-type': MIME[path.extname(file)] || 'application/octet-stream', 'cache-control': 'no-cache' });
    res.end(data);
  });
});

// ----------------------------------------------------------------- WebSockets
const wss = new WebSocketServer({ server, maxPayload: 16 * 1024 });
const clients = new Map(); // ws -> { id, token, pending: [] }
let nextId = 1;

function send(ws, obj) { if (ws.readyState === 1) ws.send(JSON.stringify(obj)); }

wss.on('connection', (ws) => {
  let rate = 0;
  ws.on('message', (raw) => {
    if (++rate > 200) return; // crude flood guard, reset every second
    let m;
    try { m = JSON.parse(raw); } catch (e) { return; }
    const c = clients.get(ws);
    if (m.t === 'join' && !c) {
      const token = String(m.token || '').replace(/[^a-zA-Z0-9]/g, '').slice(0, 40);
      const name = String(m.name || 'Pilot').replace(/[^\w \-.]/g, '').trim().slice(0, 16) || 'Pilot';
      if (token.length < 8) return ws.close();
      for (const [ows, oc] of clients) if (oc.token === token) { send(ows, { t: 'kicked', reason: 'Logged in elsewhere' }); ows.close(); }
      const id = 'p' + nextId++;
      const profile = Object.assign({}, save.players[token], { name });
      sim.addPlayer(id, profile);
      clients.set(ws, { id, token, pending: [] });
      send(ws, { t: 'welcome', id, seed: sim.seed });
      console.log('[exodus] join', name, id);
    } else if (c && m.t === 'in') sim.setInput(c.id, m.i);
    else if (c && m.t === 'craft') sim.craft(c.id, String(m.slot));
    else if (c && m.t === 'jettison') sim.jettison(c.id, String(m.res), +m.n || 0);
    else if (c && m.t === 'ignore') sim.setIgnore(c.id, String(m.res), !!m.on);
    else if (c && m.t === 'exchange') sim.exchange(c.id, String(m.from), String(m.to), +m.lots || 1);
    else if (c && m.t === 'scrap') sim.scrap(c.id, String(m.res), +m.n || 0);
    else if (c && m.t === 'chat') {
      const text = String(m.text || '').slice(0, 140).trim();
      const p = sim.players.get(c.id);
      if (text && p) sim.msg(p.name + ': ' + text, '#ffffff');
    }
  });
  const rl = setInterval(() => { rate = 0; }, 1000);
  ws.on('close', () => {
    clearInterval(rl);
    const c = clients.get(ws);
    if (!c) return;
    clients.delete(ws);
    const prof = sim.removePlayer(c.id);
    if (prof) save.players[c.token] = prof;
  });
});

// ----------------------------------------------------------------- game loop
let tickNo = 0;
let last = process.hrtime.bigint();
setInterval(() => {
  const now = process.hrtime.bigint();
  let dt = Number(now - last) / 1e9;
  last = now;
  dt = Math.min(dt, 0.1);
  sim.update(dt);
  const evs = sim.drainEvents();
  for (const c of clients.values()) {
    const p = sim.players.get(c.id);
    if (!p) continue;
    for (const e of evs) if (sim.relevant(e, p)) c.pending.push(e);
  }
  if (++tickNo % 2 === 0) {
    for (const [ws, c] of clients) {
      const snap = sim.snapshotFor(c.id);
      if (!snap) continue;
      snap.t = 'snap';
      snap.ev = c.pending;
      c.pending = [];
      send(ws, snap);
    }
  }
}, TICK * 1000);

setInterval(() => { try { writeSave(); } catch (e) { console.error('save failed', e); } }, 30000);
function shutdown() { try { writeSave(); } catch (e) { /* ignore */ } process.exit(0); }
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);

server.listen(PORT, () => console.log('[exodus] server on http://localhost:' + PORT));
