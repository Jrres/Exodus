// EXODUS — deterministic procedural universe.
// The galaxy is infinite and split into CHUNK x CHUNK cells. Each cell's content
// is generated from (seed, cx, cy) so server and clients produce the exact same
// universe without ever sending it over the network. Only *changes* (mined
// asteroids, looted ruins) are tracked and synced.
(function (g) {
  'use strict';
  const C = (typeof module !== 'undefined' && module.exports) ? require('./config') : g.ExoConfig;

  const CHUNK = 1500;
  const TAU = Math.PI * 2;

  function hash3(a, b, c) {
    let h = (a | 0) ^ Math.imul(b | 0, 0x27d4eb2d) ^ Math.imul(c | 0, 0x165667b1);
    h = Math.imul(h ^ (h >>> 15), 0x85ebca6b);
    h = Math.imul(h ^ (h >>> 13), 0xc2b2ae35);
    return (h ^ (h >>> 16)) >>> 0;
  }
  function rngFrom(seed) {
    let a = seed >>> 0;
    return function () {
      a = (a + 0x6D2B79F5) | 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  const SYL = ['ka', 've', 'lo', 'rin', 'tho', 'xa', 'mi', 'zu', 'or', 'an', 'eth', 'qui', 'dra', 'sol', 'nex', 'ul', 'pra', 'tor', 'vey', 'is', 'cal', 'ny', 'os', 'ter'];
  const SUFFIX = ['I', 'II', 'III', 'IV', 'Prime', 'b', 'c', 'Major'];
  function genName(rng) {
    const n = 2 + ((rng() * 2) | 0);
    let s = '';
    for (let i = 0; i < n; i++) s += SYL[(rng() * SYL.length) | 0];
    s = s[0].toUpperCase() + s.slice(1);
    if (rng() < 0.5) s += ' ' + SUFFIX[(rng() * SUFFIX.length) | 0];
    return s;
  }

  const PLANET_TYPES = [
    { type: 'rocky',   min: 1, res: ['titanium', 'iron'],      c1: '#9a8a78', c2: '#4d4038' },
    { type: 'ice',     min: 1, res: ['fuel', 'silicon'],       c1: '#d2efff', c2: '#5a90c8' },
    { type: 'lava',    min: 2, res: ['iridium', 'plasma'],     c1: '#ff8a3a', c2: '#4a1208' },
    { type: 'toxic',   min: 3, res: ['xenotech', 'quantum'],   c1: '#b4ff6a', c2: '#24501a' },
    { type: 'crystal', min: 4, res: ['quantum', 'darkmatter'], c1: '#e2b8ff', c2: '#3f2470' },
    { type: 'void',    min: 5, res: ['voidshard', 'darkmatter'], c1: '#ff5a7a', c2: '#18040c' },
  ];
  const STAR_COLORS = ['#fff4d6', '#ffd27a', '#ff9b5a', '#a9d4ff', '#ffffff'];

  function chunkCenterR(cx, cy) { return Math.hypot((cx + 0.5) * CHUNK, (cy + 0.5) * CHUNK); }

  // Habitable worlds are rolled independently of everything else so they can
  // be searched cheaply (the Genesis scanner does exactly that).
  function isHabitable(seed, cx, cy) {
    if (C.zoneForRadius(chunkCenterR(cx, cy)).tier < 4) return false;
    return rngFrom(hash3(seed ^ 0x5eed5eed, cx, cy))() < 0.0018;
  }
  function findNearestHabitable(seed, x, y, maxRing) {
    const ccx = Math.floor(x / CHUNK), ccy = Math.floor(y / CHUNK);
    let best = null, bd = Infinity;
    for (let k = 0; k <= maxRing; k++) {
      for (let dx = -k; dx <= k; dx++) {
        for (let dy = -k; dy <= k; dy++) {
          if (Math.max(Math.abs(dx), Math.abs(dy)) !== k) continue;
          const cx = ccx + dx, cy = ccy + dy;
          if (!isHabitable(seed, cx, cy)) continue;
          const px = (cx + 0.5) * CHUNK, py = (cy + 0.5) * CHUNK;
          const d = Math.hypot(px - x, py - y);
          if (d < bd) { bd = d; best = { x: px, y: py, d }; }
        }
      }
      if (best && k * CHUNK > bd + CHUNK) break;
    }
    return best;
  }

  function addField(ch, rng, n, fx, fy, spread) {
    const ox = ch.cx * CHUNK, oy = ch.cy * CHUNK;
    const table = C.resourceTable(ch.tier);
    const m = 75;
    for (let i = 0; i < n; i++) {
      const a = rng() * TAU, d = spread * Math.sqrt(rng());
      const x = Math.min(ox + CHUNK - m, Math.max(ox + m, fx + Math.cos(a) * d));
      const y = Math.min(oy + CHUNK - m, Math.max(oy + m, fy + Math.sin(a) * d));
      const r = 16 + rng() * rng() * 50;
      const verts = [];
      const nv = 9 + ((rng() * 4) | 0);
      for (let v = 0; v < nv; v++) verts.push(0.72 + rng() * 0.4);
      ch.asteroids.push({
        id: ch.key + ':' + ch.asteroids.length,
        x, y, r,
        res: C.pickWeighted(rng, table),
        hp: Math.round(r * 2.2 * (1 + ch.tier * 0.6)),
        verts, rot: rng() * TAU,
      });
    }
  }

  function genChunk(seed, cx, cy) {
    const key = cx + ',' + cy;
    const rng = rngFrom(hash3(seed, cx, cy));
    const ox = cx * CHUNK, oy = cy * CHUNK;
    const mx = ox + CHUNK / 2, my = oy + CHUNK / 2;
    const r = Math.hypot(mx, my);
    const zone = C.zoneForRadius(r);
    const tier = zone.tier;
    const ch = { cx, cy, key, tier, asteroids: [], bodies: [], sites: [] };
    const bx = mx + (rng() - 0.5) * 300, by = my + (rng() - 0.5) * 300;

    if (isHabitable(seed, cx, cy)) {
      ch.bodies.push({ id: 'b' + key, type: 'planet', habitable: true, x: bx, y: by, r: 380, name: 'New ' + genName(rng), c1: '#5fd0ff', c2: '#1d7a3a', res: ['quantum', 'xenotech'], ring: false, seed: hash3(seed, cx, cy) });
      return ch;
    }
    if (r < 900) return ch; // keep the Ark's surroundings clear

    let acc = 0;
    const roll = rng();
    const pick = (p) => { acc += p; return roll < acc; };

    if (tier >= 3 && pick(0.012 * (tier - 2))) {
      ch.bodies.push({ id: 'b' + key, type: 'blackhole', x: bx, y: by, r: 90 + 15 * tier, pull: 2400, name: 'Singularity ' + genName(rng), res: tier >= 5 ? ['darkmatter', 'voidshard'] : ['darkmatter', 'quantum'] });
    } else if (tier >= 2 && pick(0.03)) {
      ch.bodies.push({ id: 'b' + key, type: 'star', x: bx, y: by, r: 220 + rng() * 160, heat: tier, color: STAR_COLORS[(rng() * STAR_COLORS.length) | 0], name: genName(rng), res: tier >= 4 ? ['plasma', 'quantum'] : ['plasma', 'iridium'] });
    } else if (tier >= 1 && pick(0.06)) {
      const opts = PLANET_TYPES.filter((p) => p.min <= tier);
      const pt = opts[(rng() * opts.length) | 0];
      const pr = 200 + rng() * 260;
      ch.bodies.push({ id: 'b' + key, type: 'planet', ptype: pt.type, x: bx, y: by, r: pr, name: genName(rng), c1: pt.c1, c2: pt.c2, res: pt.res, ring: rng() < 0.35, seed: hash3(seed, cx, cy) });
    } else if (tier >= 1 && pick(0.045 + 0.01 * tier)) {
      const pieces = [];
      const np = 4 + ((rng() * 5) | 0);
      for (let i = 0; i < np; i++) pieces.push([(rng() - 0.5) * 320, (rng() - 0.5) * 320, 40 + rng() * 110, 14 + rng() * 40, rng() * TAU]);
      ch.sites.push({ id: 's' + key, type: 'ruin', x: bx, y: by, tier, size: 1 + ((rng() * 2) | 0), pieces });
    } else if (tier >= 1 && pick(0.07)) {
      ch.sites.push({ id: 's' + key, type: 'wreck', x: bx, y: by, tier, size: 1, rot: rng() * TAU, pieces: [] });
      addField(ch, rng, 3 + ((rng() * 4) | 0), bx, by, 380);
    } else if (pick(tier === 0 ? 1 : 0.55)) {
      const n = (tier === 0 ? 8 : 5) + ((rng() * 9) | 0) + tier;
      addField(ch, rng, n, ox + 300 + rng() * (CHUNK - 600), oy + 300 + rng() * (CHUNK - 600), 220 + rng() * 280);
    }
    return ch;
  }

  // Random container contents scaled by tier and size.
  function rollLoot(rng, tier, size) {
    const table = C.resourceTable(Math.min(5, tier));
    const items = {};
    const picks = 2 + ((rng() * 2) | 0);
    for (let i = 0; i < picks; i++) {
      const res = C.pickWeighted(rng, table);
      items[res] = (items[res] || 0) + Math.ceil(size * (0.5 + rng()));
    }
    return items;
  }

  const World = { CHUNK, hash3, rngFrom, genChunk, genName, isHabitable, findNearestHabitable, rollLoot, chunkCenterR };
  if (typeof module !== 'undefined' && module.exports) module.exports = World;
  else g.ExoWorld = World;
})(typeof globalThis !== 'undefined' ? globalThis : this);
