# SCRUM-X11 – Environment Assets: Trees, Rocks, Ruins and Grass

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X11` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

The first real scenery for the levels: nine Meshy models and a crossed-card grass tuft, imported and set up at the developer's request through the live Editor connection, then scattered over the experimental Highlands level in place of its old trees, bushes and rocks.

**Status:** imported, set up and saved in `Content/Environment`. The meshes were checked in Unreal's asset thumbnails. Highlands scatters them, and the scoped Automation tests pass (§10). **Nothing has been seen in play.**

---

# Part A – Change Report

## Assets created (`/Game/Environment/`)

| Folder | Assets |
|---|---|
| `Materials` | `M_EnvironmentProp`: the shared parent material |
| `Trees` | `SM_Tree01`, `SM_Tree02`, with their textures and `MI_` material instances |
| `Rocks` | `SM_Boulder01`, `SM_Boulder02`, `SM_Boulder03`, `SM_RockFormation01`, same |
| `Ruins` | `SM_StoneWall01`, `SM_WallRuin01`, `SM_TowerRuin01`, same |
| `Grass` | `T_GrassTuft01`, `M_GrassCards`, `BP_GrassClump`, `SM_GrassClump` |

The source files are outside the repository, in `C:\Dev\Models\Unpacked`. Each `SM_<name>.fbx` there is the Meshy file resized, with its pivot moved to the middle of the base. The downloads themselves are unchanged.

## Files changed

| File | Change |
|---|---|
| `Public/EnvironmentTypes.h` | New rule settings: Max Count, Count Per Spot, Jitter, Cast Shadow, Cull Distance. New `FEnvironmentLevelRules`: the scenery of one level. |
| `Public/MapEnvironmentPopulator.h`, `.cpp` | `LevelRules`, with the Highlands scenery built in (`MakeHighlandsRules`). A level listed there does not use the shared `Rules`. |
| `Public/EnvironmentPlacer.h`, `.cpp` | Placement can be told which cells are already taken. |
| `Private/MapEnvironmentPopulatorTests.cpp` | New tests (§10). |

No map was edited: the level in `PlayGame1` picks the Highlands scenery up from the code.

---

# Part B – Developer Implementation Guide

## 5. Design decisions

- **Size and pivot are baked in.** Meshy exports every model about 1 m long with the pivot in the center. The copies have real sizes and stand on the ground when dragged into a level.
- **One parent material.** Each model has a material instance of `M_EnvironmentProp`, so a change to the parent reaches all of them. `Boulder01` and `StoneWall01` came with a color texture only; they use a flat normal and a fixed roughness of 0.9. Metallic textures were not imported.
- **Trees collide at the trunk only.** The automatic collision covered the whole tree, leaves included, and would have stopped the player under the branches.
- **Two versions of the grass.** `BP_GrassClump` is two crossed planes, for looking at and hand placing. `SM_GrassClump` is the same shape as one mesh of 4 triangles, for scattering: `AMapEnvironmentPopulator` draws a mesh as cheap instances but spawns one actor per Blueprint.

- **Highlands has its own list.** All levels share one map and one populator, so changing the shared rules would have put these trees in the Desert and Hell too. Those levels and Grassy Plains keep the old scenery.
- **Rules of one level know about each other.** The largest things are placed first, and later rules keep off what is taken, off slopes and away from the player's start (6 cells, 12 m). The shared rules still ignore each other, so the other levels look the same as before.
- **The connectivity check is off here.** It recounts the whole map for every spot. Every solid prop has free cells around it instead.

## 6A. Changing the Highlands scenery

Select the `MapEnvironmentPopulator` in the level → **Environment > Level Rules > Highlands**. The two quick dials:

| Property | Default | What it does |
|---|---|---|
| **Prop Amount** | 0.4 | Share of the trees, rocks and ruins below that is placed. 1 = all, 0 = none. |
| **Ground Cover Amount** | 0.6 | The same for the grass. |

To find good values while playing, type `GrantMoney.Scenery <props> <grass>` in the console, for example `GrantMoney.Scenery 0.2 0.5`. It places the scenery again at once and saves nothing.

For one kind of thing, open **Rules** and its entry. The grass size is **Rules > Grass > Scale** (0.75; 1 = the full 50 cm tuft). **Max Count** sets how many, **Scale Variation** the sizes, **Min Spacing Cells** the free 2 m cells around each. Values changed there are saved in the map and win over the code.

| Rule | Number at amount 1 | Size range | Free cells around |
|---|---|---|---|
| Tower Ruins | 7 | 1.0–1.2 | 16 |
| Wall Ruins | 18 | 0.9–1.1 | 4 |
| Stone Pillars (`SM_StoneWall01`, upright) | 22 | 1.2–1.6 (6–8 m tall) | 4 |
| Huge Rocks (`SM_RockFormation01`) | 24 | 2.0–3.0 (8–12 m wide) | 2 |
| Boulders / Round Boulders / Flat Stones | 60 each | 0.7–1.3 / 0.8–1.6 / 0.7–1.4 | 2 |
| Round Trees / Tall Trees | 260 each | 0.8–1.3 / 1.4 | 1 |
| Grass | about 15,700 tufts | 1.0–2.0 | 0 |

Grass is also multiplied by its Scale. It uses Density 0.45 with three tufts per spot, casts no shadows and is not drawn beyond 90 m.

## 6B. Update: pillars that fall and boulders that roll

Asked for by the developer after playing: a much larger big rock, the square stones upright and able to fall, and a round boulder that can be pushed.

- A scenery rule has **Movement** (Fixed, Push, Knock Over) and **Mesh Rotation** (90° pitch stands the pillar up).
- Instances cannot move, so Push and Knock Over spawn an `APhysicsProp` each. About 33 on the map; they sleep until touched.
- **Boulder:** rolls a little faster than whoever runs into it, up to 1800 cm/s. **Pillar:** falls the way it is pushed when hit at 400 cm/s or more (the player starts at 600); lying down, it can be shoved slowly.
- Only the player moves them. Enemies walk around, or the crowd would have every pillar down in a minute. Enemy shots stop at them.
- A falling pillar passes through characters until it has landed: they cannot be moved by physics, so it would come to rest on their heads. It does no damage.

Files: new `PhysicsProp.h`/`.cpp`, `PhysicsPropTests.cpp`; changed `EnvironmentTypes.h`, `MapEnvironmentPopulator.cpp`, `EnemyProjectile.cpp`, `EnemyBase.cpp`, `GrantMoneyPlayerCharacter.cpp`.
Tests: `Environment.PhysicsProp.PushMath` and `BouldersRollAndPillarsFall`, which pushes the real meshes in a test world. Pushing by the real player has not been tried.

## 7. Sizes and collision

| Mesh | Width × depth × height (m) | Triangles | Collision |
|---|---|---|---|
| `SM_Tree01` | 4.6 × 4.4 × 7.0 | 952 | Trunk capsule, 40 cm radius |
| `SM_Tree02` | 2.2 × 2.5 × 7.0 | 924 | Trunk capsule, 25 cm radius |
| `SM_Boulder01` | 1.5 × 2.0 × 0.35 | 144 | 1 convex hull |
| `SM_Boulder02` | 2.5 × 1.6 × 1.4 | 640 | 1 convex hull |
| `SM_Boulder03` | 1.5 × 1.5 × 1.6 | 308 | 1 convex hull |
| `SM_RockFormation01` | 4.0 × 3.6 × 2.9 | 694 | Up to 4 convex hulls |
| `SM_StoneWall01` | 5.0 × 0.7 × 0.6 | 154 | 1 convex hull |
| `SM_WallRuin01` | 5.0 × 1.9 × 3.4 | 910 | Up to 8 convex hulls |
| `SM_TowerRuin01` | 4.6 × 4.0 × 9.0 | 576 | Up to 8 convex hulls |
| `SM_GrassClump` | 0.5 × 0.5 × 0.5 | 4 | None |

**To scatter one in another level:** add a rule to the `MapEnvironmentPopulator` and set **Mesh**. Turn **Fit To Footprint** off to keep the sizes above; left on, it rescales the mesh to its cell. Turn **Collision** on for trees, rocks and ruins, and leave it off for grass.

## 9. Common mistakes

- **Specks above the grass.** The texture repeated, so its bottom row bled over the top edge. Fixed with X and Y tiling set to **Clamp** on `T_GrassTuft01`.
- **Grass lying on its side.** The first grass mesh was written with the wrong up axis; it was replaced.

## 10. Verification

### Performed

| Check | Result |
|---|---|
| Size and triangle count read back from Unreal for every mesh | As in §7 |
| Both materials compile | Yes |
| Asset thumbnails of the nine models and `SM_GrassClump` | Upright and textured |
| `BP_GrassClump` compiles with warnings treated as errors | Yes |
| All new assets saved | Yes |

| `GrantMoney.Environment`, `Levels`, `Terrain`, `Rewards`, `Portal` | **77 of 77 passed** |
| Time to place all the scenery | 38 ms in the test |

New tests: `Environment.Placer.KeepsOffTakenCells`, `Environment.Populator.HighlandsHasItsOwnScenery`, `Environment.Populator.HighlandsPropsStandClearOnTheGround` (every prop on the ground, none on a slope or at the start, no two solid props on one spot, no grass inside a prop, the full numbers placed, and Plains still on the shared rules).

`Environment.Populator.AmountsScaleTheRules` covers the two dials.

The first test run found that only 232 of 260 round trees fitted; their spacing went from 2 cells to 1.

### Pending: not verified in the Editor

1. Does `BP_GrassClump` stand the right way up when dragged into a level?
2. Can the player walk under the branches and still bump into the trunk?
3. Do the sizes look right next to the player?
4. Does Highlands look full enough, or too crowded to fight in?
5. Is the frame rate still smooth with a big crowd and the grass?
6. Do towers and trees block the camera too much?

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Unpacked and measured the downloads, and chose the sizes. | The developer made the models and the grass picture, and supplied the grass-card steps. |
| 2 | Imported everything and built the materials, collision and grass through the Editor connection. | The developer asked for it and opened the Editor. |
| 3 | Gave Highlands its own scenery list, chose the numbers and spacing, and wrote the tests. | The developer asked for all the assets to replace the old scenery on the experimental level. After seeing it, the developer asked for a much lighter map and slightly smaller grass: the two dials were added, at 0.4 and 0.6, and the grass was made 25% smaller. |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X11\` (outside the repository).

| File | What to record |
|---|---|
| `01a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` | The Content Browser on `Content/Environment/Trees`, `Rocks` and `Ruins`. |
| `02a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` | `M_GrassCards` open in the Material Editor. |
| `03a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` | `SM_Tree01` open with **Collision > Simple Collision** shown: the capsule on the trunk. |
| `02b-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` | `Private/MapEnvironmentPopulator.cpp`: `MakeHighlandsRules`. |
| `04-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.mp4` | Highlands with the new scenery: `GrantMoney.Highlands`, run from the start through grass, trees and a ruin, and bump into a trunk. |
