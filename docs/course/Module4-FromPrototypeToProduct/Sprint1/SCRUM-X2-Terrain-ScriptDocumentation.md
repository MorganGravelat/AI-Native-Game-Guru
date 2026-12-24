# SCRUM-X2 – Blocky Terrain and the Highlands Map

## Module 4 Sprint 1 – Development and Recording Guide

`SCRUM-X2` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the second Module 4 feature: the ground is no longer flat. A level can now be raised into **blocky hills, plateaus, cliffs and ramps** generated in C++ from a seed, and there is a new experimental map, **Highlands**: a generated island with strong hills. The player walks up ramps and jumps single steps; cliffs two steps tall need a ramp. Enemies climb the cliffs. The flat Module 3 map still plays exactly as before unless hills are switched on.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18): `GrantMoney.Terrain` 17 of 17 (all new), `GrantMoney.Levels` 2 of 2 (new), `GrantMoney.Map` 4 of 4 (2 new). Because this feature touches most systems, the whole `GrantMoney` suite was run once: 244 of 245 passed, the one failure being a wrong expectation in a new Levels test (§9.2), which was fixed and rerun. **Nothing has been played in the Editor yet.** How the terrain looks, and how walking, jumping, the camera and the enemies feel on it, is the developer's check: see §10 Pending.

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no player controller and no screen. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X2 | Continue the terrain system: Megabonk-style hills, plateaus, cliffs and elevation made of chunky blocks, on a new experimental main map, without breaking the flat map. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| Heights come from a seed, one whole step per cell, the same every time | `FTerrainHeightField::Generate` (pure) | Test `Terrain.HeightField.SameSeedSameTerrain` |
| Flat tops with cliffs rather than a bumpy field | Rolling terraces plus plateaus `CliffHeightSteps` tall (`PlateauBias`) | Test `Terrain.HeightField.EveryCellIsReachable` (cliffs of 2+ steps on at least 15 of 25 seeds) |
| A flat safe zone around the player start | `SafeZoneRadiusCells` | Test `Terrain.HeightField.SafeZoneIsFlat` |
| Every part of the map can be reached | Ramps (walkable everywhere) or, with ramps off, one-step notches (jumpable everywhere) | Tests `Terrain.HeightField.EveryCellIsReachable` (25 seeds), `Terrain.HeightField.RealMapsAreReachable` (level 1 and Highlands, 8 seeds each) |
| One place answers "how high is the ground here" | `FSpawnArena::GetGroundZAt`, `ATileMapRenderer::GetGroundHeightAt` (both ask the height field) | Tests `Terrain.HeightField.SurfaceHeightFollowsRamps`, `Terrain.World.HighlandsBuildsSolidGround` |
| Drawn as blocks with instanced meshes, no buried blocks, solid for everything | `FTerrainBuilder` | Tests `Terrain.Builder.*` (4); `Terrain.World.HighlandsBuildsSolidGround` traces down onto every playable cell (1,879 of them) and lands within 1 cm of the reported height, ramps included |
| The flat pipeline is untouched; no terrain = Module 3 | `bGenerateTerrain` is off by default; nothing is applied without a selection | Tests `Terrain.World.FlatLevelIsUnchanged`, `Levels.Selection.AppliesToTheMapActors`, and the existing `Map.TileMapRenderer.*` tests unchanged |
| `IsMapReady` only after the terrain is built | The terrain is built inside `BuildMap` before the flag is set | Test `Terrain.World.HighlandsBuildsSolidGround` |
| Boundary wall still fences raised ground and is never climbed | The wall rises `WallHeight` above the tallest ground and keeps `NoClimbTag` | Test `Terrain.World.HighlandsBuildsSolidGround` |
| Player start, enemies, boss, totems, props, drops follow the ground | See §4 "Who asks for the height" | Tests `Terrain.World.SpawnerPlacesEnemiesOnTheHills`, `Terrain.World.DropsLandOnTheGround`, `Terrain.Arena.BossLungeStopsAtCliffs`, `Terrain.Arena.TotemsAndPropsNeedLevelGround` |
| Enemies climb terrain cliffs | The existing climbing (SCRUM-29), unchanged | Test `Terrain.World.EnemyClimbsATerrainCliff` (a chaser climbs a 200 cm cliff built by the real builder and ends standing on top) |
| The camera does not end up inside a hill | `AMapCameraPawn::ComputeTerrainArmLength` | Test `Terrain.Camera.ArmShortensInsteadOfEnteringAHill`. The look: §10 Pending |
| A new Highlands map, registered like any other | `FGeneratedFootprint::GenerateIsland`, `FMapArrays::HighlandsLevel` (100) | Tests `Map.GeneratedFootprint.*` (2) |
| The level is chosen at runtime and survives the reload | `UGrantMoneyLevelSelection` (game instance subsystem), applied in `AGrantMoneyGameMode::InitGame` | Tests `Levels.Selection.*` (2). The real reload: §10 Pending |
| Console commands for recording | `GrantMoney.Highlands`, `SetLevel`, `TerrainSeed`, `Hills`, `TerrainHeights` | Compiled. Not run: §10 Pending |

**Related tickets:** SCRUM-29 (enemy climbing), SCRUM-X1 (the jump that clears one step, and the dash), SCRUM-X3 (the Flyer ignores terrain; the Spitter aims at a ground spot), SCRUM-X5 (levels and portal build on `UGrantMoneyLevelSelection` and `FTerrainTheme`).

---

# Part A – Change Report

## Milestone Summary

Terrain is an optional layer on the existing map pipeline. A pure class turns (seed, settings, playable cells) into one whole height step per cell plus ramp cells, and guarantees the player can reach everything. A builder turns that into instanced cubes: a hidden collision component, coloured tops and cliff faces. `ATileMapRenderer` owns the heights and builds them with the map; `FSpawnArena`, which every placement system already used, now carries the heights, so the spawner, totems, boss, dash and camera all read the ground from one place. A generated island footprint is registered in `FMapArrays` as level 100 (Highlands), and a small game-instance subsystem chooses which level the next map load builds.

## Files Created

