# EXODUS — Design Document (v0.1 prototype)

## Pillars

1. **Instant to play.** No tutorials or theory. Twin-stick controls (WASD + mouse) like a top-down
   shooter; everything else is a single key. Context prompts tell you what you can do *right now*.
2. **Distance = difficulty = reward.** The galaxy is concentric rings around the Ark. Going outward
   raises material rarity, environmental hazard and enemy strength together, so players naturally
   sort themselves by power ("same caliber" fights) without matchmaking.
3. **Lose the haul, never the ship.** Death costs only the cargo you were carrying. Upgrades are permanent.
4. **The ship is your progress bar.** Every component visibly changes the ship (wings, guns,
   engines, plating, shield bubble, hyperdrive ring, colours shifting from scrap-grey to neon).
5. **One rare, shared goal.** Habitable worlds are extremely rare (like strongholds in Minecraft) and
   the first discoverer is announced to the whole server and recorded on the galaxy map.

## World

| Tier | Region | Radius | Radiation | Native materials | Enemies |
|---|---|---|---|---|---|
| 0 | Ark Haven (safe) | 0–3.5k | 0 | Iron, Copper, Fuel Ice | none, PvP off |
| I | Debris Belt | –9k | 0 | Titanium, Silicon | Rogue Drones, Raiders |
| II | Frontier Expanse | –17k | 1 | Iridium, Plasma | Raiders, Alien Swarmers |
| III | Shattered Reach | –28k | 2 | Xenotech, Quantum Crystal | Swarmers, Xeno Hunters |
| IV | Xeno Dominion | –42k | 3 | Dark Matter | Hunters, Xeno Wardens |
| V | The Deep Void | ∞ | 4 | Void Shards | Wardens, Void Leviathans |

- **Procedural & infinite.** The galaxy is 1500×1500 chunks generated from `(seed, cx, cy)`. Server and
  clients generate identical content locally; only *changes* (mined rocks, opened ruins) are networked.
- **Points of interest** per chunk (one roll): asteroid field, planet (Tier I+), star (II+),
  black hole (III+), ancient ruins (guarded by sentinels, multiple caches), derelict wrecks.
- **Harvesting (hold E):** planets give their two materials; stars give Plasma (but burn without plating);
  black holes give Dark Matter / Void Shards inside a lethal gravity well. Deposits deplete and regrow.
- **Hazards:** radiation per region damages hulls whose Hazard Plating is below the region level;
  stars add heat; black holes pull you in and destroy you past the event horizon.
- **Habitable worlds:** chance 0.18% per Tier IV+ chunk, rolled independently so the **Genesis Scanner**
  (Scanner Array Mk VI, which needs Tier IV dark matter) can point to the nearest one.

## Ship components (11 slots)

Hull · Shield · Weapons (extra cannons at Mk II/IV/VI) · Missiles · Thrusters · Aero Frame (handling/dash)
· Cargo · Mining Rig · Hazard Plating · Scanner · Hyperdrive.

Upgrading a slot to Mk *L* costs materials of tier *L−1* (Hyperdrive is offset +2, so it starts at Tier II).
This one rule creates the "go further to get stronger" loop. **Ship Class** = the sum of component levels
and is shown on every ship's nameplate (green = weaker than you, yellow = similar, red = stronger).
Pilot levels (XP from mining, kills, discoveries) add +2% hull and damage per level.

## Combat

- Hitscan-feel projectiles, homing missiles, dash with i-frames, shields that regenerate after a delay, armor.
- PvP only when **both** pilots are outside the safe zone. NPCs never enter the safe zone.
- Recall (R) gets you home with your cargo, but can't start in combat and breaks on damage, so you can't
  escape a fight with it.
- Killing a player awards XP and their cargo drops as a crate for anyone to grab.

## Networking

Server-authoritative. Clients send inputs (30 Hz); server simulates at 30 Hz and sends each player a
snapshot of what's around them (15 Hz). Clients interpolate other ships about 110 ms behind and predict
their own ship locally, with smooth correction. Persistence is a JSON file keyed by a random browser token.

## Mapping to Unreal

The prototype's systems are deliberately engine-agnostic, so they port to the Unreal project directly:

| Prototype | Unreal equivalent |
|---|---|
| `config.js` tables | DataTables / DataAssets (resources, components, recipes, enemies, zones) |
| `world.js` chunk generator | World Partition + a seeded `UProceduralSectorSubsystem` spawning actors per cell |
| `sim.js` player/NPC logic | `APawn` ship + `UActorComponent` per slot; Behavior Trees for NPC states (target, orbit, fire) |
| server snapshots / prediction | Unreal replication + Character/Pawn movement prediction (or Iris) |
| JSON profile save | `USaveGame` locally → backend DB for dedicated servers |

## Roadmap (next steps, in suggested order)

1. **Fleet & capital ships** — the battle-cruiser idea: build a mothership at the Ark from late-game
   materials; it acts as a mobile dock/vault and spawns escort drones. Then **colonies**: outposts on
   planets that slowly generate resources and become forward docks (and PvP raid targets).
2. **More components** — tractor beam, cloaking, EMP, deployable turrets, salvage drones, warp gates.
3. **Squads / clans**, shared vaults, friendly-fire rules, bounty system for player-killers.
4. **Anti-cheat hardening** — the universe seed is currently sent to clients (needed for local generation),
   so a cheater could compute habitable-world locations. Move habitable rolls server-side only.
5. **Combat logging** — disconnecting mid-fight currently saves your cargo; add a 10s "ship stays in space" timer.
6. **Scale** — spatial hashing for collisions, binary snapshot encoding, sharded servers by region.
7. **Events** — solar storms, migrating leviathans, server-wide habitable-world race seasons.
8. **Art & audio** — replace procedural vector art; music that shifts by region.
