# Escalating enemy pressure and the default ease-in curve

## Module 3 Sprint 2 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 2. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-37 | [SCRUM-16](https://sneakymorgan.atlassian.net/browse/SCRUM-16) | Create a difficulty director that increases enemy pressure over time |

**Source:** SCRUM-31-30-38-42-ScriptDocumentation.md; SCRUM-37-29-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Consume the Sprint 2 survival time to interpolate interval, batch size, and cap. Reuse Sprint 1 placement rules and avoid a second spawner or clock.

## Implementation and actual workflow

`GetDifficultyAlpha()` is 0 at survival time 0 and 1 at `DifficultyRampSeconds`, straight-line interpolated unless `DifficultyCurve` is set (then the straight-line fraction is looked up on the curve and the result, also expected 0..1, is used instead — so a designer can make the ramp start slower, end in a rush, or stair-step, with no C++ change). Survival time comes from the resolved `ARunController`, or from `SetElapsedSecondsOverride` if a test or tool used it; with neither, difficulty stays at 0 (the "AtStart" values), which is also what a disconnected spawner (`bRequireActiveRun` off, no run placed) does forever. `GetCurrentSpawnInterval`, `GetCurrentBatchSize` and `GetCurrentMaxActiveEnemies` each lerp their own "AtStart"/"AtEnd" pair at that alpha (batch size and cap are rounded to the nearest whole enemy).

### Step 1 – Inspect before building (SCRUM-37)
Reading `AEnemySpawner` first showed `SpawnIntervalAtStart/AtEnd`, `BatchSizeAtStart/AtEnd`,
`MaxActiveEnemiesAtStart/AtEnd`, `DifficultyRampSeconds` and an optional `DifficultyCurve` already fully
implemented and tested (from the SCRUM-31/30/38/42 milestone, when the developer asked for the spawner to
"start spawning slowly and speed up as the level goes on" instead of a fixed rate). The single-timer,
no-burst, freeze-on-pause and freeze-in-BossPhase requirements were all already correct by construction
(see the Done-when table above) — nothing to change there.

### Step 2 – The one real gap: a default shape (SCRUM-37)
The only genuinely missing piece was the "begin gently" part: with no curve asset, the ramp was a plain
straight line, which does not read as "gentle" at the very start. `DifficultyCurveExponent` (default 1.6,
only used when `DifficultyCurve` is unset) raises the straight-line fraction to a power: at the ramp's
halfway point, alpha is about 0.33 instead of 0.5 — noticeably gentler through the middle, catching up
to full intensity only near the end. An exponent of 1 keeps the exact old straight-line behaviour.

### 6.2 A pre-existing test needed to be told about the new default
- **Symptom:** `FEnemySpawnerDifficultyRampTest` ("Halfway difficulty") would have started failing —
  it explicitly checks `GetDifficultyAlpha() == 0.5` at the ramp's midpoint, which is only true for a
  straight line, not the new default eased curve.
- **Fix:** that test now pins `DifficultyCurveExponent = 1.0f` first, since it is specifically testing the
  raw interpolation math, not the new default shape; a separate new test
  (`DifficultyEasesInByDefault`) checks the eased default on its own.
- *A deliberate, understood test update, not a silent regression — the test was right before and is still
  right now, just about a narrower thing than "the spawner's default behaviour."*

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Reuse EnemySpawner difficulty fields and elapsed time. Explain or implement the narrow default ease-in shape, maintaining safe placement and single-owner timing. Keep terrain stepping in Sprint 1. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Keep the file names below unchanged.

### Setup for shot 03

- Open **PlayGame1**, dock the **Output Log** and filter it with `EnemySpawner:`.
- Press Play, run `GrantMoney.PlayerHealth 100000`, then F8 → player → **StarterWeapon → Weapon → Damage = 0** so slimes stay alive.
- Still ejected, select the enemy spawner (not the RewardTotemSpawner) and set **Difficulty → Difficulty Ramp Seconds = 30** to squeeze the ramp into 30 s. Press F8 to return.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-37-Difficulty-ScriptDocumentation.png` | The AI chat with the Reproduction prompt and the AI's reply that the At Start/At End fields already exist. |
| `01b-SCRUM-37-Difficulty-ScriptDocumentation.png` | `BP_EnemySpawner` → **Class Defaults**, **Difficulty** category expanded: Spawn Interval (3.5 → 0.75 s), Batch Size (1 → 4), Max Active Enemies (6 → 30), Difficulty Ramp Seconds (150). |
| `01c-SCRUM-37-Difficulty-ScriptDocumentation.png` | `EnemySpawner.cpp` with `GetDifficultyAlpha` and `GetCurrentSpawnInterval` in frame. |
| `02a-SCRUM-37-Difficulty-ScriptDocumentation.png` | `EnemySpawner.cpp`, `GetDifficultyAlpha`: the `if (DifficultyCurve)` branch and the `FMath::Pow(Linear, DifficultyCurveExponent)` line in frame. |
| `02b-SCRUM-37-Difficulty-ScriptDocumentation.png` | `BP_EnemySpawner` → Class Defaults, **Difficulty** category showing **Difficulty Curve** empty and **Difficulty Curve Exponent = 1.6**. |
| `03-SCRUM-37-Difficulty-ScriptDocumentation.mp4` | Gameplay cut between moments: slimes arriving one at a time early (low difficulty % in the log), batches arriving late (100%), the log reading "spawned 0 of N … cap" once the cap fills (`GrantMoney.DamageEnemies 100` clears it), Escape pausing with no new log lines, and `GrantMoney.SkipToBoss` stopping normal spawning as the boss arrives. |

## Verification handoff

The historical EnemySpawner suite passed 10/10; the default ease-in and raw interpolation were tested separately. Values such as exponent 1.6 were not yet tuned by real play in the source. Record actual pacing observations.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
