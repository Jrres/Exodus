// EXODUS — canvas renderer. Everything is drawn procedurally (no art assets yet),
// and ships visibly evolve as components are upgraded.
(function (g) {
  'use strict';
  const C = g.ExoConfig, W = g.ExoWorld;
  const TAU = Math.PI * 2;

  const R = {
    cam: { x: 0, y: 0, zoom: 0.8 },
    particles: [],
    floaters: [],
    shake: 0,
    chunkCache: new Map(),
    seed: 0,
  };

  R.chunk = function (cx, cy) {
    const k = cx + ',' + cy;
    let c = R.chunkCache.get(k);
    if (!c) {
      c = W.genChunk(R.seed, cx, cy);
      R.chunkCache.set(k, c);
      if (R.chunkCache.size > 3000) { const it = R.chunkCache.keys(); for (let i = 0; i < 800; i++) R.chunkCache.delete(it.next().value); }
    }
    return c;
  };

  // ---------------------------------------------------------------- helpers
  function hexA(hex, a) {
    const n = parseInt(hex.slice(1), 16);
    return 'rgba(' + ((n >> 16) & 255) + ',' + ((n >> 8) & 255) + ',' + (n & 255) + ',' + a + ')';
  }
  function mix(h1, h2, t) {
    const a = parseInt(h1.slice(1), 16), b = parseInt(h2.slice(1), 16);
    const r = Math.round(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t);
    const gg = Math.round(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t);
    const bb = Math.round((a & 255) * (1 - t) + (b & 255) * t);
    return '#' + ((1 << 24) | (r << 16) | (gg << 8) | bb).toString(16).slice(1);
  }
  R.hexA = hexA;
  function accentFor(cls) {
    return cls < 6 ? '#ffb347' : cls < 14 ? '#4fd1ff' : cls < 24 ? '#7dff9b' : cls < 34 ? '#c77dff' : '#ff4fd8';
  }
  R.accentFor = accentFor;

  // --------------------------------------------------------------- particles
  R.spawn = function (x, y, n, color, speed, life, size, drag) {
    for (let i = 0; i < n; i++) {
      const a = Math.random() * TAU, s = speed * (0.3 + Math.random() * 0.7);
      R.particles.push({ x, y, vx: Math.cos(a) * s, vy: Math.sin(a) * s, life: life * (0.5 + Math.random() * 0.5), max: life, color, size: size * (0.6 + Math.random() * 0.8), drag: drag || 2 });
    }
    if (R.particles.length > 2500) R.particles.splice(0, R.particles.length - 2500);
  };
  R.event = function (ev, youId) {
    switch (ev.type) {
      case 'boom':
        R.spawn(ev.x, ev.y, Math.min(60, 10 + ev.size), ev.rock ? ev.c : '#ffb04a', 60 + ev.size * 4, 0.9, 3 + ev.size / 12);
        R.spawn(ev.x, ev.y, Math.min(30, 5 + ev.size / 2), '#ffffff', 40 + ev.size * 2, 0.5, 2);
        if (!ev.rock) R.particles.push({ x: ev.x, y: ev.y, vx: 0, vy: 0, life: 0.45, max: 0.45, color: '#ffd28a', size: ev.size * 1.6, ring: true, drag: 0 });
        R.shake = Math.max(R.shake, Math.min(14, ev.size / 4));
        break;
      case 'hit': R.spawn(ev.x, ev.y, ev.rock ? 4 : 6, ev.c || '#fff', 180, 0.3, 2); break;
      case 'warp':
        R.particles.push({ x: ev.x, y: ev.y, vx: 0, vy: 0, life: 0.7, max: 0.7, color: '#c08cff', size: 160, ring: true, drag: 0 });
        R.spawn(ev.x, ev.y, 40, '#c08cff', 500, 0.7, 3);
        break;
      case 'dash': R.spawn(ev.x, ev.y, 14, '#9fe8ff', 160, 0.4, 2.5); break;
      case 'levelup': case 'upgrade':
        R.particles.push({ x: ev.x, y: ev.y, vx: 0, vy: 0, life: 0.9, max: 0.9, color: '#ffe066', size: 120, ring: true, drag: 0 });
        R.spawn(ev.x, ev.y, 30, '#ffe066', 220, 0.9, 2.5);
        break;
      case 'beam':
        R.particles.push({ x: ev.x, y: ev.y, tx: ev.tx, ty: ev.ty, life: 0.35, max: 0.35, color: ev.c, beam: true, vx: 0, vy: 0, size: 3, drag: 0 });
        break;
      case 'float':
        R.floaters.push({ x: ev.x + (Math.random() - 0.5) * 30, y: ev.y, text: ev.text, color: ev.color, life: 1.6 });
        if (R.floaters.length > 40) R.floaters.shift();
        break;
    }
  };

  // ---------------------------------------------------------------- background
  function drawBackground(ctx, w, h, you) {
    const r = Math.hypot(R.cam.x, R.cam.y);
    const z = C.zoneForRadius(r);
    const zi = C.ZONES.indexOf(z);
    const next = C.ZONES[Math.min(zi + 1, C.ZONES.length - 1)];
    const edge = z.r1 === Infinity ? 0 : Math.max(0, 1 - (z.r1 - r) / 1500);
    const bg = mix(z.bg, next.bg, edge), neb = mix(z.neb, next.neb, edge);
    ctx.fillStyle = bg;
    ctx.fillRect(0, 0, w, h);

    // nebula clouds (slow parallax)
    const nd = 0.15, tile = 2600;
    const ncx = R.cam.x * nd, ncy = R.cam.y * nd;
    const tx0 = Math.floor((ncx - w) / tile), tx1 = Math.floor((ncx + w) / tile);
    const ty0 = Math.floor((ncy - h) / tile), ty1 = Math.floor((ncy + h) / tile);
    for (let tx = tx0; tx <= tx1; tx++) for (let ty = ty0; ty <= ty1; ty++) {
      const rng = W.rngFrom(W.hash3(R.seed + 7, tx, ty));
      for (let i = 0; i < 2; i++) {
        const x = (tx + rng()) * tile - ncx + w / 2, y = (ty + rng()) * tile - ncy + h / 2, rad = 500 + rng() * 900;
        const gr = ctx.createRadialGradient(x, y, 0, x, y, rad);
        gr.addColorStop(0, hexA(neb, 0.22 + rng() * 0.12));
        gr.addColorStop(1, hexA(neb, 0));
        ctx.fillStyle = gr;
        ctx.fillRect(x - rad, y - rad, rad * 2, rad * 2);
      }
    }
    // star layers
    const layers = [[0.05, 0.5, 0.5], [0.15, 0.9, 0.7], [0.35, 1.4, 0.9]];
    for (let li = 0; li < layers.length; li++) {
      const [d, sz, al] = layers[li];
      const t = 420;
      const ox = R.cam.x * d, oy = R.cam.y * d;
      const x0 = Math.floor((ox - w / 2) / t), x1 = Math.floor((ox + w / 2) / t);
      const y0 = Math.floor((oy - h / 2) / t), y1 = Math.floor((oy + h / 2) / t);
      for (let tx = x0; tx <= x1; tx++) for (let ty = y0; ty <= y1; ty++) {
        const rng = W.rngFrom(W.hash3(R.seed + li * 31, tx, ty));
        for (let i = 0; i < 9; i++) {
          const x = (tx + rng()) * t - ox + w / 2, y = (ty + rng()) * t - oy + h / 2;
          const b = rng();
          ctx.fillStyle = b > 0.93 ? 'rgba(170,210,255,' + al + ')' : b > 0.86 ? 'rgba(255,220,180,' + al + ')' : 'rgba(255,255,255,' + al * (0.4 + b * 0.6) + ')';
          const s = sz * (0.5 + rng());
          ctx.fillRect(x, y, s, s);
        }
      }
    }
  }

  // --------------------------------------------------------------- world bits
  function drawZoneRings(ctx) {
    const r = Math.hypot(R.cam.x, R.cam.y);
    const span = 2000 / R.cam.zoom;
    for (const z of C.ZONES) {
      if (z.r1 === Infinity || Math.abs(r - z.r1) > span) continue;
      ctx.save();
      ctx.setLineDash([30, 30]);
      ctx.lineWidth = 3 / R.cam.zoom;
      ctx.strokeStyle = z.safe ? 'rgba(80,220,255,0.55)' : 'rgba(255,120,120,0.35)';
      ctx.beginPath();
      ctx.arc(0, 0, z.r1, 0, TAU);
      ctx.stroke();
      ctx.setLineDash([]);
      const a = Math.atan2(R.cam.y, R.cam.x);
      ctx.translate(Math.cos(a) * z.r1, Math.sin(a) * z.r1);
      ctx.rotate(a + Math.PI / 2);
      ctx.fillStyle = z.safe ? 'rgba(120,230,255,0.8)' : 'rgba(255,150,150,0.7)';
      ctx.font = 'bold ' + Math.round(16 / R.cam.zoom) + 'px monospace';
      ctx.textAlign = 'center';
      const next = C.ZONES[C.ZONES.indexOf(z) + 1];
      ctx.fillText(z.safe ? '▲ SAFE ZONE  ·  ▼ PvP ENABLED — ' + next.name.toUpperCase() : '▼ ' + next.name.toUpperCase() + ' (' + next.sub + ')', 0, -10 / R.cam.zoom);
      ctx.restore();
    }
  }

  function drawStation(ctx, t) {
    const S = C.STATION;
    ctx.save();
    ctx.translate(S.x, S.y);
    const gl = ctx.createRadialGradient(0, 0, 0, 0, 0, S.dockR);
    gl.addColorStop(0, 'rgba(80,200,255,0.18)');
    gl.addColorStop(1, 'rgba(80,200,255,0)');
    ctx.fillStyle = gl;
    ctx.beginPath(); ctx.arc(0, 0, S.dockR, 0, TAU); ctx.fill();
    ctx.setLineDash([8, 14]);
    ctx.strokeStyle = 'rgba(120,220,255,0.35)';
    ctx.lineWidth = 2;
    ctx.beginPath(); ctx.arc(0, 0, S.dockR, 0, TAU); ctx.stroke();
    ctx.setLineDash([]);
    ctx.rotate(t * 0.08);
    ctx.strokeStyle = '#5a6a80'; ctx.lineWidth = 16;
    ctx.beginPath(); ctx.arc(0, 0, S.r, 0, TAU); ctx.stroke();
    ctx.strokeStyle = '#9fb4cc'; ctx.lineWidth = 3;
    ctx.beginPath(); ctx.arc(0, 0, S.r + 8, 0, TAU); ctx.stroke();
    for (let i = 0; i < 6; i++) {
      ctx.rotate(TAU / 6);
      ctx.fillStyle = '#3c4858'; ctx.fillRect(20, -5, S.r - 20, 10);
      ctx.fillStyle = '#7f93ab'; ctx.fillRect(S.r - 18, -16, 36, 32);
      ctx.fillStyle = (Math.floor(t * 2 + i) % 2) ? '#7dff9b' : '#2a6a3a';
      ctx.beginPath(); ctx.arc(S.r + 22, 0, 4, 0, TAU); ctx.fill();
    }
    ctx.rotate(-t * 0.2);
    ctx.fillStyle = '#2c3646';
    ctx.beginPath(); ctx.arc(0, 0, 52, 0, TAU); ctx.fill();
    ctx.strokeStyle = '#8fe3ff'; ctx.lineWidth = 3;
    ctx.beginPath(); ctx.arc(0, 0, 52, 0, TAU); ctx.stroke();
    ctx.fillStyle = '#8fe3ff';
    ctx.font = 'bold 18px monospace'; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
    ctx.rotate(t * 0.12);
    ctx.fillText('ARK', 0, 0);
    ctx.restore();
    ctx.fillStyle = 'rgba(143,227,255,0.8)';
    ctx.font = '14px monospace'; ctx.textAlign = 'center';
    ctx.fillText('THE ARK — dock here to bank cargo & upgrade', S.x, S.y + S.dockR + 22);
  }

  function drawBody(ctx, b, t) {
    if (b.type === 'star') {
      const gl = ctx.createRadialGradient(b.x, b.y, b.r * 0.6, b.x, b.y, b.r * 3);
      gl.addColorStop(0, hexA(b.color, 0.55));
      gl.addColorStop(0.35, hexA(b.color, 0.15));
      gl.addColorStop(1, hexA(b.color, 0));
      ctx.fillStyle = gl;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r * 3, 0, TAU); ctx.fill();
      const core = ctx.createRadialGradient(b.x, b.y, 0, b.x, b.y, b.r);
      core.addColorStop(0, '#ffffff');
      core.addColorStop(0.7, b.color);
      core.addColorStop(1, hexA(b.color, 0.9));
      ctx.fillStyle = core;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r * (1 + Math.sin(t * 3) * 0.01), 0, TAU); ctx.fill();
      ctx.setLineDash([12, 18]);
      ctx.strokeStyle = 'rgba(255,200,120,0.25)'; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r * 2.6, 0, TAU); ctx.stroke();
      ctx.setLineDash([]);
    } else if (b.type === 'blackhole') {
      const pullG = ctx.createRadialGradient(b.x, b.y, b.r, b.x, b.y, b.pull);
      pullG.addColorStop(0, 'rgba(120,60,255,0.18)');
      pullG.addColorStop(1, 'rgba(120,60,255,0)');
      ctx.fillStyle = pullG;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.pull, 0, TAU); ctx.fill();
      ctx.save();
      ctx.translate(b.x, b.y);
      for (let i = 0; i < 5; i++) {
        ctx.rotate(t * (0.4 + i * 0.15));
        ctx.strokeStyle = i % 2 ? 'rgba(255,170,90,0.5)' : 'rgba(170,110,255,0.55)';
        ctx.lineWidth = 10 - i;
        ctx.beginPath(); ctx.ellipse(0, 0, b.r * (2.2 + i * 0.6), b.r * (1.2 + i * 0.35), 0, 0, TAU * 0.8); ctx.stroke();
      }
      ctx.restore();
      ctx.fillStyle = '#000';
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r, 0, TAU); ctx.fill();
      ctx.strokeStyle = 'rgba(255,255,255,0.8)'; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r + 2, 0, TAU); ctx.stroke();
    } else {
      if (b.habitable) {
        const gl = ctx.createRadialGradient(b.x, b.y, b.r, b.x, b.y, b.r * 2.2);
        gl.addColorStop(0, 'rgba(93,255,155,' + (0.35 + Math.sin(t * 2) * 0.1) + ')');
        gl.addColorStop(1, 'rgba(93,255,155,0)');
        ctx.fillStyle = gl;
        ctx.beginPath(); ctx.arc(b.x, b.y, b.r * 2.2, 0, TAU); ctx.fill();
      }
      if (b.ring) {
        ctx.strokeStyle = hexA(b.c1, 0.35); ctx.lineWidth = b.r * 0.12;
        ctx.beginPath(); ctx.ellipse(b.x, b.y, b.r * 1.7, b.r * 0.45, -0.4, 0, TAU); ctx.stroke();
      }
      const at = ctx.createRadialGradient(b.x, b.y, b.r * 0.9, b.x, b.y, b.r * 1.15);
      at.addColorStop(0, hexA(b.c1, 0.35)); at.addColorStop(1, hexA(b.c1, 0));
      ctx.fillStyle = at;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r * 1.15, 0, TAU); ctx.fill();
      const gr = ctx.createRadialGradient(b.x - b.r * 0.4, b.y - b.r * 0.4, b.r * 0.1, b.x, b.y, b.r);
      gr.addColorStop(0, b.c1); gr.addColorStop(1, b.c2);
      ctx.fillStyle = gr;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r, 0, TAU); ctx.fill();
      // surface features
      ctx.save();
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r, 0, TAU); ctx.clip();
      const rng = W.rngFrom(b.seed || 1);
      for (let i = 0; i < 14; i++) {
        const fx = b.x + (rng() - 0.5) * b.r * 2, fy = b.y + (rng() - 0.5) * b.r * 2, fr = b.r * (0.08 + rng() * 0.25);
        ctx.fillStyle = b.habitable ? (i % 3 ? 'rgba(40,160,70,0.6)' : 'rgba(255,255,255,0.35)') : hexA(i % 2 ? b.c2 : b.c1, 0.35);
        ctx.beginPath(); ctx.ellipse(fx, fy, fr * 1.6, fr, rng() * 3, 0, TAU); ctx.fill();
      }
      ctx.fillStyle = 'rgba(0,0,0,0.35)';
      ctx.beginPath(); ctx.arc(b.x + b.r * 0.35, b.y + b.r * 0.35, b.r, 0, TAU); ctx.fill();
      ctx.restore();
      ctx.setLineDash([10, 16]);
      ctx.strokeStyle = 'rgba(255,255,255,0.12)'; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.arc(b.x, b.y, b.r + 260, 0, TAU); ctx.stroke();
      ctx.setLineDash([]);
    }
    ctx.fillStyle = b.habitable ? '#5dff9b' : 'rgba(220,230,255,0.75)';
    ctx.font = (b.habitable ? 'bold 22px' : '16px') + ' monospace';
    ctx.textAlign = 'center';
    const label = b.habitable ? '★ ' + b.name + ' — HABITABLE ★' : b.name + (b.type === 'blackhole' ? '' : ' · ' + b.res.map((r) => C.RESOURCES[r].name).join(', '));
    ctx.fillText(label, b.x, b.y + (b.type === 'blackhole' ? b.r * 2.6 : b.r) + 34);
  }

  function drawSite(ctx, s, active, t) {
    ctx.save();
    ctx.translate(s.x, s.y);
    if (s.type === 'ruin') {
      for (const [dx, dy, w, h, rot] of s.pieces) {
        ctx.save(); ctx.translate(dx, dy); ctx.rotate(rot);
        ctx.fillStyle = '#4a4436'; ctx.fillRect(-w / 2, -h / 2, w, h);
        ctx.strokeStyle = active ? '#6b5f3a' : '#ffd34f'; ctx.lineWidth = 2; ctx.strokeRect(-w / 2, -h / 2, w, h);
        ctx.fillStyle = active ? 'rgba(255,211,79,0.15)' : 'rgba(255,211,79,' + (0.4 + Math.sin(t * 3 + dx) * 0.3) + ')';
        ctx.fillRect(-w / 2 + 6, -3, w - 12, 6);
        ctx.restore();
      }
    } else {
      ctx.rotate(s.rot);
      ctx.fillStyle = '#3a3f48';
      ctx.beginPath(); ctx.moveTo(-90, -30); ctx.lineTo(60, -24); ctx.lineTo(30, 0); ctx.lineTo(70, 26); ctx.lineTo(-80, 34); ctx.closePath(); ctx.fill();
      ctx.strokeStyle = active ? '#5a5f68' : '#ffd34f'; ctx.lineWidth = 2; ctx.stroke();
      ctx.fillStyle = '#23272e'; ctx.fillRect(-60, -10, 40, 20);
    }
    ctx.restore();
    if (!active) {
      ctx.fillStyle = 'rgba(255,211,79,' + (0.6 + Math.sin(t * 4) * 0.3) + ')';
      ctx.font = 'bold 16px monospace'; ctx.textAlign = 'center';
      ctx.fillText(s.type === 'ruin' ? '◆ ANCIENT RUINS — guarded treasure ◆' : '◆ DERELICT WRECK — salvage ◆', s.x, s.y - 200);
    }
  }

  function drawAsteroid(ctx, a, st) {
    const col = C.RESOURCES[a.res].color;
    ctx.save();
    ctx.translate(a.x, a.y);
    ctx.rotate(a.rot);
    ctx.beginPath();
    const n = a.verts.length;
    for (let i = 0; i < n; i++) {
      const ang = (i / n) * TAU, rr = a.r * a.verts[i];
      if (i === 0) ctx.moveTo(Math.cos(ang) * rr, Math.sin(ang) * rr); else ctx.lineTo(Math.cos(ang) * rr, Math.sin(ang) * rr);
    }
    ctx.closePath();
    ctx.fillStyle = mix('#3b3733', col, 0.22);
    ctx.fill();
    ctx.strokeStyle = hexA(col, 0.75); ctx.lineWidth = 2; ctx.stroke();
    ctx.fillStyle = col;
    for (let i = 0; i < 4; i++) {
      const ang = a.verts[i] * 9 + i, rr = a.r * 0.45 * a.verts[(i + 2) % n];
      ctx.beginPath(); ctx.arc(Math.cos(ang) * rr, Math.sin(ang) * rr, 2 + a.r * 0.05, 0, TAU); ctx.fill();
    }
    ctx.restore();
    if (st && !st[2] && st[1] < a.hp) {
      ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(a.x - a.r, a.y - a.r - 12, a.r * 2, 5);
      ctx.fillStyle = col; ctx.fillRect(a.x - a.r, a.y - a.r - 12, a.r * 2 * Math.max(0, st[1] / a.hp), 5);
    }
  }

  // ------------------------------------------------------------------ ships
  // Procedural player ship. Every component adds visible hardware.
  R.drawPlayerShip = function (ctx, comp, cls, opts) {
    opts = opts || {};
    const c = (k) => comp[k] || 0;
    const acc = accentFor(cls);
    const s = 1 + Math.min(cls, 65) * 0.006;
    const hull = c('hull'), aero = c('aero'), thr = c('thrusters'), w = c('weapons');
    const t = opts.t || 0;
    ctx.save();
    ctx.scale(s, s);
    // engine flames
    const flameCol = thr < 2 ? '#ffa040' : thr < 4 ? '#40c8ff' : '#c060ff';
    const nEng = 1 + (thr >= 2) + (thr >= 4);
    const fl = (opts.thrust ? 1 : 0.35) * (opts.boost ? 1.8 : 1) * (14 + thr * 3) * (0.8 + Math.random() * 0.4);
    for (let i = 0; i < nEng; i++) {
      const ey = (i - (nEng - 1) / 2) * 9;
      const gr = ctx.createLinearGradient(-16, 0, -16 - fl, 0);
      gr.addColorStop(0, '#ffffff'); gr.addColorStop(0.3, flameCol); gr.addColorStop(1, hexA(flameCol, 0));
      ctx.fillStyle = gr;
      ctx.beginPath(); ctx.moveTo(-14, ey - 4); ctx.lineTo(-16 - fl, ey); ctx.lineTo(-14, ey + 4); ctx.closePath(); ctx.fill();
    }
    // hyperdrive ring
    if (c('hyperdrive')) {
      ctx.strokeStyle = hexA('#c08cff', 0.5 + Math.sin(t * 4) * 0.3 + (opts.charging ? 0.4 : 0));
      ctx.lineWidth = 2 + c('hyperdrive');
      ctx.beginPath(); ctx.ellipse(-8, 0, 6, 16 + c('hyperdrive') * 2, 0, 0, TAU); ctx.stroke();
    }
    // wings (aero frame)
    const body = mix('#8a94a0', '#eef4ff', Math.min(1, cls / 30));
    const wl = 14 + aero * 3, ws = 16 + aero * 3 + hull;
    ctx.fillStyle = mix(body, '#2a3140', 0.35);
    ctx.strokeStyle = acc; ctx.lineWidth = 1.2;
    for (const sg of [-1, 1]) {
      ctx.beginPath();
      ctx.moveTo(4, sg * 5); ctx.lineTo(-wl, sg * ws); ctx.lineTo(-wl - 4, sg * (ws - 3)); ctx.lineTo(-12, sg * 6);
      ctx.closePath(); ctx.fill(); if (aero >= 2) ctx.stroke();
      if (aero >= 3) { ctx.beginPath(); ctx.moveTo(14, sg * 4); ctx.lineTo(6, sg * (10 + aero)); ctx.lineTo(2, sg * 5); ctx.closePath(); ctx.fill(); ctx.stroke(); }
      if (aero >= 5) { ctx.beginPath(); ctx.moveTo(-6, sg * (ws - 2)); ctx.lineTo(-wl - 10, sg * (ws + 8)); ctx.lineTo(-wl, sg * (ws - 1)); ctx.closePath(); ctx.fill(); ctx.stroke(); }
      if (c('missiles')) { ctx.fillStyle = '#5a6270'; ctx.fillRect(-8, sg * (ws * 0.55) - 3, 12, 6); ctx.fillStyle = '#ff6a5a'; ctx.fillRect(3, sg * (ws * 0.55) - 2, 2 + c('missiles'), 4); ctx.fillStyle = mix(body, '#2a3140', 0.35); }
    }
    // engine pods
    for (let i = 0; i < nEng; i++) {
      const ey = (i - (nEng - 1) / 2) * 9;
      ctx.fillStyle = '#4a5260'; ctx.fillRect(-16, ey - 4, 10, 8);
      ctx.fillStyle = flameCol; ctx.fillRect(-17, ey - 2.5, 2, 5);
    }
    // gun barrels
    const guns = 1 + (w >= 2) + (w >= 4) + (w >= 6);
    ctx.fillStyle = w >= 4 ? acc : '#9aa4b0';
    for (let i = 0; i < guns; i++) {
      const gy = (i - (guns - 1) / 2) * 7;
      ctx.fillRect(10, gy - 1.2, 14 + w * 1.5, 2.4);
    }
    // main hull
    const nose = 22 + hull * 2, hw = 7 + hull * 1.2;
    ctx.fillStyle = body;
    ctx.beginPath();
    ctx.moveTo(nose, 0); ctx.lineTo(4, -hw); ctx.lineTo(-16, -hw * 0.8); ctx.lineTo(-18, 0); ctx.lineTo(-16, hw * 0.8); ctx.lineTo(4, hw);
    ctx.closePath(); ctx.fill();
    ctx.strokeStyle = hull >= 3 ? acc : 'rgba(0,0,0,0.4)'; ctx.lineWidth = 1.5; ctx.stroke();
    if (hull >= 2) {
      ctx.strokeStyle = 'rgba(0,0,0,0.35)'; ctx.lineWidth = 1;
      for (let i = 1; i <= Math.min(4, hull); i++) { ctx.beginPath(); ctx.moveTo(-14 + i * 6, -hw * 0.8); ctx.lineTo(-14 + i * 6, hw * 0.8); ctx.stroke(); }
    }
    // accent stripe & cockpit
    ctx.fillStyle = acc;
    ctx.fillRect(-12, -1, nose * 0.6, 2);
    const cg = ctx.createLinearGradient(0, -4, 12, 4);
    cg.addColorStop(0, '#bff4ff'); cg.addColorStop(1, '#2a6c9a');
    ctx.fillStyle = cg;
    ctx.beginPath(); ctx.ellipse(6, 0, 7, 3.5, 0, 0, TAU); ctx.fill();
    // scanner
    if (c('scanner')) {
      ctx.strokeStyle = acc; ctx.lineWidth = 1;
      ctx.beginPath(); ctx.moveTo(-4, 0); ctx.lineTo(-4 + Math.cos(t * 3) * (6 + c('scanner')), Math.sin(t * 3) * (6 + c('scanner'))); ctx.stroke();
      if (c('scanner') >= 6) { ctx.strokeStyle = hexA('#5dff9b', 0.6); ctx.beginPath(); ctx.arc(-4, 0, 10 + Math.sin(t * 5) * 2, 0, TAU); ctx.stroke(); }
    }
    ctx.restore();
    // shield bubble
    if (opts.sh > 0 && opts.ms > 0) {
      const a = 0.08 + 0.25 * (opts.sh / opts.ms) * (c('shield') ? 1 : 0.5);
      ctx.strokeStyle = 'rgba(120,200,255,' + a + ')';
      ctx.lineWidth = 2;
      ctx.beginPath(); ctx.arc(0, 0, 30 * s + c('shield') * 1.5, 0, TAU); ctx.stroke();
    }
  };

  function drawNpc(ctx, n, t) {
    const d = C.NPCS[n.t];
    ctx.save();
    ctx.translate(n.x, n.y);
    ctx.rotate(n.a);
    const r = d.r, col = d.color;
    ctx.fillStyle = '#1c1f26'; ctx.strokeStyle = col; ctx.lineWidth = 2;
    ctx.beginPath();
    switch (n.t) {
      case 'drone':
        ctx.moveTo(r, 0); ctx.lineTo(0, -r * 0.7); ctx.lineTo(-r * 0.8, 0); ctx.lineTo(0, r * 0.7); break;
      case 'raider':
        ctx.moveTo(r * 1.2, 0); ctx.lineTo(-r * 0.4, -r); ctx.lineTo(-r * 0.8, -r * 0.3); ctx.lineTo(-r * 0.8, r * 0.3); ctx.lineTo(-r * 0.4, r); break;
      case 'swarmer':
        for (let i = 0; i < 10; i++) { const a = (i / 10) * TAU + t * 4, rr = i % 2 ? r * 0.6 : r * 1.15; ctx.lineTo(Math.cos(a) * rr, Math.sin(a) * rr); } break;
      case 'hunter':
        ctx.moveTo(r * 1.1, -r * 0.2); ctx.quadraticCurveTo(-r * 0.2, -r * 1.6, -r, -r * 0.9); ctx.lineTo(-r * 0.3, 0); ctx.lineTo(-r, r * 0.9); ctx.quadraticCurveTo(-r * 0.2, r * 1.6, r * 1.1, r * 0.2); break;
      case 'warden':
        for (let i = 0; i < 6; i++) { const a = (i / 6) * TAU; ctx.lineTo(Math.cos(a) * r, Math.sin(a) * r); } break;
      case 'leviathan':
        for (let i = 0; i < 16; i++) { const a = (i / 16) * TAU, rr = r * (0.8 + 0.25 * Math.sin(i * 3 + t * 2)); ctx.lineTo(Math.cos(a) * rr * 1.3, Math.sin(a) * rr * 0.8); } break;
      case 'sentinel':
        ctx.rect(-r * 0.8, -r * 0.8, r * 1.6, r * 1.6); break;
    }
    ctx.closePath(); ctx.fill(); ctx.stroke();
    // glowing core / eye
    const eg = ctx.createRadialGradient(r * 0.2, 0, 0, r * 0.2, 0, r * 0.6);
    eg.addColorStop(0, '#ffffff'); eg.addColorStop(0.3, col); eg.addColorStop(1, hexA(col, 0));
    ctx.fillStyle = eg;
    ctx.beginPath(); ctx.arc(r * 0.2, 0, r * 0.6, 0, TAU); ctx.fill();
    if (n.t === 'sentinel') { ctx.fillStyle = col; ctx.fillRect(0, -3, r * 1.4, 6); }
    ctx.restore();
    // hp bar + name
    const bw = Math.max(40, r * 2.4);
    ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(n.x - bw / 2, n.y - r - 18, bw, 5);
    ctx.fillStyle = col; ctx.fillRect(n.x - bw / 2, n.y - r - 18, bw * Math.max(0, n.hp / n.mh), 5);
    ctx.fillStyle = hexA(col, 0.9); ctx.font = '12px monospace'; ctx.textAlign = 'center';
    ctx.fillText(d.name + ' · T' + n.tier, n.x, n.y - r - 24);
  }

  // ---------------------------------------------------------------- frame
  R.draw = function (ctx, w, h, view, dt, now) {
    const you = view.you;
    R.shake *= Math.exp(-8 * dt);
    const sx = (Math.random() - 0.5) * R.shake, sy = (Math.random() - 0.5) * R.shake;
    drawBackground(ctx, w, h, you);
    const z = R.cam.zoom;
    ctx.save();
    ctx.translate(w / 2 + sx, h / 2 + sy);
    ctx.scale(z, z);
    ctx.translate(-R.cam.x, -R.cam.y);
    const hw = w / 2 / z + 600, hh = h / 2 / z + 600;
    const vx0 = R.cam.x - hw, vx1 = R.cam.x + hw, vy0 = R.cam.y - hh, vy1 = R.cam.y + hh;
    const inView = (x, y, r) => x + r > vx0 && x - r < vx1 && y + r > vy0 && y - r < vy1;

    drawZoneRings(ctx);
    if (inView(0, 0, 600)) drawStation(ctx, now);

    const astMap = view.astMap;
    const cx0 = Math.floor(vx0 / W.CHUNK), cx1 = Math.floor(vx1 / W.CHUNK);
    const cy0 = Math.floor(vy0 / W.CHUNK), cy1 = Math.floor(vy1 / W.CHUNK);
    const chunks = [];
    for (let cx = cx0 - 1; cx <= cx1 + 1; cx++) for (let cy = cy0 - 1; cy <= cy1 + 1; cy++) chunks.push(R.chunk(cx, cy));
    for (const ch of chunks) for (const b of ch.bodies) if (inView(b.x, b.y, b.type === 'blackhole' ? b.pull : b.r * 3)) drawBody(ctx, b, now);
    for (const ch of chunks) for (const s of ch.sites) if (inView(s.x, s.y, 300)) drawSite(ctx, s, view.siteSet.has(s.id), now);
    for (const ch of chunks) for (const a of ch.asteroids) {
      if (!inView(a.x, a.y, a.r)) continue;
      const st = astMap.get(a.id);
      if (st && st[2]) continue;
      drawAsteroid(ctx, a, st);
    }

    // loot
    for (const l of view.loot) {
      const col = l[4] && C.RESOURCES[l[4]] ? C.RESOURCES[l[4]].color : '#fff';
      const pulse = 0.6 + Math.sin(now * 6 + l[0]) * 0.4;
      ctx.save(); ctx.translate(l[1], l[2]);
      if (l[3] === 'ore') {
        ctx.rotate(now * 2 + l[0]);
        ctx.fillStyle = hexA(col, 0.25 * pulse); ctx.beginPath(); ctx.arc(0, 0, 14, 0, TAU); ctx.fill();
        ctx.fillStyle = col; ctx.beginPath(); ctx.moveTo(0, -7); ctx.lineTo(6, 0); ctx.lineTo(0, 7); ctx.lineTo(-6, 0); ctx.closePath(); ctx.fill();
      } else {
        const big = l[3] === 'cache';
        const sz = big ? 14 : 10;
        ctx.fillStyle = hexA(big ? '#ffd34f' : col, 0.25 * pulse); ctx.beginPath(); ctx.arc(0, 0, sz * 2.2, 0, TAU); ctx.fill();
        ctx.rotate(now * 0.8);
        ctx.fillStyle = '#2a2f38'; ctx.fillRect(-sz, -sz, sz * 2, sz * 2);
        ctx.strokeStyle = big ? '#ffd34f' : col; ctx.lineWidth = 2; ctx.strokeRect(-sz, -sz, sz * 2, sz * 2);
        ctx.fillStyle = big ? '#ffd34f' : col; ctx.fillRect(-sz, -2, sz * 2, 4);
      }
      ctx.restore();
    }

    // bullets
    for (const b of view.bullets) {
      const [x, y, bvx, bvy, k, lv] = b;
      if (k === 0) {
        const col = lv < 2 ? '#8fe3ff' : lv < 4 ? '#7dff9b' : lv < 6 ? '#c77dff' : '#ff4fd8';
        ctx.strokeStyle = col; ctx.lineWidth = 3 + lv * 0.3;
        ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x - bvx * 0.025, y - bvy * 0.025); ctx.stroke();
      } else if (k === 1) {
        ctx.fillStyle = '#ff7a4a';
        ctx.beginPath(); ctx.arc(x, y, 5, 0, TAU); ctx.fill();
        ctx.fillStyle = 'rgba(255,122,74,0.3)'; ctx.beginPath(); ctx.arc(x, y, 10, 0, TAU); ctx.fill();
      } else {
        const a = Math.atan2(bvy, bvx);
        ctx.save(); ctx.translate(x, y); ctx.rotate(a);
        ctx.fillStyle = k === 2 ? '#ffffff' : '#ff5fa2'; ctx.fillRect(-6, -2, 12, 4);
        ctx.fillStyle = '#ffb04a'; ctx.fillRect(-12, -1.5, 6, 3);
        ctx.restore();
        if (Math.random() < 0.6) R.particles.push({ x, y, vx: 0, vy: 0, life: 0.4, max: 0.4, color: '#aaa', size: 3, drag: 0 });
      }
    }

    // ships
    for (const s of view.ships) {
      if (!inView(s.x, s.y, 80)) continue;
      if (s.p) {
        const isYou = s.id === you.id;
        const moving = Math.hypot(s.vx, s.vy) > 40;
        if (moving && Math.random() < 0.7) {
          const ba = Math.atan2(s.vy, s.vx);
          R.particles.push({ x: s.x - Math.cos(ba) * 18, y: s.y - Math.sin(ba) * 18, vx: -Math.cos(ba) * 40, vy: -Math.sin(ba) * 40, life: 0.5, max: 0.5, color: s.b ? '#c08cff' : '#5ab8ff', size: 2.5, drag: 1 });
        }
        ctx.save(); ctx.translate(s.x, s.y); ctx.rotate(s.a);
        if (s.f && Math.floor(now * 12) % 2) ctx.globalAlpha = 0.4;
        R.drawPlayerShip(ctx, s.c, s.cls, { thrust: moving, boost: s.b, sh: s.sh, ms: s.ms, t: now, charging: s.ch });
        ctx.restore();
        if (s.ch) { ctx.strokeStyle = 'rgba(192,140,255,0.7)'; ctx.lineWidth = 3; ctx.beginPath(); ctx.arc(s.x, s.y, 50 + Math.sin(now * 20) * 6, 0, TAU); ctx.stroke(); }
        if (s.rc) { ctx.strokeStyle = 'rgba(143,227,255,0.7)'; ctx.lineWidth = 2; ctx.beginPath(); ctx.arc(s.x, s.y, 44, now * 4, now * 4 + 4); ctx.stroke(); }
        if (!isYou) {
          const diff = s.cls - you.cls;
          const tag = diff > 4 ? '#ff6b6b' : diff < -4 ? '#7dff9b' : '#ffe066';
          ctx.fillStyle = tag; ctx.font = 'bold 13px monospace'; ctx.textAlign = 'center';
          ctx.fillText(s.n + '  Lv' + s.lv + ' · Class ' + s.cls + (s.s ? ' · SAFE' : ''), s.x, s.y - 46);
          const bw = 60;
          ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(s.x - bw / 2, s.y - 40, bw, 4);
          ctx.fillStyle = '#7dff9b'; ctx.fillRect(s.x - bw / 2, s.y - 40, bw * Math.max(0, s.hp / s.mh), 4);
          ctx.fillStyle = '#6ac8ff'; ctx.fillRect(s.x - bw / 2, s.y - 35, bw * Math.max(0, s.sh / s.ms), 3);
        }
      } else drawNpc(ctx, s, now);
    }

    // particles
    for (let i = R.particles.length - 1; i >= 0; i--) {
      const p = R.particles[i];
      p.life -= dt;
      if (p.life <= 0) { R.particles.splice(i, 1); continue; }
      const k = Math.exp(-p.drag * dt);
      p.vx *= k; p.vy *= k; p.x += p.vx * dt; p.y += p.vy * dt;
      const a = p.life / p.max;
      if (p.beam) {
        ctx.strokeStyle = hexA(p.color, a); ctx.lineWidth = 3;
        ctx.beginPath(); ctx.moveTo(p.x, p.y); ctx.lineTo(p.tx, p.ty); ctx.stroke();
      } else if (p.ring) {
        ctx.strokeStyle = hexA(p.color, a); ctx.lineWidth = 4;
        ctx.beginPath(); ctx.arc(p.x, p.y, p.size * (1 - a) + 4, 0, TAU); ctx.stroke();
      } else {
        ctx.fillStyle = hexA(p.color, a);
        ctx.fillRect(p.x - p.size / 2, p.y - p.size / 2, p.size, p.size);
      }
    }
    // floaters
    ctx.textAlign = 'center';
    for (let i = R.floaters.length - 1; i >= 0; i--) {
      const f = R.floaters[i];
      f.life -= dt; f.y -= 40 * dt;
      if (f.life <= 0) { R.floaters.splice(i, 1); continue; }
      ctx.font = 'bold ' + Math.round(15 / Math.max(0.6, z)) + 'px monospace';
      ctx.fillStyle = hexA(f.color.length === 7 ? f.color : '#ffffff', Math.min(1, f.life));
      ctx.fillText(f.text, f.x, f.y);
    }
    ctx.restore();
  };

  // ---------------------------------------------------------------- radar
  R.drawRadar = function (ctx, size, view, genesis) {
    const you = view.you;
    const range = you.stats.radar;
    const half = size / 2, sc = half / range;
    ctx.clearRect(0, 0, size, size);
    ctx.fillStyle = 'rgba(5,15,30,0.75)';
    ctx.beginPath(); ctx.arc(half, half, half - 1, 0, TAU); ctx.fill();
    ctx.strokeStyle = 'rgba(120,220,255,0.35)'; ctx.lineWidth = 1;
    for (const f of [0.33, 0.66, 1]) { ctx.beginPath(); ctx.arc(half, half, (half - 2) * f, 0, TAU); ctx.stroke(); }
    ctx.save();
    ctx.beginPath(); ctx.arc(half, half, half - 2, 0, TAU); ctx.clip();
    const P = (x, y) => [half + (x - you.x) * sc, half + (y - you.y) * sc];
    // bodies & sites
    const cx = Math.floor(you.x / W.CHUNK), cy = Math.floor(you.y / W.CHUNK), k = Math.ceil(range / W.CHUNK);
    for (let dx = -k; dx <= k; dx++) for (let dy = -k; dy <= k; dy++) {
      const ch = R.chunk(cx + dx, cy + dy);
      for (const b of ch.bodies) {
        const [x, y] = P(b.x, b.y);
        ctx.fillStyle = b.type === 'star' ? b.color : b.type === 'blackhole' ? '#7a52ff' : b.habitable ? '#5dff9b' : b.c1;
        ctx.beginPath(); ctx.arc(x, y, Math.max(3, b.r * sc), 0, TAU); ctx.fill();
      }
      for (const s of ch.sites) { const [x, y] = P(s.x, s.y); ctx.fillStyle = '#ffd34f'; ctx.fillRect(x - 2.5, y - 2.5, 5, 5); }
      if (ch.asteroids.length > 3) {
        const a = ch.asteroids[0]; const [x, y] = P(a.x, a.y);
        ctx.fillStyle = 'rgba(170,170,170,0.35)'; ctx.beginPath(); ctx.arc(x, y, 4, 0, TAU); ctx.fill();
      }
    }
    // safe zone ring + station
    const [sx, sy] = P(0, 0);
    ctx.strokeStyle = 'rgba(80,220,255,0.6)';
    ctx.beginPath(); ctx.arc(sx, sy, C.SAFE_R * sc, 0, TAU); ctx.stroke();
    ctx.fillStyle = '#8fe3ff'; ctx.fillRect(sx - 3, sy - 3, 6, 6);
    for (const s of view.ships) {
      if (s.id === you.id) continue;
      const [x, y] = P(s.x, s.y);
      ctx.fillStyle = s.p ? (s.cls - you.cls > 4 ? '#ff6b6b' : '#ffe066') : C.NPCS[s.t].color;
      ctx.beginPath(); ctx.arc(x, y, s.p ? 3.5 : 2.5, 0, TAU); ctx.fill();
    }
    ctx.restore();
    // edge arrows: home + genesis target
    const arrow = (tx, ty, col, label) => {
      const dx = tx - you.x, dy = ty - you.y, d = Math.hypot(dx, dy);
      if (d * sc < half - 8) return;
      const a = Math.atan2(dy, dx);
      const x = half + Math.cos(a) * (half - 9), y = half + Math.sin(a) * (half - 9);
      ctx.save(); ctx.translate(x, y); ctx.rotate(a);
      ctx.fillStyle = col; ctx.beginPath(); ctx.moveTo(8, 0); ctx.lineTo(-5, -6); ctx.lineTo(-5, 6); ctx.closePath(); ctx.fill();
      ctx.restore();
      ctx.fillStyle = col; ctx.font = '10px monospace'; ctx.textAlign = 'center';
      ctx.fillText(label + ' ' + (d / 1000).toFixed(1) + 'k', half + Math.cos(a) * (half - 26), half + Math.sin(a) * (half - 26) + 3);
    };
    arrow(0, 0, '#8fe3ff', 'ARK');
    if (genesis) arrow(genesis.x, genesis.y, '#5dff9b', '★');
    ctx.fillStyle = '#ffffff';
    ctx.save(); ctx.translate(half, half); ctx.rotate(you.a);
    ctx.beginPath(); ctx.moveTo(6, 0); ctx.lineTo(-4, -4); ctx.lineTo(-4, 4); ctx.closePath(); ctx.fill();
    ctx.restore();
  };

  // ------------------------------------------------------------ galaxy map
  R.drawMap = function (ctx, w, h, view, genesis) {
    const you = view.you;
    ctx.fillStyle = 'rgba(2,6,14,0.94)';
    ctx.fillRect(0, 0, w, h);
    const extent = Math.max(C.ZONES[Math.min(5, you.maxTier + 1)].r1 === Infinity ? 52000 : C.ZONES[Math.min(5, you.maxTier + 1)].r1, Math.hypot(you.x, you.y) * 1.2, 10000);
    const sc = (Math.min(w, h) / 2 - 40) / extent;
    const cx = w / 2, cy = h / 2;
    for (let i = C.ZONES.length - 1; i >= 0; i--) {
      const z = C.ZONES[i];
      const r = (z.r1 === Infinity ? extent * 1.5 : z.r1) * sc;
      ctx.fillStyle = hexA(z.neb, 0.35);
      ctx.beginPath(); ctx.arc(cx, cy, r, 0, TAU); ctx.fill();
      ctx.strokeStyle = z.safe ? '#50dcff' : hexA('#ffffff', 0.25); ctx.lineWidth = 1.5;
      ctx.beginPath(); ctx.arc(cx, cy, r, 0, TAU); ctx.stroke();
      const prevR = i ? C.ZONES[i - 1].r1 * sc : 0;
      ctx.fillStyle = 'rgba(255,255,255,0.8)'; ctx.font = '13px monospace'; ctx.textAlign = 'center';
      if (z.r1 !== Infinity || prevR < h / 2) ctx.fillText(z.name + ' · ' + z.sub + (z.rad ? ' · RAD ' + z.rad : ''), cx, cy - (z.r1 === Infinity ? prevR + 18 : (prevR + r) / 2));
    }
    ctx.fillStyle = '#8fe3ff'; ctx.beginPath(); ctx.arc(cx, cy, 5, 0, TAU); ctx.fill();
    ctx.fillText('ARK', cx, cy + 18);
    for (const k in view.disc) {
      const d = view.disc[k];
      ctx.fillStyle = '#5dff9b';
      ctx.fillText('★ ' + d.name + ' (by ' + d.by + ')', cx + d.x * sc, cy + d.y * sc - 8);
      ctx.beginPath(); ctx.arc(cx + d.x * sc, cy + d.y * sc, 5, 0, TAU); ctx.fill();
    }
    if (genesis) {
      ctx.strokeStyle = '#5dff9b'; ctx.setLineDash([6, 6]);
      ctx.beginPath(); ctx.moveTo(cx + you.x * sc, cy + you.y * sc); ctx.lineTo(cx + genesis.x * sc, cy + genesis.y * sc); ctx.stroke();
      ctx.setLineDash([]);
      ctx.fillStyle = '#5dff9b'; ctx.fillText('Genesis signal', cx + genesis.x * sc, cy + genesis.y * sc - 10);
    }
    for (const s of view.ships) if (s.p && s.id !== you.id) { ctx.fillStyle = '#ffe066'; ctx.beginPath(); ctx.arc(cx + s.x * sc, cy + s.y * sc, 3, 0, TAU); ctx.fill(); }
    ctx.fillStyle = '#ffffff';
    ctx.save(); ctx.translate(cx + you.x * sc, cy + you.y * sc); ctx.rotate(you.a);
    ctx.beginPath(); ctx.moveTo(9, 0); ctx.lineTo(-6, -6); ctx.lineTo(-6, 6); ctx.closePath(); ctx.fill();
    ctx.restore();
    ctx.fillStyle = '#cfe8ff'; ctx.font = 'bold 18px monospace';
    ctx.fillText('GALAXY MAP — ' + (Math.hypot(you.x, you.y) / 1000).toFixed(1) + 'k from the Ark   ·   press M to close', cx, 34);
  };

  g.ExoRender = R;
})(typeof globalThis !== 'undefined' ? globalThis : this);