| File | Purpose |
|---|---|
| `Public/TerrainTypes.h` | `FTerrainSettings` (how hills are generated) and `FTerrainTheme` (colours, optional real materials). |
| `Public/TerrainHeightField.h`, `Private/TerrainHeightField.cpp` | The heights: generation, ramps, reachability, the height query. Pure. |
| `Public/TerrainBuilder.h`, `Private/TerrainBuilder.cpp` | Height field to cube instances (pure `ComputeInstances`) and to components (`Build`). |
| `Public/GeneratedFootprint.h`, `Private/GeneratedFootprint.cpp` | The Highlands island outline from a seed. Pure. |
| `Public/GrantMoneyLevelDefinition.h` | `FGrantMoneyLevelDefinition`: map number, hills on/off, terrain settings, theme. |
| `Public/GrantMoneyLevelSelection.h`, `Private/GrantMoneyLevelSelection.cpp` | `UGrantMoneyLevelSelection` and the console commands. |
| `Private/TerrainHeightFieldTests.cpp` | 6 tests. |
| `Private/TerrainBuilderTests.cpp` | 4 tests. |
| `Private/TerrainWorldTests.cpp` | 8 tests (renderer, spawner, climbing, drops, lunge, totems and props, camera). |
| `Private/GeneratedFootprintTests.cpp` | 2 tests. |
| `Private/GrantMoneyLevelSelectionTests.cpp` | 2 tests. |

All paths are under `Game/Source/GrantMoney/`.

## Files Modified

| File | Change |
|---|---|
| `MapArrays.h/.cpp` | Level 100 (Highlands): generated footprint stored like a TileGen export; `IsGeneratedMap`, `SetGeneratedMapSeed`, `GetGeneratedMapSeed`. |
| `TileMapRenderer.h/.cpp` | **Terrain** category (`bGenerateTerrain`, `TerrainSettings`, `TerrainTheme`); `GetTerrain`, `HasTerrain`, `GetGroundHeightAt`, `GetCellSurfaceLocation`, `Find`, `GetGroundHeightInWorld`, `ApplyLevelDefinition`; tiles are lifted onto the blocks; the blocks replace the flat collision slabs. |
| `MapBoundaryGenerator.h/.cpp` | Optional terrain: the wall rises `WallHeight` above the tallest ground. |
| `EnemySpawnPlacement.h/.cpp` | `FSpawnArena` carries the terrain: `HasTerrain`, `GetGroundZAt`, `GetCellSurfaceLocation`, `IsLevelGround`, `GetTerrainStepHeight`. |
| `EnemySpawner.cpp` | Probes and checks the ground at the terrain height instead of the tile height. |
| `RewardTotemSpawner.cpp` | Candidates sit on the surface and only on level ground. |
| `BossLunge.h/.cpp` | `ComputeSafeDistance` stops at the foot of a cliff (`bStopAtCliffs`, `MaxRiseSteps`). |
| `DashComponent.cpp` | Passes `bStopAtCliffs = false`: the player's dash keeps its Module 4 behaviour. |
| `GrantMoneyGameMode.h/.cpp` | `InitGame` applies the selected level; the safe start is on the terrain surface. |
| `EnemyBase.h/.cpp` | On terrain, drops go to the ground under the enemy. |
| `MapEnvironmentPopulator.cpp`, `EnvironmentPlacer.h/.cpp` | Props stand on the blocks and skip ramps and cliff edges (`FEnvironmentTerrainFit`). |
| `MapCameraPawn.h/.cpp` | **Camera\|Terrain**: the arm shortens while a hill is in its way. |

## Files Not Changed

No `.uasset` or `.umap`. `PlayGame1.umap` is untouched: the level is switched at runtime. No changes to the weapon, projectiles, pickups' flight, the HUD or the run controller.

---

# Part B – Developer Implementation Guide

## 1. Objective

Give the game varied ground: hills to climb, plateaus to hold, cliffs that separate the player from enemies for a moment, and ramps that connect it all, on a map that is different for every seed.

## 2. Why This System Exists

The Module 3 arena is one flat plane, so every fight looks the same. Megabonk's maps get their character from elevation. This project cannot author maps by hand (no map editor work in the plan), so the hills are generated, and they are blocks because blocks need no art: one engine cube, scaled.

## 3. Prerequisites

- SCRUM-X1: the jump clears 160 cm, so a 100 cm step can be jumped and a 200 cm cliff cannot.
- SCRUM-29: enemies climb any obstacle that is not tagged `GrantMoney.NoEnemyClimb`.
- The map pipeline from Module 2: `FMapArrays`, `ATileMapRenderer`, `FMapBoundaryGenerator`, and `FSpawnArena`.

## 4. Architecture Overview

```
FTerrainSettings (seed, steps, scale, plateaus, ramps)
        │
        ▼
FTerrainHeightField::Generate(map, settings, start cell)      pure
        │   heights + ramp cells, everything reachable
        ├──────────────► FTerrainBuilder::Build ─► hidden collision HISM
        │                                          coloured tops (one HISM per shade)
        │                                          cliff faces (one HISM)
        ▼
ATileMapRenderer::GetTerrain()  ◄── owns it, builds it inside BuildMap
        │
        ▼
FSpawnArena::FromRenderer  ──► Arena.Terrain, Arena.GetGroundZAt(position)
        │
        └─► spawner, totems, boss lunge, dash, camera, props, drops
```

**Height storage.** Each cell has a whole `Height` in steps. A ramp cell also has a direction and its place in the ramp (`RampIndex` of `RampLength`), and rises from `Height + RampIndex / RampLength` to `Height + (RampIndex + 1) / RampLength`. Only `FTerrainHeightField` knows this.

**Generation, in order:**
1. Value noise (a hand-written hash, so a seed gives the same result on every machine) gives rolling ground that rises one step at a time. A second, broader noise marks plateaus, which add `CliffHeightSteps` at once: that is where the cliffs come from.
2. The safe zone: playable cells joined to the start within `SafeZoneRadiusCells` are levelled to the start's height.
3. Reachability. Flood from the start; find the lowest rise the player cannot get up; fix it; repeat. With ramps on, the player must be able to *walk* everywhere: a one-step rise gets a ramp (laid on the low ground if there is room, else cut into the high ground), a taller cliff is first notched down to one step, and a rise with no room for a ramp is levelled. With ramps off, cliffs are only notched until everything can be *jumped* to.

