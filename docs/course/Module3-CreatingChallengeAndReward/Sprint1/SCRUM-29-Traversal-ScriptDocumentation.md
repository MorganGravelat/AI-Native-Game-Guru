# Direct pursuit across obstacles and other enemies

## Module 3 Sprint 1 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 1. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-29 | [SCRUM-8](https://sneakymorgan.atlassian.net/browse/SCRUM-8) | Enemies slide up terrain and simple obstacles instead of pathing around them |

**Source:** SCRUM-37-29-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Configure bounded stepping/sliding and crowd stacking on EnemyBase. DifficultyCurveExponent is a separate Sprint 2 lesson.

## Implementation and actual workflow

### Step 3 – Inspect before building (SCRUM-29)
Reading `AEnemyBase` showed pursuit is already plain `ACharacter`/`AddMovementInput`, horizontal only —
no custom vertical movement anywhere. Reading `ATileMapRenderer` showed the generated map is flat (every
playable cell at the same tile height, with a solid boundary wall, 300 cm tall by default); there is no
literal slope/stair geometry today, so "ordinary terrain changes" in practice means obstructions: static
props/walls, and (per the ticket's explicit Megabonk description) other enemies' capsules.

### Step 4 – Reuse the engine's own stepping, do not hand-roll physics (SCRUM-29)
`UCharacterMovementComponent` already has exactly the bounded "step up or slide" behaviour the ticket
describes (step up within `MaxStepHeight`, walk a slope within `WalkableFloorAngle`, slide along anything
steeper/taller — all built in, all already safe against "uncontrolled launches" since no vertical velocity
is ever directly added, only a bounded sweep-tested step). Two new properties on `AEnemyBase` expose and
tune this per the ticket's "expose the traversal limits" requirement, applied every tick the same way
`MoveSpeed` already is, so they can be tuned live:
- `MaxStepHeight` (90 cm): a slime's own capsule is 60 cm tall (`ASlimeEnemy`: 30 cm radius, 30 cm
  half-height); 90 cm clears one slime with margin, so climbing one enemy is itself another valid "step"
  for the one behind it — stacking several is just that same step repeating, not special-cased.
- `MaxWalkableFloorAngle` (58°): a little above the engine's own default (~44.7°, see §8), so standing
  slightly off-centre on a stacked enemy's rounded top does not immediately slide back off, while staying
  far short of a near-vertical wall.
Both are kept comfortably under the boundary wall's height (300 cm) and well short of a 90° wall slope,
which is how "cannot escape the boundary" and "no uncontrolled launches" are satisfied — through the
existing, already-safe engine mechanism, not a new one.

### Step 5 – A real engine default that would have silently defeated this (SCRUM-29)
See §8. Fixed with one line in the constructor.

### 6.1 `ACharacter`'s own constructor turns off stacking by default
- **Symptom:** none visible in code — this would have compiled and run fine, just quietly never let one
  enemy step onto another, no matter how large `MaxStepHeight` was set.
