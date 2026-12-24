# Enemy spawning and combat activation

## Module 3 Sprint 1 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 1. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-31 | [SCRUM-10](https://sneakymorgan.atlassian.net/browse/SCRUM-10) | Create a scalable enemy spawning system around the player |

**Source:** SCRUM-31-30-38-42-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Build placement validation, bounded spawn attempts, active-enemy accounting, and the existing entrance-to-combat completion gate. Timer/difficulty teaching is in Sprint 2; terminal run integration is in Sprint 3. This architecture was implemented together historically. Use the named integrated checkout to demonstrate its dependencies.

## Implementation and actual workflow

### Step 1 – Know when the map is ready
`ATileMapRenderer` builds its tiles, ground slabs and walls in `BeginPlay`, which can run *after* the player is spawned. `IsMapReady()` is false until `BuildMap` finishes. The existing spawn-position code reads only map data, which is why it never needed this.

### Step 3 – Map and placement maths
`FSpawnArena` wraps one registered map and the renderer's transform. `WorldToCell` inverts the transform and rounds (cell `(X, Y)` is centred on local `(X, Y) × 100`). `IsFootprintPlayable(centre, radius)` tests the centre and eight rim points, so a capsule that sticks out past a map edge is rejected. `SampleRingOffset` picks a point in the ring with equal chance per area (it interpolates the *squared* radius).

### Step 5 – Enemy behaviour while emerging
`AEnemyBase::BeginEmergence` sets `bIsEmerging` and starts the component with `GetEmergenceVisual()`. `Tick` returns before chasing or contact damage. `CanBeTargeted()` (alive, not being destroyed, not emerging) replaces the weapon's old "is living" test. Death clears the state and puts the visual back at its normal shape. `ASlimeEnemy` returns its `PlaceholderMesh`.

### Step 6 – The spawner, and its lifecycle
`SpawnBatch` removes dead or removed enemies from its list, then tries `GetCurrentBatchSize()` times, stopping at `GetCurrentMaxActiveEnemies()`. `FindSpawnLocation` samples the ring and runs the three checks per attempt. The capsule check uses a capsule padded by `ClearancePadding`, **made at least as tall as it is wide and raised so its bottom sits where the enemy's bottom will** (see §8.2). The spawned enemy gets the capsule-centre position at ground height + half-height + `GroundClearance`, faces the player, and `BeginEmergence()` is called. `Tick` accumulates game time only while spawning is allowed (the run is *Active*), spawns one batch per due interval (no catch-up bursts — a long frame still spawns only one batch, just a bigger one late in the run) and does nothing while paused.

### 8.2 A padded capsule is never shorter than its radius
- **Symptom:** every spawn attempt was rejected; the test log showed the only overlap was the ground itself.
- **Cause:** the clearance check widened the slime capsule (radius 30 → 35) but kept its half-height at 30. A capsule cannot be shorter than its radius, so the shape became a sphere of radius 35 centred 32 cm up, which dips into the ground.
- **Fix:** give the check capsule a half-height of at least its radius and raise it so its bottom is where the enemy's bottom will be.
- *Real failure during this work; found by logging the overlapping component.*

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Scope this pass to the existing spawner placement, cap, cleanup, and combat-activation interface. Reuse the run service; do not add a second timer or recreate the entrance animation. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located.

**Setup for in-level shots** (in `PlayGame1`):
- Press **Play**, open the console (**`**) and run `GrantMoney.PlayerHealth 100000` so the run does not end.
- For shots 03–04, press **F8**, select the player → **StarterWeapon** → **Weapon → Damage = 0** (shot 03) so the weapon does not do the killing.
- Find the spawner during Play by typing `Spawner` in the **Outliner** search (the game mode creates one if none is placed). If a level-up screen appears, pick any upgrade or retake.
- Changes made during Play reset on Stop. Do not save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-31-Spawner-ScriptDocumentation.png` | The AI chat with the **Reproduction prompt** above, zoomed to be readable. |
| `01b-SCRUM-31-Spawner-ScriptDocumentation.png` | The AI's reply listing what it reused before coding: `ATileMapRenderer`/`IsMapReady`, `AEnemyBase::BeginEmergence`, the run controller. (If the original reply is gone, rerun the prompt as a "list what you would reuse, no code" question.) |
| `01c-SCRUM-31-Spawner-ScriptDocumentation.png` | `Public/EnemySpawnPlacement.h` with **FSpawnArena** and **FEnemySpawnPlacement** in frame. |
| `02a-SCRUM-31-Spawner-ScriptDocumentation.png` | `Private/EnemySpawner.cpp`, function **TryPlaceAt**: the footprint-on-playable-cells check, the ground trace under it and the clearance capsule in frame. |
| `02b-SCRUM-31-Spawner-ScriptDocumentation.png` | In Play, F8, select the spawner: **Details → Spawning** showing **Min Spawn Distance 900, Max Spawn Distance 1500** and **Placement** showing **Max Placement Attempts 12**. |
| `02-SCRUM-31-Spawner-ScriptDocumentation.mp4` | In Play, run into a map corner against the boundary wall and wait ~20 s: new slimes rise only on the floor inside the map. |
| `03-SCRUM-31-Spawner-ScriptDocumentation.mp4` | In Play, F8, select the spawner and set **Difficulty → Max Active Enemies At Start = 3** and **At End = 3**; set weapon damage 0; F8 back. Wait until the HUD enemy count stops at 3, run `GrantMoney.DamageEnemies 1000` so all slimes die, and keep filming ~10 s while new slimes refill the count back to 3. |
| `04a-SCRUM-31-Spawner-ScriptDocumentation.png` | `Public/EnemyBase.h` with **CanBeTargeted** and **IsEmerging** in frame. |
| `04b-SCRUM-31-Spawner-ScriptDocumentation.png` | `Private/EnemyBase.cpp`, function **Tick**: the early return while emerging in frame. |
| `04-SCRUM-31-Spawner-ScriptDocumentation.mp4` | In Play, F8, set the spawner's **Min Spawn Distance = 300**, **Max Spawn Distance = 500**; F8 back and stand still at normal camera distance (optional `slomo 0.5`). A slime rising 3–5 m away is ignored by the orbs and does not move, then starts chasing and gets hit as soon as it has fully risen. |

## Verification handoff

Confirm valid placement at map edges, bounded retries when blocked, cap/refill after death, and the intended targeting/contact-damage activation. The original combined guide reported 100/100 tests; do not present that total as a new standalone spawner run.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
