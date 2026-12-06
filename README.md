# EXODUS

*Earth is dying. Every survivor has a ship. Somewhere far out in the Deep Void there are a few worlds humanity could live on. Find one.*

EXODUS is a multiplayer space sandbox for **Unreal Engine 5 (C++)**:

- **Open universe.** It's procedural and effectively endless. You'll find asteroid fields, planets, stars, black holes, ancient ruins and wrecks.
- **Mining and looting.** Gather resources and upgrade 11 ship components. Your ship visibly changes as it improves, from a scrappy starter to an "Ascendant".
- **PvE.** Rogue drones, raiders, alien swarmers, hunters, wardens, void leviathans and ruin sentinels.
- **PvP.** Kill another pilot and you can loot the cargo they drop.
- **Safe zone.** Everyone starts at the Ark. Dying costs only the cargo you were carrying. Upgrades and your banked vault are never lost.
- **Distance means danger.** The further you fly from the Ark, the rarer the resources, the harsher the environment (radiation, stellar heat, gravity wells) and the deadlier the enemies. Habitable worlds only exist at Tier IV and beyond, and they're very rare. Think "Minecraft stronghold".

No theory up front: you spawn, aim with the mouse, fly with WASD and shoot rocks.

> **No art assets are needed.** The map, ships, asteroids, planets, effects, input and UI are all built at runtime from C++. It uses the engine's basic shapes and an on-canvas HUD. Clone it, compile and press Play. Every visual goes through one function (`ExoVis::AddPart`), so you can swap in real meshes later.

---

## 1. Build & run

You need Unreal Engine **5.4 or newer** and Visual Studio 2022 with the "Game development with C++" workload. On Mac, use Xcode.

1. Right-click `Exodus.uproject`, then choose **Generate Visual Studio project files**.
   - If your engine isn't 5.4, it'll ask you to switch engine versions. Pick yours.
2. Open `Exodus.sln`, choose **Development Editor / Win64** and **Build**.
   - Or just double-click the `.uproject` and let it compile.
3. When the editor opens, press **Play**.

The project boots into `/Engine/Maps/Entry`, an almost-empty engine map. The game mode builds everything else.

**If the editor complains that it can't find that map:**

1. Do **File → New Level → Empty Level** and save it as `/Game/Maps/Space`.
2. Under **Project Settings → Maps & Modes**, set it as the Editor Startup Map and the Game Default Map.
3. Make sure the GameMode is `ExoGameMode`.

## 2. Multiplayer

**Testing in the editor:**

1. Open the dropdown next to Play and set **Number of Players** to 2 to 4.
2. Set **Net Mode** to **Play As Listen Server**.
3. Press Play. Each window is a separate pilot.

**Over a LAN or the internet (packaged build or standalone):**

- The host runs the game with `?listen` and others connect with `open <host-ip>`. Or use the command line:

```bash
Exodus.exe /Engine/Maps/Entry?listen -log
```

```bash
Exodus.exe <host-ip> -log
```

- Open UDP port 7777 on the host for internet play.
- Dedicated servers need a source-built engine. `ExodusServer.Target.cs` is already included.

The server is authoritative:

- Movement is client-predicted through a custom CharacterMovementComponent. Boost and dash are predicted too.
- Shots are verified on the server.
- The universe is never sent over the network. Every machine regenerates it from a seed, and only changes are replicated (mined asteroids, looted ruins, discoveries).

**Saving.** The server saves pilots and the universe to `Saved/SaveGames/ExodusUniverse.sav` every 30 seconds and when players leave. Pilots are keyed by player name. The world seed is random on first launch. To pin it, set `UniverseSeed` in `Config/DefaultGame.ini` or launch with `?Seed=1234`.

## 3. Controls

| Input | Action |
|---|---|
| Mouse | Aim / steer |
| W A S D | Thrust (forward is where you look) |
| Space / Ctrl (or C) | Up / down |
| Left mouse | Blasters. They also mine asteroids. |
| Right mouse | Homing missiles (needs Missile Pods) |
| Shift | Boost (burns fuel) |
| F | Dash |
| E (hold) | Extract resources from a planet, star or black hole you're close to |
| R | Recall to the Ark (channelled; taking damage cancels it) |
| J | Hyperjump in the direction you're aiming (needs a Hyperdrive) |
| Tab | Hangar: upgrade components while docked |
| M | Galaxy map (mouse wheel zooms) |
| Mouse wheel | Camera distance |
| F1 / H | Help |

Gamepads work too: sticks, triggers, face buttons, and Start/Back for hangar/map.

If mouse pitch feels inverted, set `bInvertY=True` under `[/Script/Exodus.ExoPlayerController]` in `Config/DefaultGame.ini`.

## 4. The loop

1. **Mine.** Shoot asteroids, then fly over the ore to scoop it up. Fuel ice refills your tank.
2. **Bank.** Fly into the Ark's ring. Docking banks your cargo into the vault, repairs and refuels you.
3. **Upgrade.** Press Tab. Every component has Mk I to Mk VI. Higher marks need materials from further out. Each upgrade changes the ship's look: wings, fins, plating, extra engines, gun barrels, missile pods, cargo pods, a hyperdrive ring.
4. **Push out.** Tier I → V. Each tier adds radiation that needs Hazard Plating. Planets and stars hold rarer deposits (hold E). Ruins hold caches guarded by sentinels.
5. **Find a new Earth.** A Mk VI Scanner Array unlocks the **Genesis Scanner**, which points to the nearest habitable world. The first pilot to reach one gets their name on it for everyone, forever (it's saved).

## 5. Tuning

Most numbers live in `Source/Exodus/ExoData.cpp`:

- resources
- zones and their radii
- component recipes
- enemy stats
- the stat formulas

You can change these in `Config/DefaultGame.ini` without recompiling:

- light, glow and starfield (`ExoUniverse`)
- enemy density, autosave interval and seed (`ExoGameMode`)
- mouse settings (`ExoPlayerController`)

**Optional: real glow.** Create a material at `/Game/Exodus/M_ExoGlow`:

1. Set it Unlit or Default Lit.
2. Add a **Vector Parameter named `Color`**.
3. Connect `Color × 20` to Emissive Color.

Engines, bolts, beacons and stars will then really glow and bloom. Without it they use the basic shape material and look flat.

## 6. Code map

See `Docs/DESIGN.md` for the architecture and roadmap.

| File | What |
|---|---|
| `ExoTypes.h` | Enums and replicated/saved structs |
| `ExoData.*` | All game balance |
| `ExoWorldGen.*` | Deterministic sector generation (seed → universe) |
| `ExoUniverse.*` | Replicated world state, sector streaming, lighting, the Ark, effects |
| `ExoSector.*` | One streamed chunk of space (instanced asteroids, bodies, ruins) |
| `ExoShip.*` | Player ship: stats, combat, mining, docking, death, procedural visuals |
| `ExoMovement.*` | Predicted 6DOF flight (boost/dash/gravity) |
| `ExoNPC.*` | Enemy AI |
| `ExoProjectile.*` | Bolts and homing missiles |
| `ExoLoot.*` | Ore, crates, caches |
| `ExoGameMode.*` | Spawning, saves, enemy director |
| `ExoPlayerController.*` | Enhanced Input (built in code), feed, UI modes |
| `ExoHUD.*` | Canvas HUD, radar, hangar, galaxy map |
| `ExoVisuals.*` | Shape-based mesh helper |
| `ExoFx.*` | Explosions and hit effects |
