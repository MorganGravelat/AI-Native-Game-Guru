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

**Before any in-level shot:** press **Play** in `PlayGame1`, press **`** (backtick) and run `GrantMoney.PlayerHealth 100000` so the run does not end in a Game Over while you film. If the level has no placed spawner, the game mode creates one at runtime; either way, during Play you find it in the **Outliner** by typing `Spawner` in its search box. Changes made during Play reset when you stop.

### `01-SCRUM-31-Spawner-ScriptDocumentation.mp4` — Video, ~30 s
**Say:** "I ask AI to reuse the map and enemy interfaces."
**Show:**
1. The AI chat with the prompt from **Reproduction prompt** above pasted in (zoom so it is readable). Point at "Reuse the run service; do not add a second timer or recreate the entrance animation."
2. The AI's reply where it lists what it read and reused before writing code: `ATileMapRenderer` (and `IsMapReady`), `AEnemyBase::BeginEmergence`, the run controller. If you no longer have the original reply, rerun the prompt as a planning question ("list what you would reuse, no code") and show that instead; say on camera that it is a re-run.
3. In the IDE open `Game/Source/GrantMoney/Public/EnemySpawnPlacement.h` and point at the two small classes the spawner is built from: **FSpawnArena** ("which map cells are playable") and **FEnemySpawnPlacement** ("pick a random point in a ring around the player").

**Viewer should see:** the prompt, the AI naming existing classes to reuse, and the placement helpers.

### `02-SCRUM-31-Spawner-ScriptDocumentation.mp4` — Video, ~45 s
**Say:** "Validate the footprint, ground, and clearance before spawning."
**Show:**
1. IDE, `Private/EnemySpawner.cpp`, function **TryPlaceAt**. Walk through the three checks in plain words: the slime's whole circle must be on playable cells (**FSpawnArena::IsFootprintPlayable**), there must be ground under it, and its capsule must not overlap anything. Mention the 8.2 fix: the clearance capsule is never shorter than it is wide, so it no longer dips into the floor.
2. In the Editor, press **Play**, then **F8**, select the spawner in the Outliner and show **Details → Spawning**: **Min Spawn Distance 900**, **Max Spawn Distance 1500**, and **Placement → Max Placement Attempts 12**. Press **F8** to return.
3. Run to a corner of the map, right against the boundary wall, so half the spawn ring lies outside the map. Wait ~20 s while new slimes appear.
4. Optional: open **Window → Output Log**, filter on `EnemySpawner`, and show lines like `spawned 1 of 1 (no valid position: 0, cap: 0). Active 4 / 6`.

**Viewer should see:** slimes rising only on the floor inside the map, never outside the wall or inside props, even when the player stands in a corner.

### `03-SCRUM-31-Spawner-ScriptDocumentation.mp4` — Video, ~45 s
**Say:** "The spawner owns the live cap and replacement."
**Show:**
1. Press **Play**, then **F8**. Select the spawner and in **Details → Difficulty** set **Max Active Enemies At Start = 3** and **Max Active Enemies At End = 3**, so the cap is 3 at every point of the run. Press **F8** to return to the player.
2. Also select the player, **StarterWeapon** component, and set **Weapon → Damage = 0** so the weapon does not do the killing for you.
3. Wait until three slimes are out. Point at the enemy count at the top centre of the HUD: it stops at 3 and no more appear.
4. Open the console and run `GrantMoney.DamageEnemies 1000`. All slimes die.
5. Keep filming ~10 s: new slimes rise again, one batch every few seconds, until the count is back at 3 and stops.
6. Optional: Output Log filtered on `EnemySpawner` shows `Active 3 / 3` and the `cap:` count of skipped spawns.

**Viewer should see:** the count stop at the cap, drop to 0 on the kill, then refill to the cap.
**Tip:** if a level-up screen appears from the XP orbs, pick any upgrade and carry on, or retake.

### `04-SCRUM-31-Spawner-ScriptDocumentation.mp4` — Video, ~40 s
**Say:** "The existing entrance completion controls when combat begins."
**Show:**
1. IDE, `Public/EnemyBase.h`: point at **CanBeTargeted** ("alive, not being removed, not emerging") and **IsEmerging**. In `Private/EnemyBase.cpp` show that **Tick** returns early while the slime is emerging, so it neither chases nor does contact damage.
2. In the Editor, press **Play**, then **F8**. Select the spawner and set **Spawning → Min Spawn Distance = 300** and **Max Spawn Distance = 500**, so new slimes rise inside the weapon's 8 m range. Press **F8** to return. Stand still at normal gameplay camera distance (no close-up; the entrance animation itself belongs to Module 2). Optional: `slomo 0.5`.
3. Film a new slime rising out of the ground 3–5 m away. Point out that the orbs ignore it while it rises (they go to other slimes, or none fire), and it does not move.
4. The moment it has fully risen it starts chasing and the orbs start hitting it.
5. Optional: Output Log filtered on `StarterWeapon` shows the first `fired an orb at SlimeEnemy_…` line only after that slime has finished rising.

**Viewer should see:** a rising slime is left alone, then joins the fight as soon as its entrance finishes.

## Verification handoff

Confirm valid placement at map edges, bounded retries when blocked, cap/refill after death, and the intended targeting/contact-damage activation. The original combined guide reported 100/100 tests; do not present that total as a new standalone spawner run.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
