// EXODUS — authoritative game simulation.
// Runs on the server for multiplayer, or inside the browser for solo play.
(function (g) {
  'use strict';
  const isNode = typeof module !== 'undefined' && module.exports;
  const C = isNode ? require('./config') : g.ExoConfig;
  const W = isNode ? require('./world') : g.ExoWorld;
  const { CHUNK } = W;
  const TAU = Math.PI * 2;
  const VIEW = 2600;
  const d2 = (ax, ay, bx, by) => { const dx = ax - bx, dy = ay - by; return dx * dx + dy * dy; };
  const num = (v, lo, hi, def) => (typeof v === 'number' && isFinite(v) ? Math.min(hi, Math.max(lo, v)) : def);
  const rnd = Math.random;

  function cargoTotal(items) { let t = 0; for (const k in items) t += items[k]; return t; }

  class Sim {
    constructor(opts) {
      opts = opts || {};
      this.seed = opts.seed != null ? opts.seed : 1337;
      this.time = 0;
      this.players = new Map();
      this.npcs = new Map();
      this.bullets = [];
      this.loot = new Map();
      this.chunks = new Map();
      this.ast = new Map();       // asteroid id -> { hp, dead, until }
      this.sites = new Map();     // ruin/wreck id -> { until }
      this.bodyStock = new Map(); // planet/star id -> { stock, t }
      this.discoveries = opts.discoveries || {};
      this.events = [];
      this.nid = 1;
      this.spawnTimer = 0;
    }

    // ---------------------------------------------------------------- world
    uid() { return this.nid++; }
    chunk(cx, cy) {
      const k = cx + ',' + cy;
      let c = this.chunks.get(k);
      if (!c) {
        c = W.genChunk(this.seed, cx, cy);
        this.chunks.set(k, c);
        if (this.chunks.size > 8000) {
          const it = this.chunks.keys();
          for (let i = 0; i < 2000; i++) this.chunks.delete(it.next().value);
        }
      }
      return c;
    }
    chunkAt(x, y) { return this.chunk(Math.floor(x / CHUNK), Math.floor(y / CHUNK)); }
    near(x, y, fn) {
      const cx = Math.floor(x / CHUNK), cy = Math.floor(y / CHUNK);
      for (let dx = -1; dx <= 1; dx++) for (let dy = -1; dy <= 1; dy++) fn(this.chunk(cx + dx, cy + dy));
    }
    astAlive(a) {
      const s = this.ast.get(a.id);
      if (!s || !s.dead) return true;
      if (this.time >= s.until) { this.ast.delete(a.id); return true; }
      return false;
    }

    emit(ev) { this.events.push(ev); }
    msg(text, color, to) { this.emit({ type: 'msg', text, color: color || '#cfe8ff', to: to != null ? to : 'all' }); }
    floater(p, text, color) { this.emit({ type: 'float', x: p.x, y: p.y - 34, text, color, to: p.id }); }
    drainEvents() { const e = this.events; this.events = []; return e; }
    relevant(ev, p) {
      if (ev.to === 'all') return true;
      if (ev.to != null) return ev.to === p.id;
      return d2(ev.x, ev.y, p.x, p.y) < VIEW * VIEW;
    }

    // -------------------------------------------------------------- players
    addPlayer(id, profile) {
      profile = profile || {};
      const comp = {};
      for (const k of C.SLOT_ORDER) comp[k] = Math.min(C.slotMax(k), Math.max(0, (profile.comp && profile.comp[k]) | 0));
      const p = {
        id, kind: 'p', name: String(profile.name || 'Pilot').slice(0, 16),
        comp, vault: Object.assign({}, profile.vault), cargo: Object.assign({}, profile.cargo),
        xp: profile.xp | 0, level: Math.max(1, profile.level | 0), kills: profile.kills | 0, npcKills: profile.npcKills | 0,
        deaths: profile.deaths | 0, maxTier: profile.maxTier | 0, found: (profile.found || []).slice(),
        ignore: Object.assign({}, profile.ignore), // resources the ship won't scoop up
        x: 0, y: 0, vx: 0, vy: 0, a: -Math.PI / 2, r: 18, hp: 1, sh: 0, fuel: 0,
        input: { mx: 0, my: 0, ax: 0, ay: -100, fire: false, alt: false, boost: false, use: false, dash: 0, recall: 0, jump: 0 },
        seen: { dash: 0, recall: 0, jump: 0 },
        fireCd: 0, missileCd: 0, dashCd: 0, recallCd: 0, jumpCd: 0, recallT: 0, chargeT: 0,
        lastHit: -99, dead: false, respawnAt: 0, docked: false, harvestT: 0, harvest: null, warn: [],
        iframe: 0, lastDamager: null, fullMsgAt: -99, safe: true, tier: 0, boosting: false,
      };
      this.recalc(p);
      this.placeAtStation(p);
      p.hp = p.stats.maxHp; p.sh = p.stats.maxShield; p.fuel = p.stats.fuelCap;
      this.players.set(id, p);
      this.msg(p.name + ' launched from the Ark.', '#8fe3ff');
      return p;
    }
    removePlayer(id) {
      const p = this.players.get(id);
      if (!p) return null;
      this.players.delete(id);
      this.msg(p.name + ' left the sector.', '#7a8fa8');
      return this.profileOf(p);
    }
    profileOf(p) {
      return { name: p.name, comp: Object.assign({}, p.comp), vault: Object.assign({}, p.vault), cargo: Object.assign({}, p.cargo), xp: p.xp, level: p.level, kills: p.kills, npcKills: p.npcKills, deaths: p.deaths, maxTier: p.maxTier, found: p.found.slice(), ignore: Object.assign({}, p.ignore) };
    }
    recalc(p) {
      const hr = p.stats ? p.hp / p.stats.maxHp : 1;
      p.stats = C.shipStats(p.comp, p.level);
      p.cls = C.shipClass(p.comp);
      p.hp = Math.min(p.stats.maxHp, p.stats.maxHp * hr);
    }
    placeAtStation(p) {
      const a = rnd() * TAU;
      p.x = C.STATION.x + Math.cos(a) * 280; p.y = C.STATION.y + Math.sin(a) * 280;
      p.vx = 0; p.vy = 0;
    }
    setInput(id, i) {
      const p = this.players.get(id);
      if (!p || !i) return;
      const t = p.input;
      t.mx = num(i.mx, -1, 1, 0); t.my = num(i.my, -1, 1, 0);
      t.ax = num(i.ax, -1e9, 1e9, t.ax); t.ay = num(i.ay, -1e9, 1e9, t.ay);
      t.fire = !!i.fire; t.alt = !!i.alt; t.boost = !!i.boost; t.use = !!i.use;
      t.dash = i.dash | 0; t.recall = i.recall | 0; t.jump = i.jump | 0;
    }
    gainXp(p, n) {
      n = Math.round(n);
      if (n <= 0) return;
      p.xp += n;
      let up = false;
      while (p.xp >= C.xpForLevel(p.level)) { p.xp -= C.xpForLevel(p.level); p.level++; up = true; }
      if (up) {
        this.recalc(p);
        this.msg('Pilot level ' + p.level + '! (+2% hull & damage)', '#ffe066', p.id);
        this.emit({ type: 'levelup', x: p.x, y: p.y });
      }
    }
    craft(id, slot) {
      const p = this.players.get(id);
      if (!p || p.dead || !C.SLOTS[slot]) return;
      if (!p.docked) { this.msg('Dock at the Ark to install upgrades.', '#ffb86b', id); return; }
      const L = p.comp[slot] + 1;
      if (L > C.slotMax(slot)) { this.msg(C.SLOTS[slot].name + ' is fully upgraded.', '#ffb86b', id); return; }
      const cost = C.upgradeCost(slot, L);
      for (const r in cost) {
        if ((p.vault[r] || 0) < cost[r]) { this.msg('Need ' + (cost[r] - (p.vault[r] || 0)) + ' more ' + C.RESOURCES[r].name + '.', '#ff7b7b', id); return; }
      }
      for (const r in cost) p.vault[r] -= cost[r];
      p.comp[slot] = L;
      this.recalc(p);
      p.hp = p.stats.maxHp; p.sh = p.stats.maxShield; p.fuel = p.stats.fuelCap;
      this.gainXp(p, 40 * L);
      this.emit({ type: 'upgrade', x: p.x, y: p.y, to: p.id });
      this.msg(C.SLOTS[slot].name + ' upgraded to ' + C.markName(L) + '.', '#7dff9b', id);
    }

    // ------------------------------------------------------ cargo management
    // Eject `n` units (default: the whole stack) of a cargo resource as a floating crate.
    jettison(id, res, n) {
      const p = this.players.get(id);
      if (!p || p.dead || !C.isRes(res)) return 0;
      const have = p.cargo[res] || 0;
      n = Math.min(have, n > 0 ? Math.floor(n) : have);
      if (n <= 0) return 0;
      p.cargo[res] = have - n;
      if (p.cargo[res] <= 0) delete p.cargo[res];
      const back = p.a + Math.PI + (rnd() - 0.5) * 0.8;
      const lid = this.spawnLoot(p.x + Math.cos(back) * (p.r + 20), p.y + Math.sin(back) * (p.r + 20), { [res]: n }, 'crate', 90,
        p.vx * 0.3 + Math.cos(back) * 160, p.vy * 0.3 + Math.sin(back) * 160);
      const l = this.loot.get(lid);
      l.dropper = p.id; l.dropT = this.time + 4; // don't let the dropper scoop it straight back up
      this.floater(p, '-' + n + ' ' + C.RESOURCES[res].name, '#ffb86b');
      return n;
    }
    // Toggle whether the ship collects a resource from loot. Extracting with E always works.
    setIgnore(id, res, on) {
      const p = this.players.get(id);
      if (!p || !C.isRes(res)) return;
      if (on) p.ignore[res] = true; else delete p.ignore[res];
    }
    // Ark Exchange: `lots` trades of `from` -> `to` using banked (vault) materials.
    exchange(id, from, to, lots) {
      const p = this.players.get(id);
      if (!p || p.dead) return false;
      if (!p.docked) { this.msg('Dock at the Ark to use the exchange.', '#ffb86b', id); return false; }
      const q = C.exchangeQuote(from, to, p.maxTier);
      if (!q) { this.msg("The Ark can't supply that yet — reach that region first.", '#ff7b7b', id); return false; }
      lots = Math.max(1, Math.min(10000, Math.floor(lots) || 1));
      const give = q.give * lots, get = q.get * lots;
      if ((p.vault[from] || 0) < give) { this.msg('Need ' + give + ' ' + C.RESOURCES[from].name + ' for that trade.', '#ff7b7b', id); return false; }
      p.vault[from] -= give;
      if (p.vault[from] <= 0) delete p.vault[from];
      p.vault[to] = (p.vault[to] || 0) + get;
      this.msg('Exchanged ' + give + ' ' + C.RESOURCES[from].name + ' for ' + get + ' ' + C.RESOURCES[to].name + '.', '#7dff9b', id);
      return true;
    }
    // Recycle banked materials you don't need into pilot XP.
    scrap(id, res, n) {
      const p = this.players.get(id);
      if (!p || p.dead || !C.isRes(res)) return 0;
      if (!p.docked) { this.msg('Dock at the Ark to scrap materials.', '#ffb86b', id); return 0; }
      const have = p.vault[res] || 0;
      n = Math.min(have, n > 0 ? Math.floor(n) : have);
      if (n <= 0) return 0;
      p.vault[res] = have - n;
      if (p.vault[res] <= 0) delete p.vault[res];
      const xp = C.scrapXp(res, n);
      this.msg('Scrapped ' + n + ' ' + C.RESOURCES[res].name + ' for ' + xp + ' XP.', '#ffe066', id);
      this.gainXp(p, xp);
      return n;
    }

    // Give items to a player: fuel ice tops up the tank first, the rest goes to cargo.
    // Resources on the player's ignore list stay behind unless `force` (manual extraction).
    // Mutates `items` to hold whatever didn't fit. Returns units taken.
    giveItems(p, items, force) {
      let taken = 0;
      const s = p.stats;
      if (items.fuel > 0 && p.fuel < s.fuelCap) {
        const units = Math.min(items.fuel, Math.ceil((s.fuelCap - p.fuel) / 5));
        p.fuel = Math.min(s.fuelCap, p.fuel + units * 5);
        items.fuel -= units;
        this.floater(p, '+' + units * 5 + ' fuel', C.RESOURCES.fuel.color);
      }
      let free = s.cargo - cargoTotal(p.cargo);
      let leftover = false;
      for (const r in items) {
        if (items[r] <= 0) { delete items[r]; continue; }
        if (!force && p.ignore[r]) continue;
        const n = Math.min(items[r], free);
        if (n < items[r]) leftover = true;
        if (n <= 0) continue;
        p.cargo[r] = (p.cargo[r] || 0) + n;
        items[r] -= n; free -= n; taken += n;
        if (items[r] <= 0) delete items[r];
        this.floater(p, '+' + n + ' ' + C.RESOURCES[r].name, C.RESOURCES[r].color);
      }
      if (leftover && this.time - p.fullMsgAt > 4) {
        p.fullMsgAt = this.time;
        this.msg('Cargo full! Return to the Ark (or press R to recall) to bank it.', '#ffb86b', p.id);
      }
      return taken;
    }
    canTake(p, items) {
      if (items.fuel > 0 && p.fuel < p.stats.fuelCap - 4) return true;
      if (cargoTotal(p.cargo) >= p.stats.cargo) return false;
      for (const r in items) if (items[r] > 0 && !p.ignore[r]) return true;
      return false;
    }

    // ------------------------------------------------------------- update
    update(dt) {
      this.time += dt;
      for (const p of this.players.values()) this.updatePlayer(p, dt);
      for (const n of this.npcs.values()) this.updateNpc(n, dt);
      this.updateBullets(dt);
      this.updateLoot(dt);
      this.spawnTimer -= dt;
      if (this.spawnTimer <= 0) { this.spawnTimer = 1.2; this.spawnNpcs(); this.checkSites(); }
    }

    moveShip(s, mx, my, dt, maxSp, acc, handling) {
      s.vx += mx * acc * dt; s.vy += my * acc * dt;
      const k = Math.exp(-(mx || my ? 0.4 : handling) * dt);
      s.vx *= k; s.vy *= k;
      const sp = Math.hypot(s.vx, s.vy);
      if (sp > maxSp) { const t = Math.max(maxSp, sp - 900 * dt) / sp; s.vx *= t; s.vy *= t; }
      s.x += s.vx * dt; s.y += s.vy * dt;
    }
    collideWorld(s) {
      const ch = this.chunkAt(s.x, s.y);
      for (const a of ch.asteroids) {
        const rr = a.r * 0.85 + s.r;
        const dd = d2(s.x, s.y, a.x, a.y);
        if (dd < rr * rr && this.astAlive(a)) {
          const d = Math.sqrt(dd) || 1, nx = (s.x - a.x) / d, ny = (s.y - a.y) / d;
          s.x = a.x + nx * rr; s.y = a.y + ny * rr;
          const vn = s.vx * nx + s.vy * ny;
          if (vn < 0) { s.vx -= 1.5 * vn * nx; s.vy -= 1.5 * vn * ny; }
        }
      }
      for (const b of ch.bodies) {
        if (b.type === 'blackhole') continue;
        const rr = b.r + s.r;
        const dd = d2(s.x, s.y, b.x, b.y);
        if (dd < rr * rr) {
          const d = Math.sqrt(dd) || 1, nx = (s.x - b.x) / d, ny = (s.y - b.y) / d;
          s.x = b.x + nx * rr; s.y = b.y + ny * rr;
          const vn = s.vx * nx + s.vy * ny;
          if (vn < 0) { s.vx -= 1.3 * vn * nx; s.vy -= 1.3 * vn * ny; }
          if (b.type === 'star') s.burn = true;
        }
      }
    }

    updatePlayer(p, dt) {
      if (p.dead) { if (this.time >= p.respawnAt) this.respawn(p); return; }
      const s = p.stats, inp = p.input;
      const zone = C.zoneForRadius(Math.hypot(p.x, p.y));
      p.tier = zone.tier; p.safe = !!zone.safe;
      if (zone.tier > p.maxTier) {
        p.maxTier = zone.tier;
        this.gainXp(p, 150 * zone.tier);
        this.msg('New region discovered: ' + zone.name + ' (' + zone.sub + ')', '#8fe3ff', p.id);
      }
      p.a = Math.atan2(inp.ay - p.y, inp.ax - p.x);
      p.fireCd -= dt; p.missileCd -= dt; p.dashCd -= dt; p.recallCd -= dt; p.jumpCd -= dt; p.iframe -= dt;
      const inCombat = this.time - p.lastHit < 6;

      // --- movement
      let mx = inp.mx, my = inp.my;
      const ml = Math.hypot(mx, my);
      if (ml > 1) { mx /= ml; my /= ml; }
      let maxSp = s.maxSpeed, acc = s.accel;
      p.boosting = false;
      if (inp.boost && ml > 0.1 && p.fuel > 0 && p.chargeT <= 0) {
        maxSp *= s.boostMult; acc *= 1.5; p.fuel = Math.max(0, p.fuel - 8 * dt); p.boosting = true;
      }
      if (p.chargeT > 0) maxSp *= 0.3;
      if (p.recallT > 0) maxSp *= 0.25;
      this.moveShip(p, mx, my, dt, maxSp, acc, s.handling);
      p.burn = false;
      this.collideWorld(p);

      if (inp.dash !== p.seen.dash) {
        p.seen.dash = inp.dash;
        if (p.dashCd <= 0 && p.fuel >= 5) {
          const dl = Math.hypot(mx, my);
          const dx = dl > 0.1 ? mx / dl : Math.cos(p.a), dy = dl > 0.1 ? my / dl : Math.sin(p.a);
          p.vx += dx * s.dashPower; p.vy += dy * s.dashPower;
          p.dashCd = s.dashCd; p.fuel -= 5; p.iframe = 0.3;
          this.emit({ type: 'dash', x: p.x, y: p.y, a: Math.atan2(dy, dx) });
        }
      }

      // --- environment (radiation, heat, gravity, discovery)
      this.applyEnvironment(p, dt, zone);
      if (p.dead) return;

      // --- weapons
      if (inp.fire && p.fireCd <= 0 && p.chargeT <= 0 && p.recallT <= 0) this.firePlayer(p);
      if (inp.alt && s.missiles && p.missileCd <= 0 && p.chargeT <= 0) this.fireMissiles(p);

      // --- regen
      if (this.time - p.lastHit > s.shieldDelay) p.sh = Math.min(s.maxShield, p.sh + s.shieldRegen * dt);
      if (p.safe) p.fuel = Math.min(s.fuelCap, p.fuel + 3 * dt);

      // --- docking at the Ark
      const wasDocked = p.docked;
      p.docked = Math.hypot(p.x - C.STATION.x, p.y - C.STATION.y) < C.STATION.dockR;
      if (p.docked) {
        p.hp = s.maxHp; p.sh = s.maxShield; p.fuel = s.fuelCap;
        const tot = cargoTotal(p.cargo);
        if (tot > 0) {
          for (const r in p.cargo) p.vault[r] = (p.vault[r] || 0) + p.cargo[r];
          p.cargo = {};
          this.msg('Banked ' + tot + ' units in the Ark vault. Banked resources are never lost.', '#7dff9b', p.id);
          this.emit({ type: 'deposit', x: p.x, y: p.y, to: p.id });
        }
        if (!wasDocked) this.msg('Docked at the Ark — repaired & refueled. Press TAB for the hangar.', '#8fe3ff', p.id);
      }

      // --- recall to the Ark
      if (inp.recall !== p.seen.recall) {
        p.seen.recall = inp.recall;
        if (p.recallT > 0) { p.recallT = 0; this.msg('Recall cancelled.', '#ffb86b', p.id); }
        else if (Math.hypot(p.x, p.y) < 1200) this.msg('Already near the Ark.', '#ffb86b', p.id);
        else if (p.recallCd > 0) this.msg('Recall recharging (' + Math.ceil(p.recallCd) + 's).', '#ffb86b', p.id);
        else if (inCombat) this.msg("Can't recall while in combat.", '#ff7b7b', p.id);
        else { p.recallT = 4; this.msg('Recalling to the Ark... taking damage cancels it.', '#8fe3ff', p.id); }
      }
      if (p.recallT > 0) {
        p.recallT -= dt;
        if (p.recallT <= 0) {
          this.emit({ type: 'warp', x: p.x, y: p.y });
          this.placeAtStation(p); p.recallCd = 45;
          this.emit({ type: 'warp', x: p.x, y: p.y });
        }
      }

      // --- hyperdrive
      if (inp.jump !== p.seen.jump) {
        p.seen.jump = inp.jump;
        if (!s.hyper) this.msg('No hyperdrive installed. Craft one in the hangar (needs Tier II materials).', '#ffb86b', p.id);
        else if (p.chargeT > 0) { p.chargeT = 0; this.msg('Jump aborted.', '#ffb86b', p.id); }
        else if (p.jumpCd > 0) this.msg('Hyperdrive cooling (' + Math.ceil(p.jumpCd) + 's).', '#ffb86b', p.id);
        else if (p.fuel < s.hyperFuel) this.msg('Not enough fuel to jump (' + s.hyperFuel + ' needed).', '#ff7b7b', p.id);
        else { p.chargeT = 2.5; this.msg('Hyperdrive charging — aim where you want to go.', '#c08cff', p.id); }
      }
      if (p.chargeT > 0) {
        p.chargeT -= dt;
        if (p.chargeT <= 0) {
          this.emit({ type: 'warp', x: p.x, y: p.y });
          const ca = Math.cos(p.a), sa = Math.sin(p.a);
          p.x += ca * s.hyperRange; p.y += sa * s.hyperRange;
          p.vx = ca * s.maxSpeed; p.vy = sa * s.maxSpeed;
          p.fuel -= s.hyperFuel; p.jumpCd = s.hyperCd;
          this.emit({ type: 'warp', x: p.x, y: p.y });
        }
      }

      this.updateHarvest(p, dt);
    }

    applyEnvironment(p, dt, zone) {
      p.warn = [];
      const hz = p.stats.hazard;
      if (zone.rad > hz) {
        p.warn.push('RADIATION ' + zone.rad + ' > PLATING ' + hz);
        this.damage(p, (zone.rad - hz) * (2 + zone.tier) * dt, null, { env: true, cause: 'was cooked by cosmic radiation' });
      }
      this.near(p.x, p.y, (ch) => {
        for (const b of ch.bodies) {
          if (p.dead) return;
          const dx = b.x - p.x, dy = b.y - p.y, d = Math.hypot(dx, dy) || 1;
          if (b.type === 'blackhole') {
            if (d < b.pull) {
              const f = Math.min(1500, 2.2e5 / d);
              p.x += (dx / d) * f * dt; p.y += (dy / d) * f * dt;
              p.warn.push('GRAVITY WELL');
              if (d < b.r * 0.7) this.kill(p, null, 'was consumed by a black hole');
            }
          } else {
            const reach = b.r * 2.2;
            if (d < reach) {
              const f = 40 * (1 - (d - b.r) / (reach - b.r));
              p.x += (dx / d) * f * dt; p.y += (dy / d) * f * dt;
            }
            if (b.type === 'star' && d < b.r * 3) {
              const heat = b.heat;
              if (hz < heat) {
                p.warn.push('STELLAR HEAT ' + heat + ' > PLATING ' + hz);
                this.damage(p, (heat - hz + 1) * 10 * (1 - (d - b.r) / (2 * b.r)) * dt, null, { env: true, cause: 'burned up near a star' });
              }
            }
            if (b.habitable && d < b.r * 2.2) this.discover(p, b);
          }
        }
      });
      if (p.burn && !p.dead) this.damage(p, 120 * dt, null, { env: true, cause: 'flew into a star' });
    }

    discover(p, b) {
      if (p.found.indexOf(b.id) >= 0) return;
      p.found.push(b.id);
      this.gainXp(p, 5000);
      const prev = this.discoveries[b.id];
      if (!prev) {
        this.discoveries[b.id] = { by: p.name, name: b.name, x: Math.round(b.x), y: Math.round(b.y), t: Date.now() };
        this.msg('★ ' + p.name + ' DISCOVERED A HABITABLE WORLD: ' + b.name + '! Humanity has a new home.', '#5dff9b');
      } else {
        this.msg(p.name + ' reached the habitable world ' + b.name + ' (first found by ' + prev.by + ').', '#5dff9b');
      }
      this.emit({ type: 'discovery', to: 'all', name: b.name, by: p.name });
    }

    updateHarvest(p, dt) {
      p.harvest = null;
      let target = null;
      this.near(p.x, p.y, (ch) => {
        for (const b of ch.bodies) {
          const d = Math.hypot(b.x - p.x, b.y - p.y);
          if ((b.type === 'planet' && d < b.r + 260) ||
              (b.type === 'star' && d > b.r && d < b.r * 2.6) ||
              (b.type === 'blackhole' && d > b.r * 1.5 && d < b.r * 7)) target = b;
        }
      });
      if (!target) { p.harvestT = 0; return; }
      let st = this.bodyStock.get(target.id);
      const maxStock = 50 + 20 * C.zoneAt(target.x, target.y).tier;
      if (!st) { st = { stock: maxStock, t: this.time }; this.bodyStock.set(target.id, st); }
      st.stock = Math.min(maxStock, st.stock + (this.time - st.t) / 4); st.t = this.time;
      p.harvest = { name: target.name, type: target.type, res: target.res, stock: Math.floor(st.stock), active: p.input.use };
      if (!p.input.use) { p.harvestT = 0; return; }
      p.harvestT += dt;
      if (p.harvestT >= 0.6) {
        p.harvestT = 0;
        if (st.stock < 1) { if (rnd() < 0.3) this.floater(p, 'Deposits depleted — try later', '#ffb86b'); return; }
        const res = target.res[rnd() < 0.65 ? 0 : 1];
        const n = Math.max(1, Math.round((1 + rnd() * 2) * p.stats.yieldMult));
        const items = { [res]: n };
        const got = this.giveItems(p, items, true);
        st.stock -= Math.max(1, got);
        this.gainXp(p, got * (1 + C.RESOURCES[res].tier));
        this.emit({ type: 'beam', x: p.x, y: p.y, tx: target.x, ty: target.y, c: C.RESOURCES[res].color });
      }
    }

    respawn(p) {
      p.dead = false;
      p.hp = p.stats.maxHp; p.sh = p.stats.maxShield; p.fuel = p.stats.fuelCap;
      p.iframe = 2; p.recallT = 0; p.chargeT = 0;
      this.placeAtStation(p);
      this.emit({ type: 'warp', x: p.x, y: p.y });
    }

    // ------------------------------------------------------------- combat
    ship(id) { return this.players.get(id) || this.npcs.get(id); }
    pvpAllowed(a, b) { return !a.safe && !b.safe; }

    damage(t, amt, src, opts) {
      opts = opts || {};
      if (t.dead || amt <= 0) return;
      if (t.kind === 'p') {
        if (!opts.env) {
          if (t.iframe > 0) return;
          if (src && src.kind === 'p' && !this.pvpAllowed(t, src)) return;
          if (src && src.kind === 'n' && t.safe) return;
          amt *= 1 - t.stats.armor;
          t.lastHit = this.time;
          if (t.recallT > 0) { t.recallT = 0; this.msg('Recall interrupted!', '#ff7b7b', t.id); }
        }
      }
      if (t.sh > 0 && !opts.env) { const a = Math.min(t.sh, amt); t.sh -= a; amt -= a; }
      t.hp -= amt;
      if (src && src.kind === 'p') t.lastDamager = src.id;
      if (t.hp <= 0) this.kill(t, src, opts.cause);
    }

    kill(t, src, cause) {
      if (t.dead) return;
      if (t.kind === 'p') {
        t.dead = true; t.respawnAt = this.time + 4; t.deaths++;
        t.recallT = 0; t.chargeT = 0; t.hp = 0;
        this.emit({ type: 'boom', x: t.x, y: t.y, size: 50 });
        if (cargoTotal(t.cargo) > 0) this.spawnLoot(t.x, t.y, t.cargo, 'crate', 150);
        t.cargo = {};
        const killer = src && src.kind === 'p' ? this.players.get(src.id) : null;
        if (killer && killer !== t) {
          killer.kills++;
          this.gainXp(killer, 60 + t.level * 15);
          this.msg(killer.name + ' destroyed ' + t.name + ' in combat!', '#ff8a8a');
        } else {
          const by = src && src.kind === 'n' && src.def ? 'was destroyed by a ' + src.def.name : 'was destroyed';
          this.msg(t.name + ' ' + (cause || by) + '.', '#ff8a8a');
        }
        this.msg('Ship destroyed — cargo lost, upgrades kept. Respawning at the Ark...', '#ffb86b', t.id);
      } else {
        t.dead = true;
        this.npcs.delete(t.id);
        this.emit({ type: 'boom', x: t.x, y: t.y, size: t.r * 2 });
        this.spawnLoot(t.x, t.y, W.rollLoot(rnd, t.tier, t.def.loot), 'crate', 60);
        const killer = this.players.get(t.lastDamager);
        if (killer) {
          killer.npcKills++;
          const xp = t.def.xp * (1 + 0.3 * t.tier);
          this.gainXp(killer, xp);
          this.floater(killer, '+' + Math.round(xp) + ' XP', '#ffe066');
        }
      }
    }

    firePlayer(p) {
      const s = p.stats;
      p.fireCd = 1 / s.fireRate;
      const ca = Math.cos(p.a), sa = Math.sin(p.a);
      const n = s.guns;
      for (let i = 0; i < n; i++) {
        const off = (i - (n - 1) / 2) * 9;
        const spread = (i - (n - 1) / 2) * 0.025;
        const bc = Math.cos(p.a + spread), bs = Math.sin(p.a + spread);
        this.bullets.push({
          x: p.x + ca * 22 - sa * off, y: p.y + sa * 22 + ca * off,
          vx: bc * s.bulletSpeed + p.vx * 0.3, vy: bs * s.bulletSpeed + p.vy * 0.3,
          dmg: s.dmg, life: 0.85, owner: p.id, ok: 'p', k: 0, lv: p.comp.weapons, mine: s.mineMult,
        });
      }
    }
    findTarget(p, ax, ay) {
      let best = null, bd = 650 * 650;
      for (const n of this.npcs.values()) { const dd = d2(n.x, n.y, ax, ay); if (dd < bd) { bd = dd; best = n; } }
      for (const q of this.players.values()) {
        if (q === p || q.dead || !this.pvpAllowed(p, q)) continue;
        const dd = d2(q.x, q.y, ax, ay); if (dd < bd) { bd = dd; best = q; }
      }
      return best;
    }
    fireMissiles(p) {
      const s = p.stats;
      p.missileCd = s.missileCd;
      const tgt = this.findTarget(p, p.input.ax, p.input.ay);
      for (let i = 0; i < s.missileCount; i++) {
        const a = p.a + (i - (s.missileCount - 1) / 2) * 0.35;
        this.bullets.push({ x: p.x, y: p.y, vx: Math.cos(a) * 420 + p.vx * 0.5, vy: Math.sin(a) * 420 + p.vy * 0.5, dmg: s.missileDmg, life: 3, owner: p.id, ok: 'p', k: 2, tgt: tgt ? tgt.id : null, mine: 2 });
      }
      this.emit({ type: 'launch', x: p.x, y: p.y });
    }
    fireNpc(n, ang) {
      const d = n.def;
      n.fireCd = 1 / d.rate * (0.8 + rnd() * 0.4);
      const cnt = d.spread || 1;
      const life = (d.range / d.bs) * 1.15;
      for (let i = 0; i < cnt; i++) {
        const a = ang + (i - (cnt - 1) / 2) * 0.13;
        this.bullets.push({ x: n.x + Math.cos(a) * n.r, y: n.y + Math.sin(a) * n.r, vx: Math.cos(a) * d.bs, vy: Math.sin(a) * d.bs, dmg: n.dmg, life, owner: n.id, ok: 'n', k: 1 });
      }
      if (d.missiles && (n.shots = (n.shots || 0) + 1) % 3 === 0 && n.tgt) {
        this.bullets.push({ x: n.x, y: n.y, vx: Math.cos(ang) * 300, vy: Math.sin(ang) * 300, dmg: n.dmg * 1.5, life: 3.5, owner: n.id, ok: 'n', k: 3, tgt: n.tgt });
      }
    }

    updateBullets(dt) {
      const out = [];
      for (const b of this.bullets) {
        b.life -= dt;
        if (b.life <= 0) continue;
        if (b.tgt != null) {
          const t = this.ship(b.tgt);
          if (t && !t.dead) {
            const want = Math.atan2(t.y - b.y, t.x - b.x);
            const cur = Math.atan2(b.vy, b.vx);
            let da = want - cur;
            while (da > Math.PI) da -= TAU;
            while (da < -Math.PI) da += TAU;
            const turn = Math.max(-4 * dt, Math.min(4 * dt, da));
            const sp = Math.min(b.k === 2 ? 900 : 520, Math.hypot(b.vx, b.vy) + 700 * dt);
            b.vx = Math.cos(cur + turn) * sp; b.vy = Math.sin(cur + turn) * sp;
          }
        }
        b.x += b.vx * dt; b.y += b.vy * dt;
        if (this.bulletHit(b)) continue;
        out.push(b);
      }
      this.bullets = out;
    }
    bulletSrc(b) { return this.ship(b.owner) || { kind: b.ok, id: b.owner }; }
    bulletHit(b) {
      const missile = b.k === 2 || b.k === 3;
      if (b.ok === 'p') {
        for (const n of this.npcs.values()) {
          const rr = n.r + (missile ? 10 : 4);
          if (d2(b.x, b.y, n.x, n.y) < rr * rr) { this.hitShip(n, b); return true; }
        }
        for (const q of this.players.values()) {
          if (q.id === b.owner || q.dead) continue;
          if (d2(b.x, b.y, q.x, q.y) < q.r * q.r) {
            const src = this.bulletSrc(b);
            if (src.kind === 'p' && src.safe !== undefined && !this.pvpAllowed(q, src)) continue;
            this.hitShip(q, b); return true;
          }
        }
      } else {
        for (const q of this.players.values()) {
          if (q.dead) continue;
          const rr = q.r + (missile ? 8 : 2);
          if (d2(b.x, b.y, q.x, q.y) < rr * rr) {
            if (q.safe) return true;
            this.hitShip(q, b); return true;
          }
        }
      }
      const ch = this.chunkAt(b.x, b.y);
      for (const a of ch.asteroids) {
        if (d2(b.x, b.y, a.x, a.y) < a.r * a.r * 0.8 && this.astAlive(a)) { this.hitAsteroid(a, b); return true; }
      }
      for (const body of ch.bodies) {
        if (body.type !== 'blackhole' && d2(b.x, b.y, body.x, body.y) < body.r * body.r) return true;
      }
      return false;
    }
    hitShip(t, b) {
      this.emit({ type: 'hit', x: b.x, y: b.y, c: b.ok === 'p' ? '#9fe8ff' : '#ff8a5a', sh: t.sh > 0 ? 1 : 0 });
      if (b.k === 2 || b.k === 3) this.emit({ type: 'boom', x: b.x, y: b.y, size: 16 });
      this.damage(t, b.dmg, this.bulletSrc(b));
    }
    hitAsteroid(a, b) {
      let st = this.ast.get(a.id);
      if (!st) { st = { hp: a.hp, dead: false, until: 0 }; this.ast.set(a.id, st); }
      st.hp -= b.dmg * (b.ok === 'p' ? (b.mine || 1) : 0.3);
      this.emit({ type: 'hit', x: b.x, y: b.y, c: C.RESOURCES[a.res].color, rock: 1 });
      if (st.hp > 0) return;
      st.dead = true; st.until = this.time + 120;
      this.emit({ type: 'boom', x: a.x, y: a.y, size: a.r, rock: 1, c: C.RESOURCES[a.res].color });
      if (b.ok !== 'p') return;
      const owner = this.players.get(b.owner);
      const amt = Math.max(1, Math.round((a.r / 5) * (owner ? owner.stats.yieldMult : 1)));
      const pieces = Math.min(4, 1 + ((amt / 6) | 0));
      let left = amt;
      for (let i = 0; i < pieces; i++) {
        const n = i === pieces - 1 ? left : Math.ceil(amt / pieces);
        left -= n;
        if (n <= 0) break;
        const ang = rnd() * TAU, sp = 60 + rnd() * 120;
        this.spawnLoot(a.x, a.y, { [a.res]: n }, 'ore', 50, Math.cos(ang) * sp, Math.sin(ang) * sp);
      }
      if (owner) this.gainXp(owner, amt * (1 + C.RESOURCES[a.res].tier));
    }

    // --------------------------------------------------------------- loot
    spawnLoot(x, y, items, kind, life, vx, vy) {
      const id = this.uid();
      this.loot.set(id, { id, x, y, vx: vx || 0, vy: vy || 0, items: Object.assign({}, items), kind, life, born: this.time });
      return id;
    }
    updateLoot(dt) {
      for (const l of this.loot.values()) {
        l.life -= dt;
        if (l.life <= 0 || !Object.keys(l.items).length) { this.loot.delete(l.id); continue; }
        const k = Math.exp(-2 * dt);
        l.vx *= k; l.vy *= k;
        l.x += l.vx * dt; l.y += l.vy * dt;
        if (this.time - l.born < 0.5) continue;
        let best = null, bd = 280 * 280;
        for (const p of this.players.values()) {
          if (p.dead || (l.dropper === p.id && this.time < l.dropT)) continue;
          const dd = d2(p.x, p.y, l.x, l.y);
          if (dd < bd && this.canTake(p, l.items)) { bd = dd; best = p; }
        }
        if (!best) continue;
        const d = Math.sqrt(bd) || 1;
        const sp = 650 * (1 - d / 280) + 160;
        l.x += ((best.x - l.x) / d) * sp * dt; l.y += ((best.y - l.y) / d) * sp * dt;
        if (d < best.r + 14) {
          this.giveItems(best, l.items);
          if (!Object.keys(l.items).length) this.loot.delete(l.id);
          else { l.vx = (l.x - best.x) * 2; l.vy = (l.y - best.y) * 2; } // leftovers bounce off instead of sticking
        }
      }
    }

    // ---------------------------------------------------------------- NPCs
    spawnNpc(type, x, y, tier) {
      const d = C.NPCS[type];
      const over = Math.max(0, tier - d.base);
      const n = {
        id: 'n' + this.uid(), kind: 'n', type, def: d, x, y, vx: 0, vy: 0, a: rnd() * TAU,
        hp: d.hp * (1 + 0.6 * over), maxHp: d.hp * (1 + 0.6 * over), sh: 0,
        dmg: d.dmg * (1 + 0.35 * over), speed: d.speed, r: d.r, tier,
        fireCd: 1 + rnd(), orbit: rnd() < 0.5 ? -1 : 1, homeX: x, homeY: y, retarget: 0, tgt: null, lastDamager: null,
      };
      this.npcs.set(n.id, n);
      return n;
    }
    updateNpc(n, dt) {
      const d = n.def;
      n.fireCd -= dt;
      const aggro = 1300 + 150 * n.tier;
      if (this.time > n.retarget) {
        n.retarget = this.time + 0.7;
        let best = null, bd = aggro * aggro;
        for (const p of this.players.values()) {
          if (p.dead || p.safe) continue;
          const dd = d2(p.x, p.y, n.x, n.y);
          if (dd < bd) { bd = dd; best = p; }
        }
        n.tgt = best ? best.id : null;
      }
      const t = n.tgt != null ? this.players.get(n.tgt) : null;
      let mx = 0, my = 0;
      if (t && !t.dead && !t.safe) {
        const dx = t.x - n.x, dy = t.y - n.y, dd = Math.hypot(dx, dy) || 1;
        const ux = dx / dd, uy = dy / dd;
        const want = d.melee ? 0 : d.range * 0.55;
        const fwd = dd > want + 80 ? 1 : dd < want - 80 ? -0.6 : 0;
        mx = ux * fwd - uy * n.orbit * 0.7; my = uy * fwd + ux * n.orbit * 0.7;
        if (d.melee) {
          n.a = Math.atan2(dy, dx);
          if (dd < n.r + t.r + 6 && n.fireCd <= 0) {
            n.fireCd = 0.9;
            this.emit({ type: 'hit', x: t.x, y: t.y, c: d.color });
            this.damage(t, n.dmg, n);
            n.vx = -ux * 450; n.vy = -uy * 450;
          }
        } else {
          const tt = dd / d.bs;
          const aim = Math.atan2(t.y + t.vy * tt - n.y, t.x + t.vx * tt - n.x) + (rnd() - 0.5) * 0.1;
          n.a = aim;
          if (dd < d.range && n.fireCd <= 0) this.fireNpc(n, aim);
        }
      } else if (!d.static) {
        const hx = n.homeX - n.x, hy = n.homeY - n.y, hd = Math.hypot(hx, hy);
        if (hd > 300) { mx = (hx / hd) * 0.4; my = (hy / hd) * 0.4; }
        if (mx || my) n.a = Math.atan2(my, mx);
      } else {
        n.a += dt * 0.5;
      }
      const r = Math.hypot(n.x, n.y) || 1;
      if (r < C.SAFE_R + 250) { mx += (n.x / r) * 2; my += (n.y / r) * 2; }
      if (!d.static) {
        this.moveShip(n, mx, my, dt, n.speed, n.speed * 2.2, 1.2);
        this.collideWorld(n);
      }
    }
    spawnNpcs() {
      if (this.npcs.size < 400) {
        for (const p of this.players.values()) {
          if (p.dead || p.tier < 1) continue;
          let cnt = 0;
          for (const n of this.npcs.values()) if (!n.def.static && d2(n.x, n.y, p.x, p.y) < 2800 * 2800) cnt++;
          const cap = 1 + p.tier + (p.tier >= 3 ? 1 : 0);
          if (cnt >= cap || rnd() > 0.55) continue;
          const a = rnd() * TAU, dist = 1700 + rnd() * 700;
          const x = p.x + Math.cos(a) * dist, y = p.y + Math.sin(a) * dist;
          const tier = C.zoneAt(x, y).tier;
          if (tier < 1) continue;
          const list = C.TIER_NPCS[tier];
          const type = list[(rnd() * list.length) | 0];
          const pack = type === 'swarmer' ? 2 + ((rnd() * 2) | 0) : 1;
          for (let i = 0; i < pack; i++) this.spawnNpc(type, x + (rnd() - 0.5) * 120, y + (rnd() - 0.5) * 120, tier);
        }
      }
      for (const n of this.npcs.values()) {
        let close = false;
        for (const p of this.players.values()) if (d2(p.x, p.y, n.x, n.y) < 5000 * 5000) { close = true; break; }
        if (!close) this.npcs.delete(n.id);
      }
    }

    // Ruins & wrecks wake up when a player gets close: loot caches + guardians.
    checkSites() {
      for (const p of this.players.values()) {
        if (p.dead) continue;
        this.near(p.x, p.y, (ch) => {
          for (const s of ch.sites) {
            if (d2(p.x, p.y, s.x, s.y) > 750 * 750) continue;
            const st = this.sites.get(s.id);
            if (st && this.time < st.until) continue;
            this.sites.set(s.id, { until: this.time + 360 });
            if (s.type === 'ruin') {
              const caches = 1 + s.size;
              for (let i = 0; i < caches; i++) {
                const a = rnd() * TAU, r = 40 + rnd() * 110;
                this.spawnLoot(s.x + Math.cos(a) * r, s.y + Math.sin(a) * r, W.rollLoot(rnd, Math.min(5, s.tier + 1), 6 + s.tier * 3), 'cache', 360);
              }
              const guards = 1 + Math.floor(s.tier / 2) + (s.size > 1 ? 1 : 0);
              for (let i = 0; i < guards; i++) {
                const a = (i / guards) * TAU;
                this.spawnNpc('sentinel', s.x + Math.cos(a) * 230, s.y + Math.sin(a) * 230, s.tier);
              }
              this.gainXp(p, 60 * s.tier);
              this.msg('Ancient ruins detected! Sentinels are waking up — grab the caches.', '#ffd34f', p.id);
            } else {
              this.spawnLoot(s.x, s.y, W.rollLoot(rnd, s.tier, 5 + s.tier * 2), 'cache', 360);
              this.gainXp(p, 30 * s.tier);
              this.msg('Derelict wreck found — salvage cache exposed.', '#ffd34f', p.id);
            }
          }
        });
      }
    }

    // ------------------------------------------------------------ snapshot
    snapshotFor(id) {
      const p = this.players.get(id);
      if (!p) return null;
      const s = p.stats;
      const radar = Math.max(VIEW, s.radar), r2 = radar * radar, v2 = VIEW * VIEW;
      const ships = [];
      for (const q of this.players.values()) {
        if (q.dead || d2(q.x, q.y, p.x, p.y) > r2) continue;
        ships.push({ id: q.id, p: 1, n: q.name, x: Math.round(q.x), y: Math.round(q.y), vx: Math.round(q.vx), vy: Math.round(q.vy), a: +q.a.toFixed(3), hp: Math.round(q.hp), mh: q.stats.maxHp, sh: Math.round(q.sh), ms: q.stats.maxShield, c: q.comp, lv: q.level, cls: q.cls, b: q.boosting ? 1 : 0, ch: q.chargeT > 0 ? 1 : 0, rc: q.recallT > 0 ? 1 : 0, s: q.safe ? 1 : 0, f: q.iframe > 0 ? 1 : 0 });
      }
      for (const n of this.npcs.values()) {
        if (d2(n.x, n.y, p.x, p.y) > r2) continue;
        ships.push({ id: n.id, t: n.type, x: Math.round(n.x), y: Math.round(n.y), vx: Math.round(n.vx), vy: Math.round(n.vy), a: +n.a.toFixed(3), hp: Math.round(n.hp), mh: Math.round(n.maxHp), tier: n.tier });
      }
      const bullets = [];
      for (const b of this.bullets) if (d2(b.x, b.y, p.x, p.y) < v2) bullets.push([Math.round(b.x), Math.round(b.y), Math.round(b.vx), Math.round(b.vy), b.k, b.lv | 0]);
      const loot = [];
      for (const l of this.loot.values()) {
        if (d2(l.x, l.y, p.x, p.y) > v2) continue;
        const first = Object.keys(l.items)[0];
        loot.push([l.id, Math.round(l.x), Math.round(l.y), l.kind, first]);
      }
      const ast = [], sites = [];
      const cx = Math.floor(p.x / CHUNK), cy = Math.floor(p.y / CHUNK);
      for (let dx = -2; dx <= 2; dx++) for (let dy = -2; dy <= 2; dy++) {
        const ch = this.chunk(cx + dx, cy + dy);
        for (const a of ch.asteroids) {
          const st = this.ast.get(a.id);
          if (st) { if (st.dead && this.time >= st.until) this.ast.delete(a.id); else ast.push([a.id, Math.round(st.hp), st.dead ? 1 : 0]); }
        }
        for (const site of ch.sites) { const st = this.sites.get(site.id); if (st && this.time < st.until) sites.push(site.id); }
      }
      return {
        t: this.time,
        you: {
          id: p.id, name: p.name, x: p.x, y: p.y, vx: p.vx, vy: p.vy, a: p.a,
          hp: p.hp, sh: p.sh, fuel: p.fuel, cargo: p.cargo, vault: p.vault, comp: p.comp, stats: s, cls: p.cls,
          xp: p.xp, xpNext: C.xpForLevel(p.level), level: p.level, kills: p.kills, npcKills: p.npcKills, deaths: p.deaths,
          docked: p.docked, dead: p.dead, respawnIn: p.dead ? Math.max(0, p.respawnAt - this.time) : 0,
          warn: p.warn, harvest: p.harvest, recallT: p.recallT, chargeT: p.chargeT,
          cds: { dash: Math.max(0, p.dashCd), missile: Math.max(0, p.missileCd), recall: Math.max(0, p.recallCd), jump: Math.max(0, p.jumpCd) },
          tier: p.tier, safe: p.safe, inCombat: this.time - p.lastHit < 6, found: p.found, maxTier: p.maxTier,
          boosting: p.boosting, iframe: p.iframe > 0, ignore: p.ignore,
        },
        ships, bullets, loot, ast, sites,
        disc: this.discoveries,
      };
    }
  }

  Sim.cargoTotal = cargoTotal;
  if (isNode) module.exports = Sim;
  else g.ExoSim = Sim;
})(typeof globalThis !== 'undefined' ? globalThis : this);