- **Cause:** confirmed by reading the engine's own source
  (`Engine/Private/Character.cpp`, `ACharacter::ACharacter()`):
  `CapsuleComponent->CanCharacterStepUpOn = ECB_No;` — every `ACharacter`'s capsule refuses to be a
  step-up target for another character by default (a sensible default for players, so one cannot casually
  stand on another's head; exactly the opposite of what an enemy swarm needs here).
- **Fix:** `GetCapsuleComponent()->CanCharacterStepUpOn = ECB_Yes;` in `AEnemyBase`'s constructor.
- *Real engine behaviour found by reading engine source before assuming the feature would "just work"
  once `MaxStepHeight` was large enough — not caught by a test first, since nothing was broken to catch;
  caught by checking the actual mechanism instead of only the exposed property.*

### 6.2 Step height is not Megabonk climbing (correction, December 2026)
- **Symptom:** found while setting up the recording. A 50 cm test block was stepped over in one instant
  hop, and anything taller than `MaxStepHeight` (90 cm) was slid along and walked around. The ticket asks
  for Megabonk-style traversal: enemies slowly slide up *any* obstacle in their path, at a steady rate,
  and over the top.
- **Cause:** Steps 4–5 above read "slide up terrain" as the engine's step-up. Step-up is a fixed height
  limit with an instant step, not a climb, so it can never give the slow, any-height climb the ticket
  describes.
- **Fix:** a real climb on `AEnemyBase`, still built on the engine's own movement modes:
  - Each tick, a slightly shrunk copy of the capsule is swept 10 cm toward the target. If it hits
    something too steep to walk on that faces the movement roughly head-on (`IsClimbableSurface`), the
    enemy switches to `MOVE_Flying` (no gravity). Its input is then mostly straight up, at the new
    `ClimbSpeed` (80 cm/s), with a small push into the face; the movement component's own sliding turns
    that into a steady climb.
  - Once the sweep is clear, the enemy leaves the wall moving toward the target and goes back to falling,
    so it carries on over the top. If it drops back against the face, it just climbs again.
  - `MaxStepHeight` drops to 10 cm, only enough to smooth over seams, so real obstacles are climbed.
  - Other enemies count as obstacles, so crowds pile up the same way. `CanCharacterStepUpOn = ECB_Yes`
    (6.1) still matters: it lets a climber stand on top of the enemy it climbed.
  - New `AEnemyBase::NoClimbTag` (`GrantMoney.NoEnemyClimb`) on an actor or component makes it
    unclimbable. `FMapBoundaryGenerator` puts it on the boundary wall, so climbing can never leave the map.
  - Changed files: `EnemyBase.h/.cpp`, `MapBoundaryGenerator.h/.cpp`, `EnemyBaseTests.cpp`,
    `TileMapRendererTests.cpp`.
- *Lesson: check the mechanic against the ticket's described feel, not only against a property that
  sounds like it.*

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect EnemyBase movement and existing collision. Reuse engine stepping/sliding with bounded editable limits. Do not mix this change with the difficulty-ramp implementation. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located.

**Before any in-level shot (today's build has later features that get in the way):**
- Press **Play** in `PlayGame1`, then press **`** (backtick) and run `GrantMoney.PlayerHealth 100000` so the slimes cannot end the run with a Game Over.
- Press **F8** to eject. In the **Outliner** select the player (`GrantMoneyPlayerCharacter…`), click its **StarterWeapon** component and set **Weapon → Damage = 0**, so the orbs stop killing the slimes you want to film. Click back into the viewport and press **F8** again to return to the player.
- Slimes keep arriving from the runtime spawner (9–15 m away); that is what you want here. If a level-up screen appears, pick any upgrade and carry on, or retake.
- Everything you change during Play resets when you stop Play.

### `01-SCRUM-29-Traversal-ScriptDocumentation.mp4` — Video, ~40 s
**Say:** "Use CharacterMovement instead of inventing custom upward physics."
**Show:**
1. In the IDE open `Game/Source/GrantMoney/Public/EnemyBase.h`. Scroll to the **Enemy|Traversal** properties and point at **ClimbSpeed = 80** ("how fast a slime slides up anything in its way, in cm/s"), **MaxStepHeight = 10** ("only small seams are stepped over; anything real is climbed") and **MaxWalkableFloorAngle = 58** ("how steep a surface it can still stand on").
2. Point at **NoClimbTag** and its comment: anything with this tag, like the map boundary wall, is never climbed.
3. Open `Private/EnemyBase.cpp` and show **UpdateClimbing**: when **FindClimbableObstacle** finds a wall straight ahead, the slime switches to the engine's own **MOVE_Flying** movement mode (no gravity) and its input is mostly straight up. Say it in one line: "we don't push the slime upward ourselves; we hand the engine's movement component a mode and a speed."
4. Show **StopClimbing**: when the way ahead is clear again, the slime leaves the wall moving toward the player and goes back to falling, so it carries on over the top.
5. Optional live tweak (~15 s): in Play, press **F8**, select a slime that is climbing (an obstacle from shot 03 helps), and in **Details → Enemy|Traversal** change **Climb Speed** from 80 to 300, then to 20. The climb speeds up and slows down at once. Stop Play to reset.

**Viewer should see:** the three tuning values, the Flying-mode switch in code, and (if recorded) a slime's climb rate change live.
**Note:** the climb is the December 2026 correction in 6.2. Do not show the old 90 cm step-height version as current.

### `02-SCRUM-29-Traversal-ScriptDocumentation.mp4` — Video, ~25 s
**Say:** "The target capsule must allow other characters to step onto it."
**Show:**
1. In the IDE open the engine's `Engine\Source\Runtime\Engine\Private\Character.cpp` (in your UE_5.8 install). Find the constructor **ACharacter::ACharacter** and highlight `CapsuleComponent->CanCharacterStepUpOn = ECB_No;`. Say: "by default the engine stops any character from standing on another one, which is right for players but wrong for a slime swarm."
2. Switch to `Game/Source/GrantMoney/Private/EnemyBase.cpp`, the **AEnemyBase** constructor, and highlight `GetCapsuleComponent()->CanCharacterStepUpOn = ECB_Yes;`.
3. Say what it does today: a slime that climbs another slime can now stand on top of it and keep going, instead of being pushed off.
4. Optional (~5 s): the AI reply or your note in 6.1 where reading the engine source found this default before it caused a bug.

**Viewer should see:** the engine default and the one-line fix side by side.

### `03-SCRUM-29-Traversal-ScriptDocumentation.mp4` — Video, ~60–90 s
**Say:** "Verify it on real geometry."
**Show:**
1. **Before Play**, add a test wall: in the main toolbar click **+ (Quick Add) → Shapes → Cube**. In **Details → Transform → Scale** set **X 0.5, Y 10, Z 1.5** (a 50 cm thick, 10 m long, 150 cm tall wall). Press **End** to drop it to the floor.
2. Add a second cube the same way with **Scale X 0.5, Y 2, Z 0.5** (a 50 cm block) a few metres to one side, and press **End**.
3. Move both near where the player starts (press **Play** once first if you need to see where that is). Ordinary cubes need no tag and no settings: they block by default, so slimes climb them.
4. Press **Play** and do the setup above (player health, weapon damage 0). Walk so a wall stands between you and the slimes, and stop **2–3 m behind it**. Take your hands off the keys.
5. Optional: open the console and type `show collision` to show the capsules, and `slomo 0.5` for a slower climb (`slomo 1` to restore).
6. Film for 30–60 s:
   - a slime reaches the 150 cm wall, slides up its face **at a steady rate** (about 2 s at 80 cm/s), goes over the top and drops down toward you;
   - a slime reaches the 50 cm block and climbs it the same way, just for a shorter time (no instant hop);
   - as more slimes arrive they climb onto each other and pile up against the wall before tipping over.
7. Walk to the edge of the map and run along the 300 cm **boundary wall**, keeping close to it, so slimes chasing you brush and bump into it. They slide along it, but **never climb it** and never leave the map. (It carries `NoClimbTag`; the cubes do not.)
8. Stop Play. **Delete both cubes** (select in the Outliner, press **Delete**) and **do not save the map**.

**Viewer should see:** slow, steady climbs up any height, crowds stacking, and the map boundary never climbed.
**Tip:** record what actually happens; if a slime gets stuck or jitters, keep the clip and note it in the Verification handoff below.

## Verification handoff

Historical EnemyBase test run: 7/7 in the combined milestone; TraversalLimitsApplyToMovement covered configuration. Actual crowd stacking, floor-angle feel, and boundary behavior were pending in that source. Verify them on the real map.

Climbing correction (6.2), branch `SCRUM-8-slime-wall-climb`: `GrantMoney.Combat.EnemyBase` 10/10 passed. New tests:
`ClimbableSurfaceRule`, `ClimbsWallAtSteadySpeed` (a 200 cm wall in a test world: climbs at ClimbSpeed ±20%, ends past the
wall) and `NoClimbTagIsNeverClimbed` (actor and component tag). `GrantMoney.Map` 2/2 passed, including the boundary wall
tag check. `GrantMoney.Boss` 25/25 and `GrantMoney.Combat` 32/32 still pass. The climb's look on the real map is not yet
verified in the Editor.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
