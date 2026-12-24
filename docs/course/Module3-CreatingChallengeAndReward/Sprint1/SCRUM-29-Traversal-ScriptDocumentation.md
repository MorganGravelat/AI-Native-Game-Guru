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

**Setup for the in-level shot** (in `PlayGame1`):
- Press **Play**, open the console (**`**) and run `GrantMoney.PlayerHealth 100000` so the run does not end.
- Press **F8**, select the player in the **Outliner** → **StarterWeapon** → set **Weapon → Damage = 0** so the orbs do not kill the slimes; press **F8** again.
- The spawner keeps adding slimes 9–15 m away (wanted here). If a level-up screen appears, pick any upgrade or retake.
- Changes made during Play reset on Stop. Do not save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-29-Traversal-ScriptDocumentation.png` | `Public/EnemyBase.h`, the **Enemy\|Traversal** properties in frame: **ClimbSpeed = 80**, **MaxStepHeight = 10**, **MaxWalkableFloorAngle = 58** and **NoClimbTag**. |
| `01b-SCRUM-29-Traversal-ScriptDocumentation.png` | `Private/EnemyBase.cpp`, function **UpdateClimbing**: the call to **FindClimbableObstacle** and the switch to **MOVE_Flying** in frame. |
| `01c-SCRUM-29-Traversal-ScriptDocumentation.png` | `Private/EnemyBase.cpp`, function **StopClimbing** in frame. |
| `01-SCRUM-29-Traversal-ScriptDocumentation.mp4` | Optional. In Play, F8, select a climbing slime and change **Climb Speed** 80 → 300 → 20 so the climb rate changes live. |
| `02a-SCRUM-29-Traversal-ScriptDocumentation.png` | The **AEnemyBase** constructor in `Private/EnemyBase.cpp` with the line `GetCapsuleComponent()->CanCharacterStepUpOn = ECB_Yes;` highlighted. |
| `03-SCRUM-29-Traversal-ScriptDocumentation.mp4` | Before Play, add **+ (Quick Add) → Shapes → Cube**, Scale **X 0.5, Y 10, Z 1.5** (150 cm wall), and a second cube Scale **X 0.5, Y 2, Z 0.5** (50 cm block); press **End** to drop each, near the player start. Play, do the setup, stand 2–3 m behind the wall and let go of the keys: slimes slide up the faces at a steady rate, go over and drop toward you, and pile on each other as more arrive (optional `show collision`, `slomo 0.5`). Then run along the map's boundary wall so slimes bump it: they never climb it. Stop Play and delete both cubes. |

## Verification handoff

Historical EnemyBase test run: 7/7 in the combined milestone; TraversalLimitsApplyToMovement covered configuration. Actual crowd stacking, floor-angle feel, and boundary behavior were pending in that source. Verify them on the real map.

Climbing correction (6.2), branch `SCRUM-8-slime-wall-climb`: `GrantMoney.Combat.EnemyBase` 10/10 passed. New tests:
`ClimbableSurfaceRule`, `ClimbsWallAtSteadySpeed` (a 200 cm wall in a test world: climbs at ClimbSpeed ±20%, ends past the
wall) and `NoClimbTagIsNeverClimbed` (actor and component tag). `GrantMoney.Map` 2/2 passed, including the boundary wall
tag check. `GrantMoney.Boss` 25/25 and `GrantMoney.Combat` 32/32 still pass. The climb's look on the real map is not yet
verified in the Editor.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
