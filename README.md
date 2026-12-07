# EXODUS

*Earth is dying. Every survivor has a ship. Find humanity a new home.*

A multiplayer PvP/PvE space sandbox. Drop in and fly — WASD + mouse, like a top-down shooter.
Mine asteroids, loot ancient ruins, fight rogue ships, aliens and other pilots, and turn what you
haul home into ship parts that make your craft faster, tougher and more futuristic. The further from
the Ark you fly, the rarer the materials, the harsher space gets and the deadlier the enemies.
Somewhere in the Deep Void — very rarely — is a habitable world.

![Ship evolution](docs/ship-evolution.png)

## Run it

```bash
npm install
```

```bash
npm start
```

Open <http://localhost:8080>. Everyone who opens the same address joins the same universe
(open two tabs to see multiplayer). **Play Solo** runs the full game in the browser with no server.

```bash
npm test
```

```bash
npm run bundle
```

`npm run bundle` writes `dist/exodus-solo.html`, a single file you can open or share for solo play.

## Controls

| Key | Action | Key | Action |
|---|---|---|---|
| WASD / arrows | fly | Mouse | aim |
| Left mouse | fire / mine | Right mouse (or Q) | homing missiles |
| Shift | boost (uses fuel) | Space | dash (brief invulnerability) |
| E (hold) | extract from planets, stars, black holes | R | recall to the Ark (4s, breaks on damage) |
| J | hyperjump toward cursor | Tab | hangar (upgrades) |
| M | galaxy map | Wheel | zoom |
| Enter | chat | H | hide help |
| I | cargo hold (drop materials, pickup filter) | | |

## The loop in 30 seconds

1. Spawn at **the Ark** in the **safe zone** (no PvP, no enemies). Shoot asteroids → ore pops out → fly over it.
2. Fly back into the Ark's ring: cargo is **banked** in your vault, ship repaired/refueled.
3. **Tab** → spend vault resources on permanent upgrades (11 component slots, up to Mk VI).
4. Better parts need rarer materials, which only exist further out → push into Tier I…V.
5. Die and you drop your **cargo** as a loot crate anyone can grab. Your **upgrades are never lost**.

## Managing materials

- **Cargo hold (I)**, usable anywhere:
  - **Drop** 1, 10 or a whole stack. It's ejected as a crate behind you that anyone, including you after a few seconds, can pick up.
  - **Untick "collect"** to stop scooping up a material you don't want. Holding E to extract still takes whatever you're mining.
- **Ark Exchange (Tab, while docked)** trades banked materials, at a loss on purpose:
  - Same tier: 3 → 1.
  - Each tier up doubles the price: 6 → 1, then 12 → 1, and so on.
  - Trading down gives extra.
  - You can only buy materials from regions you've already reached, so the exchange helps you out but doesn't replace exploring.
- **Scrap for XP (Tab, while docked)** turns banked materials you'll never use into pilot XP.

Rates live in `exchangeQuote` / `scrapXp` in `shared/config.js`.

## Project layout

```
shared/config.js   all balance data: resources, zones, components, recipes, enemies, stat formulas
shared/world.js    deterministic procedural galaxy (seeded chunks: fields, planets, stars, black holes, ruins)
shared/sim.js      authoritative simulation (movement, combat, mining, loot, AI, hazards, progression)
server/server.js   HTTP + WebSocket server: 30 Hz sim, 15 Hz per-player snapshots, JSON persistence
client/            canvas renderer (render.js), input/HUD/hangar/netcode (main.js), index.html
tools/bundle.js    single-file solo build
test/sim.test.js   headless gameplay tests
docs/DESIGN.md     game design, systems, balance and roadmap
```

See [docs/DESIGN.md](docs/DESIGN.md) for the full design and what comes next.
