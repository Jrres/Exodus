// EXODUS — shared game data & balance. Loaded by both the server (Node) and the browser.
// Tweak numbers here; every system reads from this file.
(function (g) {
  'use strict';

  // ---------------------------------------------------------------------------
  // Resources. `tier` = the region tier where it first becomes common.
  // ---------------------------------------------------------------------------
  const RESOURCES = {
    iron:       { name: 'Iron',            color: '#a7b0ba', tier: 0 },
    copper:     { name: 'Copper',          color: '#e08a4f', tier: 0 },
    fuel:       { name: 'Fuel Ice',        color: '#7fd8ff', tier: 0 },
    titanium:   { name: 'Titanium',        color: '#e6eef6', tier: 1 },
    silicon:    { name: 'Silicon',         color: '#7f9cff', tier: 1 },
    iridium:    { name: 'Iridium',         color: '#ffe066', tier: 2 },
    plasma:     { name: 'Plasma',          color: '#ff5fa2', tier: 2 },
    xenotech:   { name: 'Xenotech',        color: '#5dff9b', tier: 3 },
    quantum:    { name: 'Quantum Crystal', color: '#c08cff', tier: 3 },
    darkmatter: { name: 'Dark Matter',     color: '#7a52ff', tier: 4 },
    voidshard:  { name: 'Void Shard',      color: '#ff3355', tier: 5 },
  };
  // The signature pair of resources for each tier (used by crafting recipes).
  const TIER_RES = [
    ['iron', 'copper'],
    ['titanium', 'silicon'],
    ['iridium', 'plasma'],
    ['xenotech', 'quantum'],
    ['darkmatter', 'darkmatter'],
    ['voidshard', 'voidshard'],
  ];

  // ---------------------------------------------------------------------------
  // Regions: concentric rings around the Ark (origin). Further out = rarer
  // resources, harsher radiation, deadlier enemies.
  // ---------------------------------------------------------------------------
  const ZONES = [
    { tier: 0, name: 'Ark Haven',        sub: 'SAFE ZONE',  r1: 3500,     rad: 0, safe: true, bg: '#050a16', neb: '#1b3a6b' },
    { tier: 1, name: 'Debris Belt',      sub: 'TIER I',     r1: 9000,     rad: 0, bg: '#060a12', neb: '#1f5560' },
    { tier: 2, name: 'Frontier Expanse', sub: 'TIER II',    r1: 17000,    rad: 1, bg: '#0a0714', neb: '#4a2a6b' },
    { tier: 3, name: 'Shattered Reach',  sub: 'TIER III',   r1: 28000,    rad: 2, bg: '#0e0510', neb: '#6b2347' },
    { tier: 4, name: 'Xeno Dominion',    sub: 'TIER IV',    r1: 42000,    rad: 3, bg: '#03100a', neb: '#1d6b45' },
    { tier: 5, name: 'The Deep Void',    sub: 'TIER V',     r1: Infinity, rad: 4, bg: '#020203', neb: '#4a0a18' },
  ];
  const SAFE_R = ZONES[0].r1;
  const STATION = { x: 0, y: 0, r: 170, dockR: 420 };

  function zoneForRadius(r) {
    for (const z of ZONES) if (r < z.r1) return z;
    return ZONES[ZONES.length - 1];
  }
  function zoneAt(x, y) { return zoneForRadius(Math.hypot(x, y)); }

  // ---------------------------------------------------------------------------
  // Ship component slots. Level 0 = stock part. Upgrading to level L needs
  // materials from tier (L + offset - 1), so better parts force you outward.
  // ---------------------------------------------------------------------------
  const SLOTS = {
    hull:       { name: 'Defensive Hull', desc: 'Max hull integrity and armor', pref: 0 },
    shield:     { name: 'Energy Shield',  desc: 'Shield capacity and recharge', pref: 1 },
    weapons:    { name: 'Weapon Systems', desc: 'Damage, fire rate, extra cannons at Mk II/IV/VI', pref: 0 },
    missiles:   { name: 'Missile Pods',   desc: 'Homing missiles (Right Mouse)', pref: 1 },
    thrusters:  { name: 'Thrusters',      desc: 'Top speed, acceleration, boost, fuel tank', pref: 0, fuel: true },
    aero:       { name: 'Aero Frame',     desc: 'Handling and dash cooldown', pref: 1 },
    cargo:      { name: 'Cargo Bay',      desc: 'Inventory space', pref: 0 },
    mining:     { name: 'Mining Rig',     desc: 'Damage vs asteroids and ore yield', pref: 1 },
    hazard:     { name: 'Hazard Plating', desc: 'Protection from radiation and star heat', pref: 0, max: 5 },
    scanner:    { name: 'Scanner Array',  desc: 'Radar range. Mk VI detects habitable worlds', pref: 1 },
    hyperdrive: { name: 'Hyperdrive',     desc: 'Long-range jumps (J). Needs Tier II materials', pref: 1, offset: 2, max: 4, fuel: true },
  };
  const SLOT_ORDER = Object.keys(SLOTS);
  function slotMax(id) { return SLOTS[id].max != null ? SLOTS[id].max : 6; }

  function upgradeCost(id, L) {
    const s = SLOTS[id];
    const t = Math.min(5, L + (s.offset || 0) - 1);
    const cost = {};
    const add = (r, n) => { cost[r] = (cost[r] || 0) + Math.round(n); };
    const pair = TIER_RES[t];
    add(pair[s.pref], 10 + 6 * t);
    if (pair[0] !== pair[1]) add(pair[1 - s.pref], 5 + 3 * t);
    if (t >= 1) add(TIER_RES[t - 1][s.pref], 16 + 6 * t);
    add('iron', 15 + 10 * t);
    if (s.fuel) add('fuel', 12 + 8 * t);
    return cost;
  }

  function markName(L) { return L <= 0 ? 'Stock' : 'Mk ' + ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII'][L - 1]; }

  // Asteroid/loot resource table for a tier: mostly current + previous tier.
  function resourceTable(tier) {
    const list = [];
    const seen = new Set();
    for (let rt = 0; rt <= Math.min(tier, 5); rt++) {
      const w = rt === tier ? 4 : rt === tier - 1 ? 3 : 1;
      for (const r of TIER_RES[rt]) {
        if (seen.has(r)) continue;
        seen.add(r);
        list.push([r, w]);
      }
    }
    list.push(['fuel', 2]);
    return list;
  }
  function pickWeighted(rng, table) {
    let tot = 0;
    for (const e of table) tot += e[1];
    let r = rng() * tot;
    for (const e of table) { r -= e[1]; if (r <= 0) return e[0]; }
    return table[table.length - 1][0];
  }

  // Pilot XP needed to go from `l` to `l + 1`.
  function xpForLevel(l) { return Math.floor(120 * Math.pow(l, 1.6)); }

  // Derived ship stats from installed components + pilot level.
  function shipStats(comp, level) {
    const c = (k) => comp[k] || 0;
    const lv = 1 + 0.02 * ((level || 1) - 1);
    const w = c('weapons');
    const guns = 1 + (w >= 2) + (w >= 4) + (w >= 6);
    return {
      maxHp: Math.round((100 + 80 * c('hull')) * lv),
      armor: 0.05 * c('hull'),
      maxShield: Math.round(30 + 60 * c('shield')),
      shieldRegen: 5 + 4 * c('shield'),
      shieldDelay: Math.max(1.2, 3 - 0.3 * c('shield')),
      maxSpeed: 280 + 45 * c('thrusters') + 12 * c('aero'),
      accel: 700 + 90 * c('thrusters') + 70 * c('aero'),
      handling: 1.4 + 0.25 * c('aero'),
      dashCd: Math.max(0.9, 3 - 0.35 * c('aero')),
      dashPower: 650 + 60 * c('aero'),
      fuelCap: 100 + 25 * c('thrusters') + 10 * c('cargo'),
      boostMult: 1.55 + 0.05 * c('thrusters'),
      guns,
      dmg: (9 + 6 * w) * lv * (guns > 1 ? 0.7 : 1),
      fireRate: 5 + 0.5 * w,
      bulletSpeed: 950 + 70 * w,
      missiles: c('missiles'),
      missileCount: c('missiles') ? 1 + Math.floor(c('missiles') / 2) : 0,
      missileDmg: (25 + 18 * c('missiles')) * lv,
      missileCd: Math.max(1.5, 4 - 0.35 * c('missiles')),
      cargo: 60 + 55 * c('cargo'),
      mineMult: 1 + 0.6 * c('mining'),
      yieldMult: 1 + 0.35 * c('mining'),
      hazard: c('hazard'),
      radar: 2600 + 700 * c('scanner'),
      genesis: c('scanner') >= 6,
      hyper: c('hyperdrive'),
      hyperRange: 4000 + 3000 * c('hyperdrive'),
      hyperCd: Math.max(12, 40 - 7 * c('hyperdrive')),
      hyperFuel: 35,
    };
  }
  // "Ship Class": a single power number shown over every ship so players can
  // judge a fight at a glance.
  function shipClass(comp) {
    let s = 0;
    for (const k of SLOT_ORDER) { const l = comp[k] || 0; if (l > 0) s += l + (SLOTS[k].offset || 0); }
    return s;
  }

  // ---------------------------------------------------------------------------
  // PvE enemies. `base` = tier they first appear in; they scale beyond it.
  // ---------------------------------------------------------------------------
  const NPCS = {
    drone:     { name: 'Rogue Drone',    base: 1, hp: 50,   speed: 300, dmg: 6,  rate: 1.4, range: 700,  r: 14, color: '#ff5a4f', xp: 15,  loot: 3, bs: 650 },
    raider:    { name: 'Rogue Raider',   base: 1, hp: 160,  speed: 320, dmg: 10, rate: 2.0, range: 800,  r: 20, color: '#ff9a3c', xp: 40,  loot: 5, bs: 750 },
    swarmer:   { name: 'Alien Swarmer',  base: 2, hp: 110,  speed: 440, dmg: 18, rate: 0,   melee: true, r: 16, color: '#7dff6a', xp: 45, loot: 4 },
    hunter:    { name: 'Xeno Hunter',    base: 3, hp: 420,  speed: 370, dmg: 18, rate: 2.2, range: 900,  r: 26, color: '#3dffc8', xp: 120, loot: 7, bs: 900 },
    warden:    { name: 'Xeno Warden',    base: 4, hp: 1100, speed: 270, dmg: 28, rate: 1.6, range: 1000, r: 38, color: '#c46bff', xp: 300, loot: 11, bs: 850, missiles: true },
    leviathan: { name: 'Void Leviathan', base: 5, hp: 3200, speed: 240, dmg: 40, rate: 1.2, range: 1100, r: 60, color: '#ff2244', xp: 900, loot: 20, bs: 800, spread: 5 },
    sentinel:  { name: 'Ruin Sentinel',  base: 1, hp: 260,  speed: 0,   dmg: 12, rate: 1.5, range: 950,  r: 22, color: '#ffd34f', xp: 60,  loot: 5, bs: 800, static: true },
  };
  const TIER_NPCS = [
    [],
    ['drone', 'drone', 'raider'],
    ['raider', 'drone', 'swarmer'],
    ['swarmer', 'hunter', 'raider'],
    ['hunter', 'warden', 'swarmer'],
    ['warden', 'leviathan', 'hunter'],
  ];

  // ---------------------------------------------------------------------------
  // Ark Exchange: trade banked materials while docked. Deliberately lossy so
  // flying out to the right region is always the better deal. You can only buy
  // materials from regions you have already reached.
  //   same tier:        3 -> 1
  //   n tiers up:       3 * 2^n -> 1   (only up to the deepest tier you've visited)
  //   n tiers down:     1 -> n + 1
  // Returns { give, get } for one lot, or null if the trade isn't allowed.
  // ---------------------------------------------------------------------------
  function isRes(r) { return typeof r === 'string' && Object.prototype.hasOwnProperty.call(RESOURCES, r); }
  function exchangeQuote(from, to, maxTier) {
    if (!isRes(from) || !isRes(to) || from === to) return null;
    const a = RESOURCES[from].tier, b = RESOURCES[to].tier;
    if (b > a && b > (maxTier | 0)) return null;
    if (b === a) return { give: 3, get: 1 };
    if (b > a) return { give: 3 * Math.pow(2, b - a), get: 1 };
    return { give: 1, get: a - b + 1 };
  }
  // XP for scrapping n units of a resource at the Ark (half what mining it gave).
  function scrapXp(res, n) { return isRes(res) ? Math.max(1, Math.round(n * (1 + RESOURCES[res].tier) * 0.5)) : 0; }

  const Config = {
    RESOURCES, TIER_RES, ZONES, SAFE_R, STATION, SLOTS, SLOT_ORDER, NPCS, TIER_NPCS,
    zoneForRadius, zoneAt, slotMax, upgradeCost, markName, resourceTable, pickWeighted,
    xpForLevel, shipStats, shipClass, exchangeQuote, scrapXp, isRes,
  };
  if (typeof module !== 'undefined' && module.exports) module.exports = Config;
  else g.ExoConfig = Config;
})(typeof globalThis !== 'undefined' ? globalThis : this);
