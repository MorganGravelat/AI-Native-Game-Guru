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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. Keep the file names below unchanged.

### `01-SCRUM-38-Timer-ScriptDocumentation.mp4` — Video, ~45 s
**Say:** "One service owns the elapsed time and every state change."
**Show:**
1. Start on the AI chat with the **Reproduction prompt** above. Highlight "Reuse one clock, preserve pause and event ownership."
2. In the IDE open `Private/RunController.cpp`, function `AdvanceRun`. Walk through the three cases in plain words:
   - *Starting*: wait for the start signal, then the 1-second start delay.
   - *Active*: add time, never past the run length.
   - *At zero*: switch once to the boss phase.
3. Scroll to `TryTransition` and highlight the `switch`. Explain: "These are the only allowed moves: Starting → Active, Active → Boss or Lost, Boss → Won or Lost. Anything else is refused, so no state can happen twice."
4. Open `Public/RunController.h` and point at the three events other systems listen to: `OnStateChanged`, `OnTimeChanged` and `OnBossPhaseStarted`, plus **Run → Run Duration Seconds** (180) and **Start Delay Seconds** (1).

**Viewer should see:** One small class that every other system asks for the time, instead of each keeping its own clock.

### `02-SCRUM-38-Timer-ScriptDocumentation.mp4` — Video, ~40 s
**Say:** "The run only starts after the map and the player are ready."
**Show:**
1. In the IDE open `Private/GrantMoneyGameMode.cpp`, function `CheckRunReady`. Explain: "Every 0.1 s it asks: is the map built and does the player have a body? Only then does it call `StartRun`. It gives up with an error after 10 s."
2. In the Editor, open **PlayGame1**. Dock the **Output Log** and search `RunController`.
3. Press **Play** and keep both the game view and the log visible for the first 3 to 4 seconds.

**Viewer should see:** The map appears, then the log shows "RunController: run starting (duration 180 s, start delay 1.0 s)." followed by "RunController: Starting -> Active (elapsed 0.0 s).", and the HUD timer at the top centre starts counting down from 3:00.

### `03-SCRUM-38-Timer-ScriptDocumentation.mp4` — Video, ~25 s
**Say:** "Pausing stops the clock."
**Show:**
1. In PIE, run `GrantMoney.PlayerHealth 100000` so you can't die during the shot.
2. Let the timer run for a few seconds, then press **Escape**. The pause menu opens.
3. Hold for 5 seconds on the HUD timer.
4. Click **Resume** and let it tick a few more seconds.
5. Optional: show the same with a level-up (`GrantMoney.GiveXp 10`). The upgrade screen also freezes the timer.

**Viewer should see:** The timer doesn't move while the menu is open, and carries on from the same number after Resume. Keep the camera on the HUD and the player. No close-ups of slimes emerging.
**Tip:** If Escape ends PIE on your setup, use the PIE toolbar's **Pause** button instead and say so.

### `04-SCRUM-38-Timer-ScriptDocumentation.mp4` — Video, ~30 s
**Say:** "At zero there's exactly one transition, and that's what the boss is built on later."
**Show:**
1. In PIE, run `GrantMoney.PlayerHealth 100000`. Keep the Output Log search on `RunController`.
2. To avoid waiting 3 minutes, press **F8**, search the Outliner for `RunController`, select it, and set **Run → Run Duration Seconds** to about 20 seconds more than the current elapsed time (or just 30 if you're at the start). Press **F8** to go back.
3. Watch the HUD timer reach 0:00.

**Viewer should see:** The timer hits zero and stops, and exactly one log line appears: "RunController: Active -> BossPhase (elapsed … s)." Cut as the boss arrives, as boss combat is Sprint 3.
**Quick alternative:** run `GrantMoney.SkipToBoss` instead. It runs the clock out at once and gives the same single log line.

## Verification handoff

Check start delay/readiness, countdown bounds, pause/resume, and one transition at zero. Boss creation, victory, loss, and full HUD are separate Sprint 3 guides.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
