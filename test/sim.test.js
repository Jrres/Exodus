// Headless smoke test of the shared simulation: `npm test`
'use strict';
const assert = require('assert');
const Sim = require('../shared/sim');
const C = require('../shared/config');
const W = require('../shared/world');

const sim = new Sim({ seed: 42 });
const p = sim.addPlayer('p1', { name: 'Tester' });
const step = (sec) => { for (let i = 0; i < sec * 30; i++) sim.update(1 / 30); };

// 1. Mining: find an asteroid in the safe zone, park next to it and shoot it.
let target = null;
for (let cx = -3; cx <= 3 && !target; cx++) for (let cy = -3; cy <= 3 && !target; cy++) {
  const ch = sim.chunk(cx, cy);
  if (ch.tier === 0 && ch.asteroids.length) target = ch.asteroids[0];
}
assert(target, 'safe zone should contain asteroids');
p.x = target.x - target.r - 80; p.y = target.y;
sim.setInput('p1', { ax: target.x, ay: target.y, fire: true });
step(8);
sim.setInput('p1', { ax: target.x, ay: target.y, fire: false });
step(2);
const mined = Sim.cargoTotal(p.cargo) + (p.fuel > 0 ? 1 : 0);
assert(mined > 0, 'mining should yield resources');
console.log('✓ mining yields', JSON.stringify(p.cargo));

// 2. Docking banks cargo in the vault.
p.x = 0; p.y = 200;
step(0.2);
assert.strictEqual(Sim.cargoTotal(p.cargo), 0, 'cargo should be banked');
console.log('✓ docking banks cargo ->', JSON.stringify(p.vault));

// 3. Crafting an upgrade.
p.vault = { iron: 999, copper: 999, fuel: 999 };
sim.craft('p1', 'weapons');
assert.strictEqual(p.comp.weapons, 1, 'weapons should upgrade to Mk I');
const before = p.stats.cargo;
sim.craft('p1', 'cargo');
assert(p.stats.cargo > before, 'cargo upgrade should add space');
console.log('✓ crafting: weapons', C.markName(p.comp.weapons), 'cargo cap', p.stats.cargo, 'class', p.cls);

// 3b. Cargo management: jettison, pickup filter, exchange, scrap.
{
  const sim2 = new Sim({ seed: 7 });
  const m = sim2.addPlayer('m', { name: 'Hauler' });
  m.x = 2000; m.y = 0; m.cargo = { iron: 30, copper: 5 };
  assert.strictEqual(sim2.jettison('m', 'iron', 10), 10);
  assert.strictEqual(m.cargo.iron, 20, 'jettison removes from cargo');
  const crate = [...sim2.loot.values()].find((l) => l.items.iron === 10);
  assert(crate, 'jettison spawns a crate');
  sim2.update(1 / 30);
  assert.strictEqual(m.cargo.iron, 20, 'dropper does not instantly re-collect');
  sim2.jettison('m', 'copper');
  assert(!m.cargo.copper, 'drop all empties the stack');
  assert.strictEqual(sim2.jettison('m', '__proto__', 5), 0, 'bad resource names are rejected');

  sim2.setIgnore('m', 'iron', true);
  const bag = { iron: 5, titanium: 2 };
  sim2.giveItems(m, bag);
  assert(bag.iron === 5 && !bag.titanium && m.cargo.titanium === 2, 'ignored resources stay in the loot');
  assert(!sim2.canTake(m, { iron: 3 }), 'ships are not magnet-pulled toward ignored loot');
  sim2.giveItems(m, { iron: 3 }, true);
  assert.strictEqual(m.cargo.iron, 23, 'manual extraction ignores the filter');
  assert(sim2.profileOf(m).ignore.iron, 'filter is saved');

  m.vault = { iron: 100, copper: 10 };
  assert(!sim2.exchange('m', 'iron', 'copper', 1), 'exchange needs docking');
  m.x = 0; m.y = 200; sim2.update(1 / 30);
  assert(m.docked);
  m.vault = { iron: 100, copper: 10 };
  assert(sim2.exchange('m', 'iron', 'copper', 5) && m.vault.iron === 85 && m.vault.copper === 15, 'same-tier 3:1');
  assert(!sim2.exchange('m', 'iron', 'titanium', 1), 'cannot buy materials from regions not reached');
  m.maxTier = 1;
  assert(sim2.exchange('m', 'iron', 'titanium', 2) && m.vault.titanium === 2 && m.vault.iron === 73, 'one tier up costs 6:1');
  assert(sim2.exchange('m', 'titanium', 'copper', 1) && m.vault.copper === 17, 'trading down gives extra');
  const xp0 = m.xp + 0, lv0 = m.level;
  assert.strictEqual(sim2.scrap('m', 'iron', 10), 10);
  assert(m.vault.iron === 63 && (m.xp > xp0 || m.level > lv0), 'scrap converts to XP');
  console.log('✓ cargo management: jettison, filter, exchange, scrap');
}

// 4. Deep space: enemies spawn and radiation hurts unshielded ships.
p.x = 20000; p.y = 0; p.vx = p.vy = 0;
sim.setInput('p1', { ax: 21000, ay: 0 });
step(6);
const nearby = [...sim.npcs.values()].filter((n) => Math.hypot(n.x - p.x, n.y - p.y) < 3000);
assert(nearby.length > 0 || p.dead, 'tier III should spawn enemies');
assert(p.hp < p.stats.maxHp || p.dead, 'radiation should damage');
console.log('✓ tier', p.tier, 'spawned', nearby.map((n) => n.type).join(','), 'hp', Math.round(p.hp));

// 5. Death drops cargo but keeps upgrades.
p.cargo = { titanium: 10 };
sim.kill(p, null, 'test');
assert(p.dead && Sim.cargoTotal(p.cargo) === 0 && p.comp.weapons === 1, 'death loses cargo only');
step(5);
assert(!p.dead && Math.hypot(p.x, p.y) < 500, 'respawn at the Ark');
console.log('✓ death: cargo dropped, upgrades kept, respawned');

// 6. Habitable worlds exist but are rare, and only deep.
const hab = W.findNearestHabitable(42, 35000, 0, 60);
assert(hab && Math.hypot(hab.x, hab.y) > C.ZONES[3].r1, 'habitable world should exist beyond Tier III');
console.log('✓ nearest habitable world from (35000,0):', Math.round(hab.d), 'units away');

// 7. Snapshot is serialisable.
const snap = JSON.stringify(sim.snapshotFor('p1'));
console.log('✓ snapshot', snap.length, 'bytes');

// 8. PvP is blocked inside the safe zone.
const q = sim.addPlayer('p2', { name: 'Other' });
q.x = 100; q.y = 0; p.x = 0; p.y = 0;
step(0.1);
const hp = q.hp;
sim.damage(q, 50, p);
assert.strictEqual(q.hp, hp, 'no PvP damage in safe zone');
q.x = 6000; p.x = 6050; step(0.05);
sim.damage(q, 20, p);
assert(q.hp + q.sh < hp + q.stats.maxShield, 'PvP allowed outside');
console.log('✓ PvP rules');

// 9. Performance: 20 players spread out for 10s.
for (let i = 0; i < 20; i++) { const b = sim.addPlayer('b' + i, { name: 'Bot' + i }); b.x = 5000 + i * 2000; b.input.fire = true; }
const t0 = Date.now();
step(10);
console.log('✓ perf: 10s of game time with 22 players in', Date.now() - t0, 'ms, npcs', sim.npcs.size);
console.log('All tests passed.');
