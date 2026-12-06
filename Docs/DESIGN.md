# EXODUS: design & architecture

## Pillars

1. **Instantly playable.** You fly and shoot within 5 seconds. Everything else is learned by doing.
2. **Distance = progression.** Concentric regions around the Ark. Each is richer and deadlier than the last, so fights happen between ships of similar power.
3. **Losing hurts, but never too much.** Death drops your *cargo* (which others can loot), never upgrades or the vault.
4. **The search.** Habitable worlds are a tiny fraction of Tier IV+ sectors. Finding one is a server-wide event and is permanent.

## Regions

| Tier | Name | Radius (uu) | Radiation | Signature resources |
|---|---|---|---|---|
| 0 | Ark Haven (safe) | 0–60k | 0 | Iron, Copper (plus Fuel ice everywhere) |
| I | Debris Belt | 60k–150k | 0 | Iron, Copper |
| II | Frontier Expanse | 150k–280k | 1 | Titanium, Silicon |
| III | Shattered Reach | 280k–450k | 2 | Iridium, Plasma |
| IV | Xeno Dominion | 450k–700k | 3 | Xenotech, Quantum |
| V | The Deep Void | 700k+ | 4 | Dark Matter, Void Shards |

These numbers live in `ExoData.cpp`. Hazard Plating level must be at least the radiation level, or the hull takes damage. Stars and black holes add heat and gravity.

## Ship components (11 slots, Mk I–VI)

- Defensive Hull
- Energy Shield
- Weapon Systems
- Missile Pods
- Thrusters
- Aero Frame
- Cargo Bay
- Mining Rig
- Hazard Plating
- Scanner Array
- Hyperdrive

**Recipes.** Each mark costs the two signature resources of a tier. Higher marks need further tiers. The hyperdrive starts at Tier II.

**Ship class.** Class is the sum of levels and drives the ship's colour and look:

| Class | Name |
|---|---|
| < 6 | Scrapper |
| < 14 | Corvette |
| < 24 | Frigate |
| < 34 | Vanguard |
| 34+ | Ascendant |

**Pilot level.** Pilot level (from XP) adds +2% hull and damage per level.

## Networking model

- **Universe.** Generated from `(Seed, SectorX, SectorY)` on every machine. Replicated state is only:
  - the seed
  - depleted asteroid IDs
  - active (looted) ruins
  - discoveries
- **Ships.** `ACharacter` with `UExoMovement` in flying mode.
  - Client prediction is the standard one. Boost and dash use the saved-move compressed flags.
  - Gravity drift is deterministic and applied in `PhysFlying`.
- **Combat.**
  - The server spawns authoritative projectiles that deal damage.
  - Everyone else gets cosmetic copies via an unreliable multicast.
  - The owning client predicts its own bolts.
- **NPCs.** Run only on the server. Movement is replicated and clients smooth it.
- **Loot.** Replicated actors with the contents kept on the server. Pickup goes through `AExoShip::GiveItems`.
- **Persistence.** `UExoSaveGame` on the server holds profiles (by player name), the seed and discoveries.

## Streaming

Sectors are 25,000 uu squares in the galactic (XY) plane.

- Each client keeps a 5×5 grid around its camera.
- The server keeps the same grid around every ship, so asteroid collisions and projectile hits are authoritative.
- New sectors are spawned with a budget of a few per frame. Far ones are destroyed.

## Roadmap

1. **Real art pass.** Replace `ExoVis::AddPart` shapes with modular ship meshes per component mark. Use Niagara for engines and explosions, and a skybox and nebula volumes.
2. **Fleets and clans.**
   - Party up and share kills.
   - Clan vaults.
   - PvP opt-in flags in Tier I.
3. **Battle cruisers.** Capital ships built from late-game resources. They need a crew: players dock into turrets.
4. **Colonies.** Claim a habitable world:
   - Build an outpost (a second safe zone and market).
   - Run resource extractors that need defending.
   - Raid other colonies.
5. **Star system interaction.** Land on planets (a seamless transition to a surface level), plus orbital stations and trading.
6. **Events.** Leviathan migrations, solar storms (radiation spikes), derelict mega-ruins with raid bosses.
7. **Economy.** A player market at the Ark, and a contract board (bounties on other pilots, delivery missions).
8. **Dedicated servers & persistence.** Database-backed profiles instead of SaveGame, and server browsing via OnlineSubsystem/EOS.
