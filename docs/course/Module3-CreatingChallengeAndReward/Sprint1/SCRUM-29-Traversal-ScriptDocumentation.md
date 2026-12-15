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

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect EnemyBase movement and existing collision. Reuse engine stepping/sliding with bounded editable limits. Do not mix this change with the difficulty-ramp implementation. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located.

| File | SAY | SHOW |
|---|---|---|
| `01-SCRUM-29-Traversal-ScriptDocumentation.mp4` | Use CharacterMovement instead of inventing custom upward physics. | MaxStepHeight, floor angle, and movement setup. |
| `02-SCRUM-29-Traversal-ScriptDocumentation.mp4` | The target capsule must allow other characters to step onto it. | CanCharacterStepUpOn and the engine-default correction. |
| `03-SCRUM-29-Traversal-ScriptDocumentation.mp4` | Verify it on real geometry. | Small obstacle, enemy crowd, and map-boundary checks. |

## Verification handoff

Historical EnemyBase test run: 7/7 in the combined milestone; TraversalLimitsApplyToMovement covered configuration. Actual crowd stacking, floor-angle feel, and boundary behavior were pending in that source. Verify them on the real map.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