**Who asks for the height:**

| System | What it does on terrain |
|---|---|
| Player start (`AGrantMoneyGameMode`) | Spawns on `GetCellSurfaceLocation` of the safe cell. The heights are generated on first use, because the player is spawned before the map is built. |
| `AEnemySpawner` (and the boss, which spawns through it) | Probes at `GetGroundZAt`; the trace must land within `GroundHeightTolerance` of it. |
| `ABossSlimeEnemy` lunge | Stops at the foot of a cliff; runs up ramps and off ledges. |
| `ARewardTotemSpawner` | Surface height, level ground only (no ramp, no cliff within one cell). |
| `AMapEnvironmentPopulator` | Surface height; a prop's whole footprint must be flat and at one height. |
| `AEnemyBase` drops | Go to the ground under the enemy (it may have died part-way up a cliff). |
| `AMapCameraPawn` | Shortens the arm so the camera stays above the ground. It already trails the player with camera lag, which also smooths height changes. |
| `UDashComponent` | Unchanged: kept on the playable cells, stopped by anything solid, falls off ledges. |
| Boundary wall | `WallHeight` above the tallest ground on the map, still tagged no-climb. |

**Level selection.** Every level loads the same map file. `UGrantMoneyLevelSelection` lives on the game instance, so the choice survives the reload. `AGrantMoneyGameMode::InitGame` runs before any actor begins play and before the player is spawned; it copies the chosen `FGrantMoneyLevelDefinition` onto the renderer (and the populator's level number). With nothing selected it does nothing.

## 5. Design decisions

| Decision | Why |
|---|---|
| Terrain lives in `FSpawnArena` | Every placement system already built an arena from the renderer. Adding the heights there made them all height-aware with one-line changes, and tests can hand-build a terrain. |
| Sloped ramps from tilted cubes, not stairs | The player's step-up height is 45 cm, so stairs would need three risers per step. A cube pitched to the slope is one instance and walks smoothly. Two cells per step is about 27°, under the 44.7° walkable limit. |
| Collision separate from visuals | One hidden component holds every collision box; the coloured components have none. The visible tops can then sit 1.5 cm low where a tile texture is drawn on them, without moving the ground. |
| Tile textures stay on TileGen maps | With hills on, level 1 keeps its tiles: each tile plane is lifted onto its block (tilted on ramps). Highlands has no tiles, so its block tops are the ground. |
| One wall height for the whole map | A wall that followed each cell's height could be jumped from a higher plateau one cell in. |
| The island's shape follows the terrain seed | A new seed gives a new outline as well as new hills, which reads better on camera. The footprint is stored in `FMapArrays` like a TileGen export, so nothing else changes. |
| The boss lunge stops at cliffs, the player dash does not | The boss plans its lunge on the ground. The player can dash in the air above a ledge, where a ground-height rule would cut a valid dash short; the swept movement already stops at anything solid. |
| The selection is a game-instance subsystem with definitions built in C++ | No assets. SCRUM-X5 adds Desert and Hell with `RegisterDefinition`. |
| Highlands is level 100 | Levels 1 and 2 are TileGen exports; 100 leaves room for more. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
The AI read the map pipeline headers, `FSpawnArena`, and every system that places something on the ground, and found that all of them go through `FSpawnArena`.

### Step 2 – The heights as a pure class
`FTerrainHeightField` with `GenerateFromMask` so tests need no map. Noise, safe zone, then the reachability loop.

### Step 3 – The island footprint
`FGeneratedFootprint::GenerateIsland`: a disc with a noisy edge, keep the piece joined to the centre, fill holes. `FMapArrays` stores it for level 100.

### Step 4 – Blocks
`FTerrainBuilder::ComputeInstances` (pure): per cell a collision column, a top band, and a side column only where a neighbour is lower. Ramp cells add a tilted slab.

### Step 5 – The renderer
`GetTerrain` generates and caches; `BuildMap` lifts the tiles, builds the blocks instead of the flat slabs, and passes the terrain to the wall generator.

### Step 6 – Everything that stands on the ground
The arena queries, then one small change per system (table in §4).

### Step 7 – Level selection and console commands
The subsystem, `InitGame`, and five dev commands.

### Step 8 – Tests
21 tests across five new files.

## 6A. Designer / Developer Setup

Nothing is required: `GrantMoney.Highlands` works on the existing `PlayGame1` map.

**To make hills permanent on a level in the Editor (optional):**
1. Open `PlayGame1`, select the **TileMapRenderer** actor.
2. In **Terrain**, tick **Generate Terrain**; the viewport preview rebuilds with hills.
3. Expand **Terrain Settings** and **Terrain Theme** to tune (table in §7).
4. For Highlands instead: set **Map → Level To Render** to `100`, and set the **MapEnvironmentPopulator** actor's **Level To Render** to `100` as well.
5. Save the map only if you want that to be the default level.

**To use real materials later:** on the renderer, **Terrain → Terrain Theme → Top Material / Side Material**. The material must have **Used with Instanced Static Meshes** ticked.

## 7. Tunable values

**`ATileMapRenderer` → Terrain → Terrain Settings** (`FTerrainSettings`):

| Property | Default | Highlands | Meaning |
|---|---|---|---|
| `Seed` | 1337 | 1337 | Same seed, same hills (and, on Highlands, the same island). |
| `StepHeight` | 100 cm | 100 | Height of one step. |
| `MaxHeightSteps` | 4 | 9 | Tallest ground. 0 = flat. |
| `FeatureScaleCells` | 14 | not used | Width of a hill in cells (Terraces style only; Highlands uses Regions, §14). |
| `Roughness` | 0.35 | 0.4 | Fine detail on the hills' outlines. |
| `PlateauBias` | 0.6 | 0.7 | 0 = terraces only; towards 1, more cliff-edged plateaus. |
| `CliffHeightSteps` | 2 | 2 | Height of a plateau's cliff. |
| `SafeZoneRadiusCells` | 4 | 4 | Flat area around the start. |
| `bGenerateRamps` | true | true | Off = reachable by jumping only. |
| `RampLengthCells` | 2 | 2 | Cells per step of rise (2 ≈ 27°). |
| `RampWidthCells` | 2 | 2 | Ramp width where it fits. |

**Terrain Theme** (`FTerrainTheme`): `TopColor` (green), `SideColor` (brown), `HeightTint` 0.10 (tops get lighter per step), `CheckerTint` 0.06, `TopBandThickness` 20 cm, `TopMaterial`, `SideMaterial` (empty).

**`AMapCameraPawn` → Camera → Terrain:** `bAvoidTerrain` true, `TerrainClearance` 60 cm, `MinTerrainArmLength` 150 cm.

**Fixed in code:** `FBossLungeMath::MaxRiseSteps` 0.5; `ATileMapRenderer::TileOverTerrainInset` 1.5 cm; island `Fill` 0.92 and `Irregularity` 0.45 (arguments of `GenerateIsland`).

**Console commands (not in shipping builds):**

| Command | Effect |
|---|---|
| `GrantMoney.Highlands [seed]` | Reloads the map as Highlands. |
| `GrantMoney.SetLevel <n>` | Reloads as registered map `n` (1 = Grassy Plains, 100 = Highlands). 0 = as set up in the Editor. |
| `GrantMoney.TerrainSeed <seed>` | Reloads the current level with different hills. |
| `GrantMoney.Hills <0\|1>` | Reloads the current level with hills off or on (works on level 1). |
| `GrantMoney.TerrainHeights [seconds]` | Draws each cell's height in steps (`R` = ramp) around the player. |

The choice lasts for the play session; stopping Play returns to the Editor's setup.

**Instance counts** were measured on the first, 64 x 64 version of Highlands and have not been re-measured for the 192 x 192 map (expect roughly nine times as many; see §13). The small map, seed 21, from the test run: 1,879 playable cells, 44 of them ramp cells, 1,923 collision instances. Visible instances are one top per cell plus a side only for cells that stand above a neighbour, in at most 14 components (1 collision, 1 sides, 2 shades per height). All are 12-triangle cubes.

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read CLAUDE.md and the Module 4 README. Then read MapArrays, TileMapRenderer, MapBoundaryGenerator and EnemySpawnPlacement, and list every system that places something on the ground and how it finds the ground height today." |
| Plan | "I want Megabonk-style terrain: hills, plateaus and cliffs made of blocks, generated from a seed, one height step per map cell. It must be optional: a level without it plays exactly as now. One place should answer 'how high is the ground here'. Tell me where the heights should live and which files you will touch." |
| Heights | "Write the height generation as a pure class with no UObjects. Settings: step height, max steps, feature scale, roughness, a plateau bias for flat tops with cliffs, and a flat safe zone around the player start. Same seed must give the same result." |
| Reachability | "The player jumps 160 cm, so one 100 cm step is fine and two are not. Guarantee every cell can be reached from the start: add walkable ramps, and with ramps off make everything reachable by one-step jumps. Test it over many seeds." |
| Blocks | "Draw it with instanced engine cubes: grass-coloured tops, dirt-coloured sides. Don't create instances for buried blocks. Collision has to be solid for the player, enemies, projectiles and ground traces. Keep the TileGen tiles on level 1 when hills are on." |
| Systems | "Make everything that stands on the ground follow the terrain: player start, enemy spawner, boss spawn and lunge, totems, props, XP drops, the boundary wall and the camera. Flat levels must not change." |
| Highlands | "Add a new map called Highlands: a generated island on the 64 x 64 grid, registered in MapArrays like the others. I can't make a new map file, so add a way to choose the level at runtime that survives reloading the map, and console commands for it." |
| Verification | "Write tests for every rule, including building the real Highlands map in a test world and tracing down onto every cell, and an enemy climbing a two-step cliff. Run them and every area whose files you changed. Report real numbers and list what you could not check without playing." |

## 9. Common Mistakes

All of these happened during this work.

### 9.1 A later ramp cut off an earlier one
The first version passed 15 of 17 tests. The two failures were the reachability tests: with ramps on, 5 of 25 seeds left ground the player could not walk to (up to 1,898 cells on one seed). The generator kept a running list of reachable cells and never rechecked it, and a new ramp could be laid across the flat cell at the top or foot of an older ramp, blocking it. Fix: the cells at each end of a ramp are marked as landings that no other ramp may use, and reachability is flooded again from scratch after every change.

**Lesson:** a "this is always true" property of generated content needs a test over many seeds. One seed would have passed.

### 9.2 A test that assumed the wrong thing about test worlds
The full-suite run failed one new test: it expected a test world to have no game instance. It has one. The assertion was replaced; no game code changed.

### 9.3 Wall height per cell
The first plan raised each wall segment above its own cell. Reviewing it before the build: a plateau one cell in from a low edge cell would stand close to the wall top. Every segment now rises above the tallest ground on the map.

### 9.4 The cliff rule would have broken the air dash
The player's dash reuses the boss lunge's distance function. Adding "stop at cliffs" there would have cut short a dash started in the air above a ledge. The rule became a parameter that the dash turns off.

### 9.5 Measuring the rise at the wrong point
The lunge's cliff check first compared the ground at the capsule's front with the ground at its centre one step back, which reads a ramp as a cliff for a wide boss. It now compares front with front.

### 9.6 Little triangles flashing on the side of ramps

Seen by the developer while running past a ramp: a dark triangle in the green edge, every two metres. The brown column under each ramp cell pokes into the green band at the cell's low end, and both sides lay in the same plane, so they fought for the same depth.

Fixed in `FTerrainBuilder::ComputeInstances`: on a ramp's open sides the green band ends 0.5 cm and the brown 1 cm inside the cell's edge, so each has its own plane. Sides against the same ramp get no inset, or there would be cracks in the slope. Collision is unchanged. Test: `Terrain.Builder.RampSidesDoNotShareAPlane`. Not yet confirmed on screen.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Terrain` | 17 of 17 |
| `python scripts/run_tests.py --filter GrantMoney.Levels` | 2 of 2 |
| `python scripts/run_tests.py --skip-build --filter GrantMoney` (once, because most areas were touched) | 244 of 245: Audio 4, Boss 25, Combat 33, Effects 12, Environment 3, Map 4, Movement 17, Pickups 29, Progression 13, Rewards 22, Run 28, Terrain 17, UI 12, Weapons 24 all passed; Levels 1 of 2 (§9.2), fixed and rerun above |

New tests:

| Area | Tests |
|---|---|
| `Terrain.HeightField` | `SameSeedSameTerrain`, `HeightsStayInBounds`, `SafeZoneIsFlat`, `EveryCellIsReachable`, `RealMapsAreReachable`, `SurfaceHeightFollowsRamps` |
| `Terrain.Builder` | `FlatGroundHasNoBuriedBlocks`, `RampSlabLiesOnTheSlope`, `TopShadesShowHeight` |
| `Terrain.World` | `HighlandsBuildsSolidGround`, `FlatLevelIsUnchanged`, `SpawnerPlacesEnemiesOnTheHills`, `EnemyClimbsATerrainCliff`, `DropsLandOnTheGround` |
| `Terrain.Arena` | `BossLungeStopsAtCliffs`, `TotemsAndPropsNeedLevelGround` |
| `Terrain.Camera` | `ArmShortensInsteadOfEnteringAHill` |
| `Map.GeneratedFootprint` | `IslandIsOnePieceWithNoHoles`, `HighlandsIsARegisteredMap` |
| `Levels.Selection` | `BuiltInLevelsAndSelection`, `AppliesToTheMapActors` |

### Pending: not verified in the Editor

None of the following has been observed:

- What the terrain looks like: colours, the checker and height tint, the top band, cliff faces, ramps, and whether anything flickers where a tile texture lies on a block.
- The console commands. Their logic is tested through the subsystem; typing them and the map reload are not.
- The player walking up a ramp, jumping a single step, failing to jump a two-step cliff, and falling off a ledge. The climbing test uses an enemy; no test moves the player on terrain.
- The dash on terrain (up a ramp, into a cliff, off a ledge).
- The camera near cliffs: whether the arm shortening is smooth or distracting, and whether hills hide the player.
- Enemies in a real run: slimes climbing cliffs in numbers, the boss spawning and lunging on Highlands.
- Totems and XP orbs on raised ground; pickups flying to the player across height.
- Trees and rocks on Highlands. The AI cannot read which tile IDs the populator's rules in `PlayGame1` use; every Highlands cell has ground ID 1, so only rules that list ID 1 will scatter. **Update:** Highlands now has its own scenery (SCRUM-X11 guide).
- Whether the engine's `BasicShapeMaterial` draws on instanced meshes in a packaged build. In the Editor the engine adds that usage itself; a packaged build may need real materials in the theme.
- Frame rate with the terrain and a full crowd.
- The Editor viewport preview with **Generate Terrain** ticked.

**Developer check (yes/no):**

1. Does `GrantMoney.Highlands` reload into an island with green-topped, brown-sided hills?
2. Does `GrantMoney.Highlands 7` give a visibly different island?
3. Can you walk up a ramp without jumping?
4. Can you jump up one step, and not up a two-step cliff?
5. Do slimes climb the cliffs to reach you?
6. Does the boundary wall keep you in everywhere, including from the highest plateau?
7. Does the camera stay out of the hills without jerking?
8. Do XP orbs and totems sit on the ground on raised areas?
9. After `GrantMoney.SetLevel 1`, is the map exactly the Module 3 flat map?
10. Does `GrantMoney.Hills 1` on level 1 keep the tile textures on top of the hills with no flicker?
11. Does a full run on Highlands reach the boss, and does the boss fight work?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- Enemies do not look for ramps. They walk straight at the player, go around what is quicker to walk around (SCRUM-X3, "Going around obstacles") and climb the rest.
- Ramps are placed only where reachability needs one, so a plateau usually has one way up on foot (and any number of ways down).
- The boss lunge is planned on the ground height; a boss already in the air is not handled specially.
- The safe start is the best safe cell; if a prop blocks it the GameMode uses the next one, which may be just outside the centre of the flat zone.
- The Highlands footprint is one shared array: a second renderer with a different seed in the same world would overwrite it.
- Tile planes on ramps are stretched along the slope.
- Pickups dropped on flat levels still appear exactly where the enemy died (unchanged); only terrain levels move them to the ground.

## 12. Extension Ideas

- Themes per level (sand and rock for Desert, ash and lava for Hell): `FTerrainTheme` on the level definition, used by SCRUM-X5.
- Extra ramps for more routes; ramps that turn.
- Decorative height outside the playable area, so the island stands in a landscape.
- Enemy pathing that prefers ramps for types that cannot climb.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the project rules, the Module 4 plan, the map pipeline and every system that places something on the ground. | The developer chose blocky hills from a seed, and one Module 4 branch. |
| 2 | Found that every placement system builds an `FSpawnArena`, and put the heights there. | None needed. |
| 3 | Wrote the pure height field, the island footprint, the builder, then the renderer changes and one small change per system. | Design choices recorded in §5. |
| 4 | Wrote the selection subsystem, the `InitGame` hook and the console commands. | None needed. |
| 5 | Wrote 21 tests. First build compiled; 15 of 17 Terrain tests passed. | None needed. |
| 6 | Fixed the ramp bug the tests found (§9.1); 17 of 17. | None needed. |
| 7 | Ran the whole suite once; fixed one wrong test expectation (§9.2). | Play checks left to the developer (§10 Pending). |
| 8 | After the developer played Highlands and asked for a much larger level: let generated maps be up to 192 x 192 cells and enlarged Highlands (§13). | Developer asked for the larger map. |
| 9 | The developer compared the map with Megabonk's forest and asked for large sprawling areas instead of many small rises and dips: added the Regions style and a top-down preview picture to check layouts without playing (§14). | Developer chose the look from screenshots. |
| 10 | Doubled Highlands by making its cells 2 m wide instead of adding cells (§15). | Developer asked for twice the size, with wider ramps and areas. |

---

## 13. Update: a much larger Highlands (December 2026)

After playing the first version, the developer asked for the experimental level to be much larger. Highlands is now **192 x 192 cells (192 m across)** instead of 64 x 64, about nine times the area.

**Prompt:** "Everything is looking decent so far, for the multi leveled experimental level can you change things so the level is much larger?"

**What limited the size.** Every map was read through `FGrantMoneyMapData`, whose arrays had rows of exactly 64 cells (the size of a TileGen export). The size was part of the pointer type, so no map could be bigger.

**What changed.**

| File | Change |
|---|---|
| `Public/MapArrays.h` | `MapSize` (64) stays the size of a TileGen export. New `MaxMapSize` (192) is the largest map and the row length of every map view. New `FMapArrays::HighlandsGridSize` (192). |
| `Private/MapArrays.cpp` | Each TileGen export is copied once, on first use, into rows of `MaxMapSize`, so both kinds of map are read the same way. A generated map's storage is `MaxMapSize` square and it builds at its own size. A rebuild clears the storage first, so a smaller map leaves nothing behind. |
| `Public/TerrainTypes.h` | `FFootprintSettings::GridSize` (16 to 192, default 64): the size a generated map is built at. Desert and Hell keep 64. |
| `Public/GrantMoneyLevelDefinition.h`, `Private/GrantMoneyGameMode.cpp` | `RewardTotemCount` on a level definition (0 = the spawner's own 3). |
| `Private/GrantMoneyLevelSelection.cpp` | Highlands: `GridSize` 192, `MaxHeightSteps` 5 → 8, `FeatureScaleCells` 12 → 24, `SafeZoneRadiusCells` 4 → 5, `RewardTotemCount` 12. |
| Test helpers and `GeneratedFootprintTests.cpp` | Test maps declare rows of `MaxMapSize`. New test `Map.GeneratedFootprint.HighlandsIsALargeMap`. |

**Rule for new code:** loop over a map with its `Width` and `Height`, never with a constant.

**Tunable.** To try another size, change `FMapArrays::HighlandsGridSize` (up to 192). Going beyond 192 means raising `FGrantMoneyMapData::MaxMapSize` as well.

**Verification.** Whole `GrantMoney` suite: 402 of 402, including the level-definition test that generates the 192 x 192 terrain and checks every cell can be reached on foot from the start. Not verified in the Editor: how long the larger map takes to build when it loads, the frame rate with about nine times as many blocks, and whether twelve totems and the three-minute run suit a map this size.

**Yes/no checks for the developer**
1. Does `GrantMoney.Highlands` load without a long freeze?
2. Is the island clearly much larger, with ground on several levels?
3. Does the game still run smoothly while looking across the map?
4. Can you find reward totems without a long search?
5. Do enemies still reach you everywhere, including on the highest ground?

---

## 14. Update: large flat areas instead of small bumps (December 2026)

After playing the enlarged map, the developer compared it with the first forest of Megabonk: there, the ground is a few large, sprawling areas at different heights, not many small rises and dips. Highlands now generates that way.

**Prompt:** "The random map generation in megabonk for their main first forest the elevation of their map seed seems a lot more wide for each chunk, our level has many up and down pieces of ground but theirs is much more sprawling for each area and vast... there aren't small up and down areas with bumps like minecraft, it's more like the seed fits these large chunks of map and that is what I want you to do for our map creator."

**The new style.** `FTerrainSettings::Style` chooses between `Terraces` (the first version, still the default, still used by Desert and Hell) and `Regions`:

1. **Areas.** The map is covered by a grid `RegionSizeCells` wide with one site somewhere in each square. Every cell belongs to its nearest site, and the borders are bent by a slow noise, so the cliffs curve.
2. **Levels.** Each area gets a tier: half from a broad noise (the ground rises and falls across the map in a few sweeps) and half its own luck. Its height is tier x `CliffHeightSteps`, so every area is a whole number of cliffs high.
3. **Clean-up.** Two smoothing passes remove one-cell teeth from the cliffs, and any area smaller than about an eighth of a region is folded into the ground beside it.
4. **Slopes.** Every pair of neighbouring areas at different heights is joined by one to three wide slopes, spaced apart. A slope straddles the border: half laid on the lower ground, half cut into the higher.
5. **Backstop.** The original reachability pass still runs last, so every cell is guaranteed walkable even if no slope could be fitted somewhere.

**Files**

| File | Change |
|---|---|
| `Public/TerrainTypes.h` | `ETerrainStyle`; `FTerrainSettings::Style`, `RegionSizeCells` (12 to 96, default 40), `SlopeWidthCells` (2 to 16, default 6). |
| `Public/TerrainHeightField.h`, `Private/TerrainHeightField.cpp` | `GenerateRegionHeights`, `PlaceRegionSlopes`, `TryPlaceSlope`, `LabelFlatAreas`, public `GetFlatAreaSizes`. The old noise code moved unchanged into `GenerateTerraceHeights`. |
| `Public/TerrainPreview.h`, `Private/TerrainPreview.cpp` (new) | `FTerrainPreview`: a top-down picture of a height field, saved as a BMP. |
| `Private/GrantMoneyLevelSelection.cpp` | Highlands uses Regions. New console command `GrantMoney.TerrainPreview`. |
| `Private/TerrainHeightFieldTests.cpp`, `Private/TerrainPreviewTests.cpp` (new) | Five new tests. |

**Highlands values**

| Setting | Value | Effect |
|---|---|---|
| `Style` | Regions | Large flat areas. |
| `CellScale` (level definition, §15) | 2 | Cells are 2 m wide, so the distances below are doubled from the first version. |
| `RegionSizeCells` | 32 | About eight to ten areas on the 192 x 192 island. Larger = fewer, bigger areas. |
| `CliffHeightSteps` | 3 | Every cliff is 3 m: cannot be jumped, enemies climb it in about 4 s. |
| `MaxHeightSteps` | 9 | Four levels of ground: 0, 3, 6 and 9 m. |
| `SlopeWidthCells` | 8 | Slopes are 16 m wide (8 m before §15). |
| `RampLengthCells` | 2 (3 before §15) | Slopes rise 1 m per 4 m (about 14 degrees), so a slope between two levels is 12 m long. |
| `Roughness` | 0.25 | How ragged the cliff lines are. 0 = smooth curves. |

**Checking a layout without playing.** `GrantMoney.TerrainPreview` (in Play) saves a top-down picture of the current level's terrain to `Game/Saved/TerrainPreview/`: lighter green is higher, dark lines are cliffs, sand is a slope, the white dot is the start. The test `Terrain.Preview.WritesHighlandsPictures` writes the same pictures for seeds 1337, 7 and 42 on every run. The AI used these to choose the values above: the first try (`RegionSizeCells` 44, tier mostly from the broad noise) gave only about five areas, with one covering half the island.

**Verification.** Whole `GrantMoney` suite: 407 of 407. The new tests check, over five seeds on a 192 x 192 map, that at least 95% of the flat ground lies in areas of 400 cells or more, that there are at least three levels, that every cell can be walked to, that the terrain is the same for the same seed, that no slope has a break in it and none is single-file, and that Regions has at most a third as many separate areas as Terraces. Not verified in the Editor: how it looks and plays.

**Yes/no checks for the developer**
1. Does `GrantMoney.Highlands` now show a few large flat areas at clearly different heights?
2. Are the cliffs long curving lines rather than scattered blocks?
3. Can you walk between every area by the wide slopes, without jumping?
4. Do enemies reach you on every level (up slopes or climbing cliffs)?
5. Does `GrantMoney.Highlands 7` give a clearly different layout?
6. Does `GrantMoney.TerrainPreview` write a picture that matches what you see from above?

---

## 15. Update: Highlands twice as wide (December 2026)

**Prompt:** "Can you change it so the difficulty and the round timer match up? And also can you double the size of the level that is experimental and generated? I want it to feel more sprawling so wider ramps and areas and do this by overall doubling the size for now."

Highlands is now **384 m across instead of 192 m**, four times the ground. Every flat area, slope and cliff line is twice as wide. Heights are the same.

**How.** The map still has 192 x 192 cells, but each cell is 2 m wide instead of 1 m. Doubling the number of cells would have meant about four times as many blocks and collision boxes; this way the count stays about the same.

| File | Change |
|---|---|
| `Public/GrantMoneyLevelDefinition.h` | New `CellScale` (default 1). Highlands uses 2; the campaign levels keep 1. |
| `Public/TileMapRenderer.h`, `.cpp` | `CellScale`; `GetCellSize()` now depends on it, and everything the renderer places uses it. |
| `Private/EnemySpawnPlacement.cpp`, `MapCameraPawn.cpp`, `MapEnvironmentPopulator.cpp`, `TerrainBuilder.cpp` | Read the level's cell size instead of assuming 100. Props keep their own size and stand further apart. |
| `Private/GrantMoneyLevelSelection.cpp` | `CellScale` 2; `RampLengthCells` 3 to 2. |

| Highlands | Before | Now |
|---|---|---|
| Width of the map | 192 m | 384 m |
| Typical flat area | about 32 m | about 64 m |
| Slope width | 8 m | 16 m |
| Length of a slope between two levels | 9 m | 12 m |
| Steepness of a slope | 18 degrees | 14 degrees |

With `RampLengthCells` left at 3 the slopes would have been 18 m long and only 9 degrees, too flat to slide down with any speed.

**Tunable.** `CellScale` in `MakeDefaultDefinitions` (0.5 to 4). The reward totems stay at 12 (`RewardTotemCount`), so they are further apart.

**A test that needed care.** `Terrain.World.HighlandsBuildsSolidGround` now builds the map with 2 m cells and also checks near each cell's corner. It first reported 64 ramp cells lower than expected. The ground was there: a shorter ray at the same spot, and rays 1 cm up or down the slope, hit it. Only a long ray down the exact centre line of a tilted slab slipped through, a rounding effect in the physics engine. The test now measures a few centimetres off the centre.

**Verification.** Terrain, Map, Levels, Campaign, Run, Camera, Environment, Enemies, Boss and Rewards tests: **205 of 205**. Not verified in the Editor: how it looks and plays, loading time and frame rate.

**Yes/no checks for the developer**
1. Does Highlands feel sprawling, with room to fight on each level?
2. Are the slopes wide, and still steep enough to slide down?
3. Does it load and run as smoothly as before?
4. Can you still find reward totems without a long search?

---

## 16. Update: Taller cliffs (December 2026)

**Prompt:** "I would also like you to work on the verticality of the level before we start filling in assets and populating the environment properly come tomorrow. I want the level to feel taller so the cliffs don't just feel like slight raises in terrain more like the megabonk levels."

| Highlands | Before | Now |
|---|---|---|
| Lowest cliff | 3 m | 8 m (the player is 1.8 m) |
| Levels of ground | 0, 3, 6 and 9 m | 0, 8, 16 and 24 m |
| Tallest single cliff | 9 m | 16 to 24 m, depending on the seed |
| Slope between two levels | 12 m long, 14 degrees | 16 m long, 27 degrees |

**How.** Only numbers in `MakeDefaultDefinitions`: `StepHeight` 100 to 200 cm, `CliffHeightSteps` 3 to 4, `MaxHeightSteps` 9 to 12. The steeper slopes are still easy to walk (the limit is 44 degrees) and give a much faster slide. The generator did not change: for four seeds on a full map, at most 1 of about 34,000 flat cells ended up between two levels.

**What tall ground needed elsewhere**

- Enemies climb 80 cm a second, so 8 m takes ten seconds. One that has climbed for three seconds and is still well below the player now sinks and comes up near them (SCRUM-X3 guide, last section).
- `MaxShadedSteps` 8 to 12 and a weaker `HeightTint` (0.05), so the highest ground is lighter but not white.

**Tunable.** `StepHeight` is the simplest knob: 250 gives 10 m cliffs and 32-degree slopes. The player's jump is 160 cm, so no step can be jumped.

**A test that needed care.** `Terrain.World.HighlandsBuildsSolidGround` now builds the real level settings. It first reported wrong ground near 376 corners: its rays started above the boundary wall and hit the top of that at the edge of the map. They now start just above the ground.

**Verification.** 367 of 367 tests passed for `GrantMoney.Run`, `Enemies`, `Levels`, `Campaign`, `Boss`, `Combat`, `Terrain`, `Map`, `Portal`, `Movement`, `Rewards` and `Weapons`. New: `Terrain.HeightField.HighlandsHasTallCliffsAndWaysUp`.

**Known limit.** The boundary wall rises 3 m above the tallest ground all the way round, so it is now 27 m high (it was 12 m). From low ground near the edge that is a lot of plain wall.

**Yes/no checks for the developer**
1. Do the cliffs feel like cliffs now, from below and from above?
2. Can you always find a slope up without a long detour?
3. Is sliding down a slope fast and fun rather than out of control?
4. Does the camera behave next to a tall cliff?
5. Does the boundary wall bother you?

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint1\SCRUM-X2\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.Highlands` loads the Highlands map; the choice lasts until you stop Play.
- `GrantMoney.PlayerHealth 100000` after each reload so slimes do not end the take.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- For the overview shots: **F8** to leave the player, fly the camera up, **F8** again to return.
- To select the renderer during Play: **F8**, click **TileMapRenderer** in the Outliner.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X2-Terrain-ScriptDocumentation.png` | The **Plan**, **Heights** and **Reachability** prompts from §8 in the AI chat. |
| `01b-SCRUM-X2-Terrain-ScriptDocumentation.png` | The AI's reply saying where the heights live (`FSpawnArena`) and which files it will touch, if you have it. |
| `02a-SCRUM-X2-Terrain-ScriptDocumentation.png` | `Public/TerrainHeightField.h`: the `FTerrainCell` struct and the class comment above `FTerrainHeightField`. |
| `02b-SCRUM-X2-Terrain-ScriptDocumentation.png` | `Private/TerrainHeightField.cpp`, `GenerateFromMask`: the "1. Heights from noise" block with the rolling ground and the plateau lines. |
| `02c-SCRUM-X2-Terrain-ScriptDocumentation.png` | `Private/TerrainHeightField.cpp`, `MakeReachable`: from the "1. A ramp up a one-step rise" comment to the end of the "2. No ramp fits" block. |
| `02d-SCRUM-X2-Terrain-ScriptDocumentation.png` | `Public/EnemySpawnPlacement.h`: `FSpawnArena` with `Terrain`, `GetGroundZAt` and `IsLevelGround`. |
| `02e-SCRUM-X2-Terrain-ScriptDocumentation.png` | `Private/TerrainBuilder.cpp`, `ComputeInstances`: the loop body from "Solid from under the map" to the side-column `if`. |
| `03a-SCRUM-X2-Terrain-ScriptDocumentation.png` | Not playing. Select **TileMapRenderer** in `PlayGame1`: Details panel, **Terrain** category with **Terrain Settings** expanded. |
| `03b-SCRUM-X2-Terrain-ScriptDocumentation.png` | Same selection, **Terrain Theme** expanded (Top Color, Side Color, Height Tint, Checker Tint, Top Band Thickness, the two material slots). |
| `03c-SCRUM-X2-Terrain-ScriptDocumentation.png` | Same selection with **Generate Terrain** ticked: the Editor viewport showing level 1 with hills from above. Untick it afterwards and don't save. |
| `04-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Play on the flat map, type `GrantMoney.Highlands`, and hold on the reloaded island. Then **F8**, fly up for a wide view of the whole island, slow turn, **F8** back. |
| `05-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Seeds: from a high F8 view, `GrantMoney.Highlands 7`, hold; `GrantMoney.Highlands 42`, hold; `GrantMoney.TerrainSeed 1337`, hold. Each reload shows a different island. |
| `06-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Moving on terrain: walk up a ramp and back down; jump up a single step; run at a two-step cliff and jump (does not make it); walk off a ledge and land. |
| `07-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Enemies: stand on a plateau near its cliff edge and let slimes arrive below; hold while they climb the face and come over the top. `slomo 0.5` helps; `slomo 1` afterwards. |
| `08-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Dash and wall: dash up a ramp, dash off a ledge, then go to the highest ground next to the boundary wall and jump at it (stays in). |
| `09-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Camera: walk along the foot of a tall cliff with the cliff behind the camera, then turn the camera a full circle around the player there. |
| `10a-SCRUM-X2-Terrain-ScriptDocumentation.png` | `GrantMoney.TerrainHeights 30`, then **F8** and look down at the area around the player: the height numbers on the cells, with `R` on the ramps. |
| `10b-SCRUM-X2-Terrain-ScriptDocumentation.png` | `show collision` on Highlands from an F8 view: the collision columns and a tilted ramp slab. `show collision` again to turn it off. |
| `11-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Level 1 with hills: `GrantMoney.SetLevel 1` (the flat Module 3 map), hold; `GrantMoney.Hills 1`, hold on the same map with hills and its tile textures on top; `GrantMoney.Hills 0`, flat again. |
| `12-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Live tuning in the Editor (not playing): with **TileMapRenderer** selected and **Generate Terrain** ticked, drag **Max Height Steps** from 4 to 1 and back, then **Plateau Bias** from 0 to 1, then change **Seed**, watching the viewport rebuild. Untick and don't save. |
| `13-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Highlands at its new size: `GrantMoney.Highlands`, run across one flat area to its edge, then slide down a wide slope. Finish with an **F8** view from high up that shows the whole island. |
| `14-SCRUM-X2-Terrain-ScriptDocumentation.mp4` | Taller: `GrantMoney.Highlands`. Stand at the foot of a tall cliff and look up, walk up a slope to the top, look back down, then slide all the way down again. |
