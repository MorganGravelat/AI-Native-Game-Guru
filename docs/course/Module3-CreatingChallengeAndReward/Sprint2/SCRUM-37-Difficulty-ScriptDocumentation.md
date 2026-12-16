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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. Keep the file names below unchanged.

### `01-SCRUM-37-Difficulty-ScriptDocumentation.mp4` — Video, ~45 s
**Say:** "The ramp plumbing already existed. The first job was to inspect it, not rebuild it."
**Show:**
1. Start on the AI chat with the **Reproduction prompt** above on screen. Highlight "Reuse EnemySpawner difficulty fields and elapsed time." If you have the AI's reply, scroll to where it reports that the AtStart/AtEnd fields, the ramp time and the optional curve already exist.
2. Switch to the Editor. Open `Content/Blueprints/BP_EnemySpawner` → **Class Defaults**, and in Details expand the **Difficulty** category. Slowly point at each pair: **Spawn Interval At Start / At End** (3.5 s → 0.75 s), **Batch Size At Start / At End** (1 → 4), **Max Active Enemies At Start / At End** (6 → 30), and **Difficulty Ramp Seconds** (150). Record the values actually shown, as the Blueprint may override the C++ defaults. (If you're not sure this Blueprint is the one the game uses, check the same category on the live spawner in step 3 of shot 03.)
3. In the IDE, open `Private/EnemySpawner.cpp`, function `GetDifficultyAlpha`. Highlight the first two lines: elapsed survival time divided by the ramp time gives a 0-to-1 value. Then show `GetCurrentSpawnInterval`, which blends the At Start and At End values by that 0-to-1 value.

**Viewer should see:** Every "gets harder over time" setting was already there, all driven by the one run clock.

### `02-SCRUM-37-Difficulty-ScriptDocumentation.mp4` — Video, ~35 s
**Say:** "The exponent gives a gentle default without a curve asset."
**Show:**
1. Stay in `GetDifficultyAlpha`. Highlight the `if (DifficultyCurve)` branch: if a designer sets a curve, it wins.
2. Highlight the last line, `FMath::Pow(Linear, DifficultyCurveExponent)`. Explain: "At the halfway point a straight line gives 0.5. Raised to the power 1.6 it gives about 0.33, so the middle of the run stays calmer and the rush comes near the end."
3. Back in `BP_EnemySpawner` → **Class Defaults** → **Difficulty**, point at **Difficulty Curve** (empty) and **Difficulty Curve Exponent** (1.6). Say that 1.0 gives the old straight line.

**Viewer should see:** One small new setting, used only when no curve is set.

### `03-SCRUM-37-Difficulty-ScriptDocumentation.mp4` — Video, ~60 s (cut between moments)
**Say:** "Pacing has to be judged in play."
**Show:**
1. Open **PlayGame1**. Dock the **Output Log** and search `EnemySpawner:`, so each spawn line ("spawned X of Y … Active A / B (difficulty Z%)") is visible.
2. Press **Play**. Run `GrantMoney.PlayerHealth 100000`. Then **F8** → select the player → **StarterWeapon → Weapon → Damage = 0**, so slimes stay alive and the cap fills up.
3. Still ejected, search the Outliner for `Spawner`, select the enemy spawner (not the RewardTotemSpawner), and set **Difficulty → Difficulty Ramp Seconds = 30**. That squeezes the whole ramp into 30 s for the camera. Say so in the voice-over. Press **F8** to go back.
4. **Early (first ~10 s):** slimes appear one at a time, several seconds apart, 9 to 15 m away and never on top of the player. The log shows a low difficulty %.
5. **Late (~30 s on):** batches of several slimes arrive close together, and the log shows 100% and a higher cap.
6. **Cap:** once "Active" reaches the cap, the log lines read "spawned 0 of N … cap: N" and the count stays at the cap until slimes die. (Run `GrantMoney.DamageEnemies 100` to clear them and spawning picks up again.)
7. **Pause:** press **Escape**. The pause menu opens and no new log lines appear. Resume.
8. **Boss phase:** run `GrantMoney.SkipToBoss`. Normal spawning stops (no more `EnemySpawner:` spawn lines) and the boss arrives. Stop recording there, as the boss is a Sprint 3 topic.

**Viewer should see:** Calm start, busy end, a hard cap, a freeze on pause, and a stop at the boss phase. Record the real timings and say they're the untuned defaults.
**Tip:** Escape is the game's pause key. If it ends PIE on your setup instead, use the PIE toolbar's **Pause** button and say so.

## Verification handoff

The historical EnemySpawner suite passed 10/10; the default ease-in and raw interpolation were tested separately. Values such as exponent 1.6 were not yet tuned by real play in the source. Record actual pacing observations.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
