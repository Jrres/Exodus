// EXODUS — client: input, networking (online) or local simulation (solo), HUD and hangar.
(function () {
  'use strict';
  const C = window.ExoConfig, W = window.ExoWorld, R = window.ExoRender, Sim = window.ExoSim;
  const $ = (id) => document.getElementById(id);
  const canvas = $('game'), ctx = canvas.getContext('2d');
  const mapc = $('mapc'), mctx = mapc.getContext('2d');
  const radar = $('radar'), rctx = radar.getContext('2d');
  const prev = $('shipPreview'), pctx = prev.getContext('2d');
  const SOLO_KEY = 'exodus_solo_v1';
  // Storage can be unavailable (sandboxed frames, private mode): never let it break the game.
  const store = {
    get(k) { try { return window.localStorage.getItem(k); } catch (e) { return null; } },
    set(k, v) { try { window.localStorage.setItem(k, v); } catch (e) { /* not persisted */ } },
  };

  const G = {
    mode: null, sim: null, ws: null, myId: null, view: null,
    keys: {}, mouse: { x: 0, y: 0, l: false, r: false },
    edges: { dash: 0, recall: 0, jump: 0 },
    hangar: false, map: false, chat: false, help: true, inv: false, invKey: '',
    snaps: [], pred: null, lastSend: 0, genesis: null, genesisAt: -99, hudAt: 0, hangarKey: '', startedAt: 0,
  };

  // ------------------------------------------------------------ canvas size
  let W_ = 0, H_ = 0, DPR = 1;
  function resize() {
    DPR = Math.min(2, window.devicePixelRatio || 1);
    W_ = window.innerWidth; H_ = window.innerHeight;
    for (const c of [canvas, mapc]) { c.width = W_ * DPR; c.height = H_ * DPR; }
    R.cam.zoom = Math.min(1.1, Math.max(0.6, W_ / 1700));
  }
  window.addEventListener('resize', resize);
  resize();

  // ------------------------------------------------------------ start screen
  let token = store.get('exodus_token');
  if (!token) { token = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, '0')).join(''); store.set('exodus_token', token); }
  $('nameIn').value = store.get('exodus_name') || '';
  const callsign = () => {
    const n = ($('nameIn').value || '').replace(/[^\w \-.]/g, '').trim().slice(0, 16) || 'Pilot' + ((Math.random() * 900 + 100) | 0);
    store.set('exodus_name', n);
    return n;
  };
  if (/^https?:/.test(location.protocol)) {
    const ctl = new AbortController();
    setTimeout(() => ctl.abort(), 2000);
    fetch('/api/ping', { signal: ctl.signal }).then((r) => r.json()).then((j) => {
      $('btnOnline').disabled = false;
      $('netStatus').textContent = 'Server online — ' + j.players + ' pilot(s) in the sector.';
    }).catch(() => { $('netStatus').textContent = 'No multiplayer server found — solo mode only (run `npm start` to host).'; });
  } else $('netStatus').textContent = 'No multiplayer server found — solo mode only.';

  $('btnSolo').onclick = startSolo;
  $('btnOnline').onclick = startOnline;
  $('nameIn').addEventListener('keydown', (e) => { if (e.key === 'Enter') ($('btnOnline').disabled ? startSolo : startOnline)(); });

  function begin() {
    $('start').classList.add('hidden');
    $('hud').classList.remove('hidden');
    G.startedAt = performance.now();
    canvas.focus();
  }

  function startSolo() {
    let save = null;
    try { save = JSON.parse(store.get(SOLO_KEY)); } catch (e) { /* none */ }
    save = save || { seed: (Math.random() * 1e9) | 0, profile: {}, discoveries: {} };
    G.mode = 'solo';
    G.sim = new Sim({ seed: save.seed, discoveries: save.discoveries });
    G.sim.addPlayer('you', Object.assign({}, save.profile, { name: callsign() }));
    G.myId = 'you';
    R.seed = save.seed;
    const persist = () => {
      const p = G.sim.players.get('you');
      if (p) store.set(SOLO_KEY, JSON.stringify({ seed: G.sim.seed, profile: G.sim.profileOf(p), discoveries: G.sim.discoveries }));
    };
    setInterval(persist, 5000);
    window.addEventListener('beforeunload', persist);
    begin();
    feed('Solo mode — progress is saved in this browser.', '#8fe3ff');
  }

  function startOnline() {
    G.mode = 'online';
    const ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host);
    G.ws = ws;
    ws.onopen = () => ws.send(JSON.stringify({ t: 'join', name: callsign(), token }));
    ws.onmessage = (e) => {
      const m = JSON.parse(e.data);
      if (m.t === 'welcome') { G.myId = m.id; R.seed = m.seed; begin(); }
      else if (m.t === 'snap') onSnap(m);
      else if (m.t === 'kicked') { feed(m.reason, '#ff6b6b'); setTimeout(() => location.reload(), 2500); }
    };
    ws.onclose = () => { feed('Disconnected from server.', '#ff6b6b'); setTimeout(() => location.reload(), 2500); };
  }

  // ------------------------------------------------------------------ input
  const BLOCK = ['Tab', 'Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'];
  window.addEventListener('keydown', (e) => {
    if (G.chat) {
      if (e.key === 'Enter') { sendChat($('chat').value); closeChat(); }
      else if (e.key === 'Escape') closeChat();
      return;
    }
    if (!G.mode) return;
    // Typing in a hangar field (amounts, dropdowns) shouldn't fly the ship.
    const tag = e.target && e.target.tagName;
    if (tag === 'INPUT' || tag === 'SELECT') {
      if (e.key !== 'Escape' && e.key !== 'Tab') return;
      e.target.blur();
    }
    if (BLOCK.includes(e.code)) e.preventDefault();
    if (e.repeat) return;
    G.keys[e.code] = true;
    switch (e.code) {
      case 'Space': G.edges.dash++; break;
      case 'KeyR': G.edges.recall++; break;
      case 'KeyJ': G.edges.jump++; break;
      case 'Tab': toggleHangar(); break;
      case 'KeyI': toggleInv(); break;
      case 'KeyM': G.map = !G.map; mapc.classList.toggle('hidden', !G.map); break;
      case 'KeyH': G.help = !G.help; $('help').classList.toggle('hidden', !G.help || G.inv); break;
      case 'Escape': if (G.inv) toggleInv(); if (G.hangar) toggleHangar(); if (G.map) { G.map = false; mapc.classList.add('hidden'); } break;
      case 'Enter': openChat(); break;
    }
  });
  window.addEventListener('keyup', (e) => { G.keys[e.code] = false; });
  window.addEventListener('blur', () => { G.keys = {}; G.mouse.l = G.mouse.r = false; });
  canvas.addEventListener('mousemove', (e) => { G.mouse.x = e.clientX; G.mouse.y = e.clientY; });
  canvas.addEventListener('mousedown', (e) => { if (e.button === 0) G.mouse.l = true; if (e.button === 2) G.mouse.r = true; });
  window.addEventListener('mouseup', (e) => { if (e.button === 0) G.mouse.l = false; if (e.button === 2) G.mouse.r = false; });
  canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  canvas.addEventListener('wheel', (e) => { e.preventDefault(); R.cam.zoom = Math.min(1.4, Math.max(0.3, R.cam.zoom * (e.deltaY > 0 ? 0.9 : 1.1))); }, { passive: false });

  function openChat() { G.chat = true; G.keys = {}; const c = $('chat'); c.classList.remove('hidden'); c.value = ''; c.focus(); }
  function closeChat() { G.chat = false; const c = $('chat'); c.classList.add('hidden'); c.blur(); }
  function sendChat(text) {
    text = text.trim();
    if (!text) return;
    if (G.mode === 'online') G.ws.send(JSON.stringify({ t: 'chat', text }));
    else feed('(solo) ' + text, '#ffffff');
  }

  function buildInput() {
    const k = G.keys, ui = G.hangar || G.chat;
    const mx = ui ? 0 : ((k.KeyD || k.ArrowRight) ? 1 : 0) - ((k.KeyA || k.ArrowLeft) ? 1 : 0);
    const my = ui ? 0 : ((k.KeyS || k.ArrowDown) ? 1 : 0) - ((k.KeyW || k.ArrowUp) ? 1 : 0);
    const ax = R.cam.x + (G.mouse.x - W_ / 2) / R.cam.zoom;
    const ay = R.cam.y + (G.mouse.y - H_ / 2) / R.cam.zoom;
    return {
      mx, my, ax, ay,
      fire: !ui && !G.map && G.mouse.l, alt: !ui && !G.map && (G.mouse.r || !!k.KeyQ),
      boost: !ui && !!(k.ShiftLeft || k.ShiftRight), use: !ui && !!k.KeyE,
      dash: G.edges.dash, recall: G.edges.recall, jump: G.edges.jump,
    };
  }

  // ------------------------------------------------------------- networking
  function onSnap(m) {
    for (const ev of m.ev || []) handleEvent(ev);
    G.snaps.push({ recv: performance.now(), s: m });
    if (G.snaps.length > 12) G.snaps.shift();
  }
  function lerpAngle(a, b, t) { let d = b - a; while (d > Math.PI) d -= Math.PI * 2; while (d < -Math.PI) d += Math.PI * 2; return a + d * t; }

  function viewFromSnap(s, ships, bullets) {
    return {
      you: s.you, ships, bullets: bullets || s.bullets, loot: s.loot,
      astMap: new Map(s.ast.map((a) => [a[0], a])), siteSet: new Set(s.sites), disc: s.disc || {},
    };
  }

  function netView(now, dt, input) {
    if (!G.snaps.length) return null;
    const latest = G.snaps[G.snaps.length - 1];
    const rt = now - 110;
    let a = null, b = null;
    for (let i = G.snaps.length - 1; i > 0; i--) {
      if (G.snaps[i - 1].recv <= rt) { a = G.snaps[i - 1]; b = G.snaps[i]; break; }
    }
    let ships;
    if (a && b) {
      const t = Math.min(1, (rt - a.recv) / Math.max(1, b.recv - a.recv));
      const prevMap = new Map(a.s.ships.map((x) => [x.id, x]));
      ships = b.s.ships.map((sb) => {
        const sa = prevMap.get(sb.id);
        if (!sa || Math.hypot(sb.x - sa.x, sb.y - sa.y) > 600) return sb;
        return Object.assign({}, sb, { x: sa.x + (sb.x - sa.x) * t, y: sa.y + (sb.y - sa.y) * t, a: lerpAngle(sa.a, sb.a, t) });
      });
    } else ships = latest.s.ships.slice();

    // Client-side prediction for our own ship, softly corrected toward the server.
    const you = latest.s.you;
    const age = (now - latest.recv) / 1000;
    const tx = you.x + you.vx * age, ty = you.y + you.vy * age;
    if (!G.pred || you.dead || Math.hypot(tx - G.pred.x, ty - G.pred.y) > 350) G.pred = { x: tx, y: ty, vx: you.vx, vy: you.vy };
    const p = G.pred, st = you.stats;
    if (!you.dead) {
      let mx = input.mx, my = input.my;
      const ml = Math.hypot(mx, my); if (ml > 1) { mx /= ml; my /= ml; }
      let maxSp = st.maxSpeed, acc = st.accel;
      if (input.boost && ml > 0.1 && you.fuel > 0) { maxSp *= st.boostMult; acc *= 1.5; }
      if (you.chargeT > 0) maxSp *= 0.3;
      if (you.recallT > 0) maxSp *= 0.25;
      Sim.prototype.moveShip(p, mx, my, dt, maxSp, acc, st.handling);
      const k = Math.min(1, dt * 6);
      p.x += (tx - p.x) * k; p.y += (ty - p.y) * k;
      p.vx += (you.vx - p.vx) * k; p.vy += (you.vy - p.vy) * k;
    }
    const aim = Math.atan2(input.ay - p.y, input.ax - p.x);
    const me = Object.assign({}, you, { x: p.x, y: p.y, vx: p.vx, vy: p.vy, a: aim });
    ships = ships.map((s) => (s.id === you.id ? Object.assign({}, s, { x: p.x, y: p.y, vx: p.vx, vy: p.vy, a: aim }) : s));
    const bullets = latest.s.bullets.map((bb) => [bb[0] + bb[2] * age, bb[1] + bb[3] * age, bb[2], bb[3], bb[4], bb[5]]);
    const v = viewFromSnap(latest.s, ships, bullets);
    v.you = me;
    return v;
  }

  function soloView() {
    const p = G.sim.players.get('you');
    for (const ev of G.sim.drainEvents()) if (G.sim.relevant(ev, p)) handleEvent(ev);
    const s = G.sim.snapshotFor('you');
    return viewFromSnap(s, s.ships, s.bullets);
  }

  // ----------------------------------------------------------------- events
  function handleEvent(ev) {
    if (ev.type === 'msg') feed(ev.text, ev.color);
    else if (ev.type === 'discovery') banner('★ HABITABLE WORLD FOUND ★', ev.name + ' — discovered by ' + ev.by);
    else R.event(ev, G.myId);
  }
  function feed(text, color) {
    const f = $('feed');
    const d = document.createElement('div');
    d.textContent = text; d.style.color = color || '#cfe8ff';
    f.appendChild(d);
    while (f.children.length > 9) f.removeChild(f.firstChild);
    setTimeout(() => { d.style.opacity = '0'; setTimeout(() => d.remove(), 1000); }, 9000);
  }
  function banner(title, sub) {
    const b = document.createElement('div');
    b.style.cssText = 'position:fixed;left:50%;top:28%;transform:translateX(-50%);text-align:center;color:#5dff9b;font-size:34px;font-weight:bold;letter-spacing:4px;text-shadow:0 0 20px #5dff9b;pointer-events:none;transition:opacity 1.5s';
    b.innerHTML = title + '<div style="font-size:18px;color:#dfffea;letter-spacing:1px;margin-top:6px"></div>';
    b.lastChild.textContent = sub;
    document.body.appendChild(b);
    setTimeout(() => { b.style.opacity = '0'; setTimeout(() => b.remove(), 1600); }, 6000);
  }

  // ------------------------------------------------------------------ HUD
  const chips = (items, max) => {
    const keys = Object.keys(items).filter((k) => items[k] > 0).sort((a, b) => C.RESOURCES[a].tier - C.RESOURCES[b].tier);
    if (!keys.length) return '<span style="color:var(--dim)">empty</span>';
    return keys.slice(0, max || 99).map((k) => '<span class="chip"><span style="color:' + C.RESOURCES[k].color + '">●</span> <b>' + C.RESOURCES[k].name + '</b> ' + items[k] + '</span>').join('');
  };
  const pct = (a, b) => Math.max(0, Math.min(100, (a / b) * 100)) + '%';

  function updateHud(v, now) {
    const y = v.you, s = y.stats;
    $('hpbar').style.width = pct(y.hp, s.maxHp); $('hptxt').textContent = Math.ceil(y.hp) + '/' + s.maxHp;
    $('shbar').style.width = pct(y.sh, s.maxShield); $('shtxt').textContent = Math.ceil(y.sh) + '/' + s.maxShield;
    $('fubar').style.width = pct(y.fuel, s.fuelCap); $('futxt').textContent = Math.floor(y.fuel) + '/' + s.fuelCap;
    $('death').classList.toggle('hidden', !y.dead);
    if (y.dead) $('respawn').textContent = Math.ceil(y.respawnIn);
    const cds = { dash: [y.cds.dash, s.dashCd, true], missile: [y.cds.missile, s.missileCd, s.missiles > 0], recall: [y.cds.recall, 45, true], jump: [y.cds.jump, s.hyperCd, s.hyper > 0] };
    for (const k in cds) {
      const [cd, max, on] = cds[k];
      const el = $('ab-' + k);
      el.classList.toggle('off', !on);
      el.lastChild.style.height = on ? pct(cd, max) : '100%';
    }
    if (now - G.hudAt < 120) return;
    G.hudAt = now;
    $('pname').textContent = y.name;
    $('plevel').textContent = 'Pilot Lv ' + y.level;
    $('xpbar').style.width = pct(y.xp, y.xpNext);
    $('pclass').innerHTML = 'Ship Class <b style="color:' + R.accentFor(y.cls) + '">' + y.cls + '</b>';
    $('pkd').textContent = 'K ' + y.kills + ' · NPC ' + y.npcKills + ' · D ' + y.deaths;
    const r = Math.hypot(y.x, y.y);
    const z = C.zoneForRadius(r);
    $('zone').textContent = z.name.toUpperCase();
    $('zone').style.color = z.safe ? '#8fe3ff' : ['#8fe3ff', '#ffe066', '#ffb347', '#ff7b7b', '#5dff9b', '#ff3355'][z.tier];
    $('zonesub').innerHTML = z.sub + ' · ' + (r / 1000).toFixed(1) + 'k from Ark · ' + (z.safe ? '<span style="color:#7dff9b">PvP OFF</span>' : '<span style="color:#ff6b6b">PvP ON</span>') + (z.rad ? ' · Radiation ' + z.rad : '');
    $('warn').textContent = y.warn.join('  ·  ');
    const total = Sim.cargoTotal(y.cargo);
    const ign = Object.keys(y.ignore || {}).filter((k) => C.RESOURCES[k]);
    $('bl').innerHTML = '<div class="lbl" style="margin-bottom:3px"><span>CARGO ' + total + ' / ' + s.cargo + (total >= s.cargo ? ' <span style="color:#ff6b6b">FULL</span>' : '') + '</span><span style="margin-left:14px">lost if destroyed · <b class="mng" style="color:var(--ui)">I</b> manage hold</span></div>' + chips(y.cargo) +
      (ign.length ? '<div class="lbl" style="margin-top:3px"><span>Not collecting: ' + ign.map((k) => C.RESOURCES[k].name).join(', ') + '</span></div>' : '');
    if (G.inv) renderInv(y);

    // context prompt
    let pr = '';
    if (y.chargeT > 0) pr = '<b style="color:#c08cff">HYPERDRIVE CHARGING</b> — aim at your destination (J to abort)<div class="pb"><i style="width:' + pct(2.5 - y.chargeT, 2.5) + ';background:#c08cff"></i></div>';
    else if (y.recallT > 0) pr = '<b>RECALLING TO THE ARK</b> — avoid damage<div class="pb"><i style="width:' + pct(4 - y.recallT, 4) + '"></i></div>';
    else if (y.harvest) {
      const h = y.harvest;
      const res = h.res.map((k) => '<span style="color:' + C.RESOURCES[k].color + '">' + C.RESOURCES[k].name + '</span>').join(' / ');
      pr = (h.active ? '<b>EXTRACTING</b> ' : 'Hold <b>E</b> to extract ') + res + ' from ' + h.name + ' <span style="color:var(--dim)">(deposits ' + h.stock + ')</span>';
    } else if (y.docked) pr = 'Docked at the Ark — press <b>TAB</b> to open the hangar';
    else if (total >= s.cargo) pr = '<span style="color:#ffb86b">Cargo full — fly back to the Ark, press <b>R</b> to recall, or <b>I</b> to drop junk</span>';
    else if (y.level <= 1 && y.safe && now - G.startedAt < 90000) pr = 'Shoot asteroids with <b>Left Mouse</b> to mine them — fly over the ore to collect';
    if (s.genesis && G.genesis) pr += '<div style="color:#5dff9b;margin-top:4px">Genesis Scanner: habitable signal ' + (Math.hypot(G.genesis.x - y.x, G.genesis.y - y.y) / 1000).toFixed(1) + 'k away</div>';
    $('prompt').innerHTML = pr;
    if (G.hangar) renderHangar(v);
  }

  // ---------------------------------------------------------------- hangar
  function toggleHangar() {
    G.hangar = !G.hangar;
    $('hangar').classList.toggle('hidden', !G.hangar);
    G.hangarKey = '';
    if (G.hangar && G.view) renderHangar(G.view);
  }
  $('hclose').onclick = toggleHangar;
  // Every player action goes to the local sim (solo) or the server (online).
  function act(m) {
    if (G.mode === 'solo') {
      const sim = G.sim;
      if (m.t === 'craft') sim.craft('you', m.slot);
      else if (m.t === 'jettison') sim.jettison('you', m.res, m.n);
      else if (m.t === 'ignore') sim.setIgnore('you', m.res, m.on);
      else if (m.t === 'exchange') sim.exchange('you', m.from, m.to, m.lots);
      else if (m.t === 'scrap') sim.scrap('you', m.res, m.n);
    } else if (G.ws && G.ws.readyState === 1) G.ws.send(JSON.stringify(m));
    G.invKey = ''; G.hangarKey = '';
  }
  function craft(slot) { act({ t: 'craft', slot }); }

  // ---------------------------------------------------------- cargo hold
  function toggleInv() {
    G.inv = !G.inv;
    $('inv').classList.toggle('hidden', !G.inv);
    $('help').classList.toggle('hidden', G.inv || !G.help); // they share the left side of the screen
    G.invKey = '';
    if (G.inv && G.view) renderInv(G.view.you);
  }
  function renderInv(y) {
    const key = JSON.stringify([y.cargo, y.ignore]);
    if (key === G.invKey) return;
    G.invKey = key;
    const ign = y.ignore || {};
    const rows = Object.keys(C.RESOURCES).sort((a, b) => C.RESOURCES[a].tier - C.RESOURCES[b].tier).map((k) => {
      const r = C.RESOURCES[k], n = y.cargo[k] || 0, off = n > 0 ? '' : ' disabled';
      return '<tr class="' + (ign[k] ? 'ign' : '') + '"><td class="nm"><span style="color:' + r.color + '">●</span> ' + r.name + '</td>' +
        '<td style="color:var(--dim)">T' + r.tier + '</td><td class="n">' + n + '</td>' +
        '<td><button data-drop="' + k + '" data-n="1"' + off + '>-1</button><button data-drop="' + k + '" data-n="10"' + off + '>-10</button><button data-drop="' + k + '" data-n="0"' + off + '>Drop all</button></td>' +
        '<td><label><input type="checkbox" data-ign="' + k + '"' + (ign[k] ? '' : ' checked') + '> collect</label></td></tr>';
    });
    $('invRows').innerHTML = rows.join('');
    for (const b of $('invRows').querySelectorAll('button[data-drop]')) b.onclick = () => act({ t: 'jettison', res: b.dataset.drop, n: +b.dataset.n });
    for (const c of $('invRows').querySelectorAll('input[data-ign]')) c.onchange = () => act({ t: 'ignore', res: c.dataset.ign, on: !c.checked });
  }

  // ----------------------------------------------------------- exchange
  function fillSelect(sel, opts) {
    const keep = sel.value;
    sel.innerHTML = opts.map((o) => '<option value="' + o[0] + '">' + o[1] + '</option>').join('');
    if (opts.some((o) => o[0] === keep)) sel.value = keep;
  }
  const resName = (k) => C.RESOURCES[k].name;
  const byTier = (a, b) => C.RESOURCES[a].tier - C.RESOURCES[b].tier;
  function updateExchange() {
    const v = G.view;
    if (!v) return;
    const y = v.you;
    const owned = Object.keys(y.vault).filter((k) => C.RESOURCES[k] && y.vault[k] > 0).sort(byTier);
    fillSelect($('exFrom'), owned.map((k) => [k, resName(k) + ' (' + y.vault[k] + ')']));
    const from = $('exFrom').value;
    const targets = from ? Object.keys(C.RESOURCES).filter((k) => C.exchangeQuote(from, k, y.maxTier)).sort(byTier) : [];
    fillSelect($('exTo'), targets.map((k) => { const q = C.exchangeQuote(from, k, y.maxTier); return [k, resName(k) + '  (' + q.give + '→' + q.get + ')']; }));
    const to = $('exTo').value;
    const q = from && to ? C.exchangeQuote(from, to, y.maxTier) : null;
    const lots = Math.max(1, Math.floor(+$('exLots').value) || 1);
    if (!y.docked) { $('exQuote').textContent = 'Dock at the Ark to trade.'; $('exGo').disabled = true; }
    else if (!q) { $('exQuote').textContent = owned.length ? 'Pick what you want.' : 'Your vault is empty — bank some cargo first.'; $('exGo').disabled = true; }
    else {
      const give = q.give * lots, ok = (y.vault[from] || 0) >= give;
      $('exQuote').innerHTML = 'Give <span class="' + (ok ? 'have' : 'need') + '">' + give + ' ' + resName(from) + '</span> → get <b>' + q.get * lots + ' ' + resName(to) + '</b>';
      $('exGo').disabled = !ok;
    }
    fillSelect($('scRes'), owned.map((k) => [k, resName(k) + ' (' + y.vault[k] + ')']));
    const sr = $('scRes').value, sn = Math.max(1, Math.floor(+$('scN').value) || 1);
    if (!y.docked) { $('scQuote').textContent = 'Dock at the Ark to scrap.'; $('scGo').disabled = true; }
    else if (!sr) { $('scQuote').textContent = 'Nothing banked to scrap.'; $('scGo').disabled = true; }
    else {
      const n = Math.min(sn, y.vault[sr] || 0);
      $('scQuote').textContent = 'Scrap ' + n + ' ' + resName(sr) + ' → +' + C.scrapXp(sr, n) + ' XP';
      $('scGo').disabled = n <= 0;
    }
  }
  for (const id of ['exFrom', 'exTo', 'scRes']) $(id).addEventListener('change', updateExchange);
  for (const id of ['exLots', 'scN']) $(id).addEventListener('input', updateExchange);
  $('exMax').onclick = () => {
    const v = G.view, from = $('exFrom').value, to = $('exTo').value;
    const q = v && from && to ? C.exchangeQuote(from, to, v.you.maxTier) : null;
    if (q) $('exLots').value = Math.max(1, Math.floor((v.you.vault[from] || 0) / q.give));
    updateExchange();
  };
  $('scAll').onclick = () => { const v = G.view, r = $('scRes').value; if (v && r) $('scN').value = v.you.vault[r] || 1; updateExchange(); };
  $('exGo').onclick = () => act({ t: 'exchange', from: $('exFrom').value, to: $('exTo').value, lots: Math.max(1, Math.floor(+$('exLots').value) || 1) });
  $('scGo').onclick = () => act({ t: 'scrap', res: $('scRes').value, n: Math.max(1, Math.floor(+$('scN').value) || 1) });
  function renderHangar(v) {
    const y = v.you, s = y.stats;
    const key = JSON.stringify([y.comp, y.vault, y.docked, y.level, y.maxTier]);
    if (key === G.hangarKey) return;
    G.hangarKey = key;
    updateExchange();
    $('hangarNote').textContent = y.docked ? 'Docked — upgrades are built from your Ark vault. Upgrades are permanent.' : 'View only — fly back to the Ark (or press R) to install upgrades. Only banked resources can be used.';
    const dps = Math.round(s.dmg * s.guns * s.fireRate);
    const rows = [
      ['Hull', s.maxHp + ' (' + Math.round(s.armor * 100) + '% armor)'], ['Shield', s.maxShield + ' (+' + s.shieldRegen + '/s)'],
      ['Speed', s.maxSpeed + ' (boost ×' + s.boostMult.toFixed(2) + ')'], ['Weapons', s.guns + ' × ' + Math.round(s.dmg) + ' dmg · ' + s.fireRate + '/s'], ['Gun DPS', dps],
      ['Missiles', s.missiles ? s.missileCount + ' × ' + Math.round(s.missileDmg) : 'none'], ['Cargo', s.cargo], ['Mining', '×' + s.mineMult.toFixed(1) + ' dmg · ×' + s.yieldMult.toFixed(2) + ' yield'],
      ['Hazard plating', s.hazard], ['Radar', (s.radar / 1000).toFixed(1) + 'k' + (s.genesis ? ' + Genesis' : '')], ['Hyperjump', s.hyper ? (s.hyperRange / 1000) + 'k / ' + s.hyperCd + 's' : 'none'],
      ['Ship Class', y.cls],
    ];
    $('hstats').innerHTML = rows.map((r) => r[0] + ' <b>' + r[1] + '</b>').join('<br>');
    $('hvault').innerHTML = chips(y.vault);
    const html = [];
    for (const id of C.SLOT_ORDER) {
      const def = C.SLOTS[id], L = y.comp[id] || 0, max = C.slotMax(id);
      let pips = '';
      for (let i = 1; i <= max; i++) pips += '<i class="' + (i <= L ? 'on' : '') + '"></i>';
      let costHtml = '', can = y.docked;
      if (L < max) {
        const cost = C.upgradeCost(id, L + 1);
        costHtml = Object.keys(cost).map((r) => {
          const have = y.vault[r] || 0, ok = have >= cost[r];
          if (!ok) can = false;
          return '<span class="chip"><span style="color:' + C.RESOURCES[r].color + '">●</span> ' + C.RESOURCES[r].name + ' <span class="' + (ok ? 'have' : 'need') + '">' + have + '/' + cost[r] + '</span></span>';
        }).join('');
        const t = Math.min(5, L + 1 + (def.offset || 0) - 1);
        costHtml = '<div style="color:var(--dim);margin-bottom:2px">Needs Tier ' + ['0 (safe zone)', 'I', 'II', 'III', 'IV', 'V'][t] + ' materials</div>' + costHtml;
      } else can = false;
      html.push('<div class="slot"><h3>' + def.name + ' <span>' + (id === 'hyperdrive' && !L ? 'Not installed' : C.markName(L)) + '</span></h3><div class="pips">' + pips + '</div><div class="d">' + def.desc + '</div>' + (L < max ? costHtml : '<div class="have">MAXED</div>') +
        (L < max ? '<button data-slot="' + id + '"' + (can ? '' : ' disabled') + '>Upgrade → ' + C.markName(L + 1) + '</button>' : '') + '</div>');
    }
    $('hslots').innerHTML = html.join('');
    for (const b of $('hslots').querySelectorAll('button[data-slot]')) b.onclick = () => craft(b.dataset.slot);
  }
  function drawPreview(v, now) {
    pctx.setTransform(1, 0, 0, 1, 0, 0);
    pctx.clearRect(0, 0, prev.width, prev.height);
    pctx.translate(prev.width / 2, prev.height / 2);
    pctx.scale(4, 4);
    pctx.rotate(-Math.PI / 2 + Math.sin(now / 1500) * 0.4);
    R.drawPlayerShip(pctx, v.you.comp, v.you.cls, { thrust: true, t: now / 1000, sh: v.you.sh, ms: v.you.stats.maxShield });
  }

  // ------------------------------------------------------------------ loop
  let last = performance.now(), acc = 0;
  function frame(now) {
    requestAnimationFrame(frame);
    const dt = Math.min(0.1, (now - last) / 1000);
    last = now;
    if (!G.mode || !G.myId) return;
    const input = buildInput();
    let v = null;
    if (G.mode === 'solo') {
      G.sim.setInput('you', input);
      acc += dt;
      let steps = 0;
      while (acc >= 1 / 60 && steps < 6) { G.sim.update(1 / 60); acc -= 1 / 60; steps++; }
      if (steps === 6) acc = 0;
      v = soloView();
    } else {
      if (now - G.lastSend > 33 && G.ws.readyState === 1) { G.lastSend = now; G.ws.send(JSON.stringify({ t: 'in', i: input })); }
      v = netView(now, dt, input);
    }
    if (!v) return;
    G.view = v;
    const y = v.you;
    // camera with slight look-ahead toward the cursor
    const lx = (G.mouse.x - W_ / 2) / R.cam.zoom * 0.18, ly = (G.mouse.y - H_ / 2) / R.cam.zoom * 0.18;
    const tx = y.x + lx, ty = y.y + ly;
    if (Math.hypot(tx - R.cam.x, ty - R.cam.y) > 3000) { R.cam.x = tx; R.cam.y = ty; }
    R.cam.x += (tx - R.cam.x) * Math.min(1, dt * 8);
    R.cam.y += (ty - R.cam.y) * Math.min(1, dt * 8);
    if (y.stats.genesis && now - G.genesisAt > 3000) { G.genesisAt = now; G.genesis = W.findNearestHabitable(R.seed, y.x, y.y, 50); }
    if (!y.stats.genesis) G.genesis = null;

    ctx.setTransform(DPR, 0, 0, DPR, 0, 0);
    R.draw(ctx, W_, H_, v, dt, now / 1000);
    R.drawRadar(rctx, radar.width, v, G.genesis);
    updateHud(v, now);
    if (G.map) { mctx.setTransform(DPR, 0, 0, DPR, 0, 0); R.drawMap(mctx, W_, H_, v, G.genesis); }
    if (G.hangar) drawPreview(v, now);
  }
  requestAnimationFrame(frame);

  window.EXODUS = G; // handy for debugging in the console
})();
