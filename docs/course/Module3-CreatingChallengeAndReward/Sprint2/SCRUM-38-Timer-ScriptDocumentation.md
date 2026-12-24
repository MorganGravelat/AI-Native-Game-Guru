# Survival timer and run-state service

## Module 3 Sprint 2 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 2. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-38 | [SCRUM-17](https://sneakymorgan.atlassian.net/browse/SCRUM-17) | Add survival timer and scoring service |

**Source:** SCRUM-31-30-38-42-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Teach one authoritative survival clock, readiness, pause, and the transition event consumed by Sprint 3. The Jira title mentions scoring; the implemented decision removed a separate score line in favor of character-level progression.

## Implementation and actual workflow

### Step 2 – The run controller
`ARunController` holds the state, the start flag and the clock. `AdvanceRun(dt)` is the whole simulation: *Starting* waits for `StartRun` then `StartDelaySeconds`; *Active* adds time (never past the duration), broadcasts `OnTimeChanged` when the whole-second reading changes, and at zero makes the one `Active → BossPhase` transition and fires `OnBossPhaseStarted`. `TryTransition` is the only code that changes the state and allows only `Starting→Active`, `Active→BossPhase|Lost`, `BossPhase→Won|Lost`; so no state can be entered twice. `RequestWin` and `RequestLoss` are the hooks for the boss and the player's death. `Tick` calls `AdvanceRun` unless the world is paused. There is no score property: it was removed after the first pass once it was clear the character's level will track progress instead.

### Step 7 – Game mode and HUD
`AGrantMoneyGameMode::PrepareRun` uses a placed `ARunController` / `AEnemySpawner` or spawns defaults, then polls (0.1 s, up to 10 s, with an error log if it gives up) until the map is built and the player has a pawn, and calls `StartRun`. The HUD class is `ARunHUD`, and it is also set on the player controller in case the Blueprint game mode saved an older class. `ARunHUD::DrawHUD` draws four centred lines.

### 8.5 Starting the run before the map exists
- **Risk, not hit:** the player is spawned before `ATileMapRenderer::BeginPlay`, so a run started in `HandleStartingNewPlayer` would begin with no ground slabs and the first spawn trace would miss. `IsMapReady()` and the polling in `CheckRunReady` are what prevent it.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect RunController and map/player readiness. Reuse one clock, preserve pause and event ownership, and document level as the progression metric rather than reintroducing a score property. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Keep the file names below unchanged.

### Setup for shots 02–04

- Open **PlayGame1**, dock the **Output Log** and filter it with `RunController`.
- After pressing Play, run `GrantMoney.PlayerHealth 100000` so you can't die mid-shot.

| File | What to record |
|---|---|
| `01a-SCRUM-38-Timer-ScriptDocumentation.png` | The AI chat with the Reproduction prompt. |
| `01b-SCRUM-38-Timer-ScriptDocumentation.png` | `RunController.cpp`, `AdvanceRun`: the start delay, adding time, and switching once at zero. |
| `01c-SCRUM-38-Timer-ScriptDocumentation.png` | `RunController.cpp`, the `switch` in `TryTransition`. |
| `01d-SCRUM-38-Timer-ScriptDocumentation.png` | `RunController.h` showing `OnStateChanged`, `OnTimeChanged`, `OnBossPhaseStarted`, **Run Duration Seconds** (180) and **Start Delay Seconds** (1). |
| `02a-SCRUM-38-Timer-ScriptDocumentation.png` | `GrantMoneyGameMode.cpp`, `CheckRunReady` in frame. |
| `02-SCRUM-38-Timer-ScriptDocumentation.mp4` | Press Play and record the first 3–4 s with game view and log visible: the map appears, the log shows "run starting" then "Starting -> Active", and the HUD timer starts counting down from 3:00. |
| `03-SCRUM-38-Timer-ScriptDocumentation.mp4` | Let the timer run a few seconds, press Escape and hold 5 s on the frozen HUD timer, click **Resume** and let it continue from the same number. Optionally repeat with `GrantMoney.GiveXp 10` (the level-up screen also freezes it). |
| `04-SCRUM-38-Timer-ScriptDocumentation.mp4` | F8 → select `RunController` → set **Run → Run Duration Seconds** to ~20 s past the current time (or run `GrantMoney.SkipToBoss`), F8, and watch the timer hit 0:00 with one log line "Active -> BossPhase". Cut as the boss arrives. |

## Verification handoff

Check start delay/readiness, countdown bounds, pause/resume, and one transition at zero. Boss creation, victory, loss, and full HUD are separate Sprint 3 guides.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
