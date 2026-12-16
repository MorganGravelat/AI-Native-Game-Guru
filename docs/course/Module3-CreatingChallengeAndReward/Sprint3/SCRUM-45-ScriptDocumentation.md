# SCRUM-45 – Readable Gameplay HUD

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 3. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-45 | [SCRUM-24](https://sneakymorgan.atlassian.net/browse/SCRUM-24) | Create the Module 3 gameplay HUD for timer, score, XP, level, and boss state |

**Source:** SCRUM-45-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Module 3 Sprint 3 – Development and Recording Guide

This guide covers SCRUM-45: the placeholder canvas readouts are replaced by **one gameplay HUD** that shows
health, the survival clock, score, level, XP, buffs, the upgrades taken and the boss fight, and that
cooperates with the pause menu, level-up choice, Game Over and Victory screens instead of fighting them for
input. The HUD is built entirely in C++ (UMG widgets created in code), so there is no Blueprint asset to make.

The same Copilot session then went on to finish SCRUM-39 (reward totems). That work is documented in the
updated `SCRUM-39-ScriptDocumentation.md`; this document only covers the parts of it that changed the HUD
(the buff panel's data source, permanent buffs, and the buff toast).

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Part D:** video voice-over script
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** code and tests are committed on branch `SCRUM-45-HUD` (commits `ada819a` "Hud Template for
vertical slice" and `e6b32ac` "Finished hud and tweaks on Totems"). **The first HUD build passed 24
targeted tests** (`GrantMoney.UI` 10/10, plus the buff component and upgrade history tests). After the
SCRUM-39 changes that touched the HUD, **the full suite passed 192/192**. The developer play-tested the HUD
through one yes/no quiz round at 1920×1080 and in a small window and **confirmed every item**. The buff toast
was added after that round and has not been confirmed on its own (§9, Pending).

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading the project's committed source or git history. Not a test. |
| Compiled | UnrealBuildTool finished with `Result: Succeeded`. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world. |
| Developer reported | The developer played it in the Editor and answered the AI's yes/no quiz. |

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-45 | Consolidate the placeholder UI into one readable gameplay HUD: player current/max health, remaining survival time, score, level and XP progress; in BossPhase the phase label and boss health; temporary buff status and remaining time when available. Read values from the existing components and run controller, using their change events and refreshing initial values on bind. Handle player replacement and restart without duplicate widgets or stale subscriptions. Make the level-up choices, pause menu, Game Over and Victory screens cooperate on input focus and visibility; a finished run must not reopen upgrade selection or resume combat through the pause menu. Basic panels, bars, text and buttons with readable contrast. Verify at 1920×1080 and a smaller window, including pause, upgrade selection, death, victory and restart. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| Health current/max, survival time, score, level, XP | `UGameplayHudWidget`: level, red HP bar "cur / max", blue XP bar (top-left); clock (red in the last 10 s) and phase (top-centre); score (top-right) | `UI.GameplayHud.BindingShowsCurrentValuesAtOnce`, `EventsUpdateHealthXpClockAndScore`; developer reported |
| Score | **No score existed.** Developer chose a mix of XP and time: `FRunHudFormat::ComputeScore` = XP × 10 + seconds survived × 5 | `UI.RunHudFormat.ScoreMixesXpAndTime` |
| BossPhase label and boss health | Phase line turns red; "BOSS ARRIVED", spawn diagnostic and a bottom-centre boss health bar (moved over from the old canvas HUD) | Developer reported |
| Buff status and remaining time | BUFFS panel: timed buffs in green with a countdown, permanent totem buffs in gold with only a name; a toast under the clock names the buff and the stat it changed | `UI.GameplayHud.ListsBuffsWithTimeAndUpgradesTaken`, `UI.RunHudFormat.BuffsUpgradesAndPhase`; first round developer reported, toast pending |
| Change events + initial refresh on bind | `BindRun` / `BindPlayer` subscribe to health, stats, level, upgrade, effect and run events, then call the refresh functions at once | `BindingShowsCurrentValuesAtOnce` |
| Player replacement and restart, no duplicates or stale subscriptions | `ARunHUD` owns exactly one widget for its lifetime; the widget unbinds the old player/run before binding a new one, and re-resolves sources when they are gone | `UI.GameplayHud.ReplacedPlayerAndRunLeaveNoStaleSubscriptions`; developer reported one HUD after restart |
| Screens cooperate on focus and visibility | HUD on viewport layer 0 and ignores the mouse; pause menu 50, level-up 60, Game Over/Victory 70 | Developer reported |
| Finished run: no upgrade choice, no resume through pause | `FRunUiPolicy` rules, asked by `AMapCameraPlayerController` before it pauses, unpauses or changes input; pause menu Resume goes through `ResumeFromPauseMenu()` | `UI.RunUiPolicy.*` (3 tests); developer reported |
| Readable contrast; 1920×1080 and a small window | Panels, bars and text built in C++ | Developer reported (both sizes) |

**Related tickets:** SCRUM-39 (reward totems and the effect system the buff panel reads), SCRUM-42/43 (boss
UI), SCRUM-44 (Game Over), SCRUM-36 (levels, XP and upgrades), SCRUM-33 (health).

---

# Part A – Change Report

## Milestone Summary

The old `ARunHUD` drew text straight onto the canvas. It is now a thin owner that creates one
`UGameplayHudWidget` and removes it when it ends. The widget builds its own layout in C++, follows the
player, run controller and boss encounter through their events, and refreshes everything when it binds, so
nothing is blank for a frame. A small set of pure rules (`FRunUiPolicy`) decides which screen may pause,
unpause or take input, so a finished run can't be resumed or interrupted by a level-up. The HUD also lists
the upgrades taken and, after the SCRUM-39 work, the totem buffs and a short toast when one is gained.

## Files Created

| File | Purpose |
|---|---|
| `Public/GameplayHudWidget.h` / `Private/GameplayHudWidget.cpp` | The HUD widget: layout built in code, bind/unbind, refresh functions, event handlers, toast. |
| `Public/RunHudFormat.h` / `Private/RunHudFormat.cpp` | Pure text and number rules: score formula, health/XP/level/buff/upgrade/phase text, stat names and magnitudes for the toast. |
| `Public/RunUiPolicy.h` / `Private/RunUiPolicy.cpp` | Pure screen rules: what is terminal, when the pause menu or a level-up may open, when Resume may unpause. |
| `Private/GameplayHudWidgetTests.cpp` | 4 widget tests (bind, events, buffs/upgrades, rebinding). |
| `Private/RunHudFormatTests.cpp` | 3 formatting tests. |
| `Private/RunUiPolicyTests.cpp` | 3 policy tests. |

`TemporaryBuffComponent` (+ tests) was created in the first commit and **deleted** in the second, when the
SCRUM-39 work showed the project already had `UTemporaryEffectComponent` (§6.1).

## Files Modified

| File | Change |
|---|---|
| `Public/RunHUD.h` / `Private/RunHUD.cpp` | Canvas drawing removed; now creates and removes one `UGameplayHudWidget` (`GameplayHudClass`). |
| `Public/MapCameraPlayerController.h` / `.cpp` | Asks `FRunUiPolicy` before pausing/unpausing; `ResumeFromPauseMenu()`, `IsRunFinished()`, `bResultShown`; z-orders for pause (50), level-up (60) and results (70); a late level-up is refused once the run is finished; fixed the level-up screen keeping a stale reference after the player is replaced. |
| `Private/PauseMenuWidget.cpp` | Resume calls the controller's `ResumeFromPauseMenu()` instead of unpausing itself. |
| `Public/UpgradeComponent.h` / `.cpp` | `GetPickedUpgrades()` (pick order with stack counts), `FGrantMoneyPickedUpgrade`, `OnUpgradeChosen` event. |
| `Private/UpgradeComponentTests.cpp`, `Private/Tests/ProgressionTestListener.h` | New `PickedUpgradesListInPickOrderWithStacks` test and listener support. |
| `Public/RunController.h` | Comment only: the score lives in the HUD, derived from XP and elapsed time. |
| `Public/GrantMoneyPlayerCharacter.h` / `.cpp` | First commit added the buff component; second commit removed it again. |
| `Private/BossDebugCommands.cpp` | New `GrantMoney.GiveXp <n>` and `GrantMoney.GiveBuff <seconds>`; later `GrantMoney.GiveFrenzy` and `GrantMoney.GiveTotemBuff` (SCRUM-39). Compiled out of shipping builds. |

---

# Part B – Developer Implementation Guide

## 1. Prerequisites

- Unreal Engine 5.8, Editor **closed** when running `scripts/run_tests.py` (it holds the build output; the
  AI asked the developer to close it several times in this session).
- The run controller, health, stats, level, upgrade and boss encounter systems from earlier tickets.

## 2. Architecture Overview

```
AGrantMoneyGameMode → HUD class = ARunHUD
ARunHUD::BeginPlay → CreateWidget<UGameplayHudWidget> → AddToViewport(0)   (one per HUD, removed in EndPlay)

UGameplayHudWidget
   EnsureLayout()  builds panels, bars and text once, in C++
   ResolveSources() finds the player pawn, ARunController, ABossEncounter, AEnemySpawner (re-checks when gone)
   BindPlayer(Player)  → UHealthComponent, UStatsComponent, ULevelComponent, UUpgradeComponent,
                         UTemporaryEffectComponent events      (unbinds the previous player first)
   BindRun(Run)        → OnTimeChanged, OnStateChanged        (unbinds the previous run first)
   each bind → RefreshAll()  so values show at once
   text and numbers via FRunHudFormat (pure, tested)

AMapCameraPlayerController  (asks FRunUiPolicy first)
   layer 50 pause menu   – not over a level-up, not after the run is finished
   layer 60 level-up     – refused once the run is finished
   layer 70 Game Over / Victory – sets bResultShown; only Restart / Quit leave it
   UPauseMenuWidget Resume → ResumeFromPauseMenu() → refused if finished or a level-up is pending
```

## 3. AI-Assisted Planning

### AI Prompt
The developer's testing and verification rules, "claude will handle documentation externally... only
worry about functionality", and the SCRUM-45 brief verbatim.

### Expected AI Output
Inspection of the existing UI (`RunHUD`, `GameOverWidget`, `PauseMenuWidget`, `LevelUpWidget`), the player
controller, game mode, run controller and the components the HUD must read; then questions for anything
the brief asks for that doesn't exist yet.

### Human Review
The AI found two things the brief asks for that didn't exist, and asked before building:
- **Score:** nothing in the code kept a score (comments said level was the progress readout). The developer
  chose a mix of XP and time. The AI picked the weights (XP × 10 + seconds × 5) and said so; they are two
  constants in `RunHudFormat.h`.
- **Buff durations:** stat modifiers had no durations. The AI built a small timed-buff component. This turned
  out to duplicate SCRUM-39's existing effect system and was removed later (§6.1).

## 4. Step-by-Step Implementation

### Step 1 – Inspect before building
The AI listed the source tree, read `CLAUDE.md` and `Useful.md`, then the four existing UI classes, the
controller, game mode, run controller, `CombatEventsSubsystem`, `StatsComponent`, `HealthComponent`,
`LevelComponent`, `UpgradeComponent`, the pickup classes and the existing tests and console commands.

### Step 2 – Upgrade history
`UUpgradeComponent::GetPickedUpgrades()` and `OnUpgradeChosen`, so the HUD can list what was taken, with ×N
for repeats and "(max)" at a stack limit.

### Step 3 – Pure helpers first
`FRunHudFormat` (score and every piece of HUD text) and `FRunUiPolicy` (screen rules) have no widgets and no
world, so each rule is tested headlessly and only the layout is left to the eye.

### Step 4 – Screen cooperation in the controller
The controller asks `FRunUiPolicy` before pausing, unpausing or changing the input mode, gives each screen
its layer, and remembers once a result screen has been shown. The pause menu's Resume now goes through the
controller.

### Step 5 – Checking the real UMG API
Before writing the widget, the AI read the installed engine's `ProgressBar.h`, `TextBlock.h`, `Border.h`,
`CanvasPanelSlot.h` and `UserWidget.cpp` (`Initialize`) to use the exact setters instead of guessing.

### Step 6 – The widget
`UGameplayHudWidget` builds its layout in `EnsureLayout()`, binds and refreshes as above, and is set to
ignore the mouse. `ARunHUD` was rewritten to own one instance of it.

### Step 7 – Tests
`python scripts/run_tests.py --filter GrantMoney.UI` (first build failed, see §6.3), then
`--skip-build` runs for the buff component and `GrantMoney.Progression.UpgradeComponent`.

### Step 8 – Developer quiz
11 yes/no questions plus a notes field, at 1920×1080 and in a small window. The developer was asked to
restart the Editor first, because a component had been added to the player.

### Step 9 – Follow-ups from the SCRUM-39 work (second commit)
- The buff panel now reads `UTemporaryEffectComponent` (`OnEffectApplied` / `OnEffectEnded`).
- **Toast:** when a buff is gained, a gold line under the clock names it and its stat change, for example
  "Frenzy  Attack Speed +30%", for 3 seconds. Attack interval is shown as "Attack Speed" with the sign
  flipped, so a buff always reads as a positive number.
- **Permanent buffs:** `FormatBuffLine(..., bPermanent)` shows just the name, and the panel draws
  permanent buffs in gold and timed ones in green with a countdown.

## 5. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Scope | "Lets keep going, claude will handle documentation externally for you now... only worry about functionality." |
| Request | "Consolidate the placeholder UI into one readable gameplay HUD..." (full brief) |
| Score and buffs | The AI's question: score source (kills, XP, or skip) and buffs (build a timed-buff API, or hide the panel). |
| Totem feedback | "Plus something in the hud to maybe pop up and say what stat was buffed" (asked during SCRUM-39). |
| Permanent buffs | "Show it on the side bar like it does now but instead of counting it down it just stays there as a permanent random buff." |

## 6. Common Mistakes

### 6.1 Building a buff system that already existed
- **Symptom:** none at first. The HUD's timed-buff component worked and was tested (part of the 24 passing tests).
- **Cause:** when the AI searched for `Buff|Temporary|Duration` for SCRUM-45, it concluded that "stat modifiers have no durations" and that a Temporary Buff pickup existed only as a code comment. SCRUM-39's `UTemporaryEffect` / `UTemporaryEffectComponent` (merged in PR #37 just before) was missed.
- **Fix:** found during SCRUM-39. `TemporaryBuffComponent` and its tests were deleted, and the HUD and test helpers were moved over to the effect system.
- **Lesson:** after a merge, search for the concept as well as the words. Here, "effect" would have found the existing system.

### 6.2 Run the full suite only for a reason
- The AI ran the full `GrantMoney` suite three times during the SCRUM-39 rounds (188, 188, 192), saying the
  round "touched several shared files". `CLAUDE.md` asks for targeted runs, with the full suite only when a
  targeted run fails. Note the reason whenever the wider run is used.

### 6.3 First UI build failed
- `run_tests.py --filter GrantMoney.UI` exited with code 2 on the first build. The AI made four edits and the
  rebuild passed 10/10. The compiler message isn't in the transcript.

### 6.4 Tool slips
- Several edits failed with "No match found" or "Tool 'str_replace' does not exist" and were redone with a
  fresh read of the file. None of them changed the outcome.

## 6A. Designer Setup

- **Nothing to create in the Editor.** `ARunHUD` creates the widget; there is no Blueprint asset.
- **Restyle:** `ARunHUD::GameplayHudClass` can point at a Blueprint child of `UGameplayHudWidget`.
- **Score weights:** `FRunHudFormat::ScorePerXp` (10) and `ScorePerSurvivalSecond` (5).
- **Toast time:** `UGameplayHudWidget::ToastVisibleSeconds` (3 s).
- **Testing commands:** `GrantMoney.GiveXp <n>`, `GrantMoney.GiveBuff <seconds>` (timed +50% move speed, debug
  only), `GrantMoney.GiveTotemBuff [Swiftness|Might|Frenzy|Piercing]`, `GrantMoney.GiveFrenzy`,
  `GrantMoney.PlayerHealth <n>`, `GrantMoney.SkipToBoss`, `GrantMoney.BossHealth <n>`.

## 7. AI Workflow Notes

Manual verification used the yes/no quiz method required by `CLAUDE.md`. Individual answers are not
transcribed here.

## 8. Known Limitations

- **Score is a guess at "a mix of XP and time".** The weights are the AI's and haven't been tuned.
- **The enemy count readout from the old HUD was kept** in the top-centre column. The brief didn't ask for it.
- **Layout is code, not a designer asset.** Moving things means editing `EnsureLayout()` or making a Blueprint child.
- **Nothing in play grants a timed buff now.** Totems give permanent buffs (SCRUM-39), so the green countdown
  rows only appear through `GrantMoney.GiveBuff` until a timed source (the planned rare enemy drop) exists.

## 9. Verification

### Performed

| Test | Action | Result | Kind |
|---|---|---|---|
| UI build | `run_tests.py --filter GrantMoney.UI` | Failed once (exit code 2), then succeeded | Compiled |
| UI suite | `GrantMoney.UI` | **10/10** | Automation test |
| Buff component and upgrade history | `--skip-build` runs | Passed; 24 targeted tests in total | Automation test |
| After the SCRUM-39 changes | `GrantMoney.UI` (with Effects and Rewards) | Passed | Automation test |
| Full suite (SCRUM-39 rounds) | `--filter GrantMoney` | 188/188, 188/188, then **192/192** | Automation test |
| PIE quiz | 1920×1080 and a small window | **Every item confirmed:** layout readable at both sizes; GiveXp raises XP, level and score, and score grows with time; timed buff row counts down, disappears and refreshes instead of duplicating; upgrade list with ×N; level-up above the HUD, freezes the game and Esc doesn't open pause; pause and Resume; boss phase, BOSS ARRIVED and the boss bar; Game Over with no pause and no level-up over it; Victory with no resume; Restart gives one fresh HUD and pause works again | Developer reported |
| Permanent buffs in the panel (SCRUM-39 round) | Quiz | Confirmed: gold row, name only, no countdown; stays through pause and level-up, gone after restart; `GiveBuff` still green with a countdown | Developer reported |

**What the tests cover:**

| Area | Tests |
|---|---|
| Widget | `UI.GameplayHud.BindingShowsCurrentValuesAtOnce`, `EventsUpdateHealthXpClockAndScore`, `ListsBuffsWithTimeAndUpgradesTaken` (includes permanent buffs and toast text), `ReplacedPlayerAndRunLeaveNoStaleSubscriptions` |
| Formatting | `UI.RunHudFormat.ScoreMixesXpAndTime`, `NumbersRead`, `BuffsUpgradesAndPhase` |
| Screen rules | `UI.RunUiPolicy.OnlyWonAndLostAreTerminal`, `FinishedRunAllowsNoPauseMenuNoUpgradesNoResume`, `RunningGameKeepsNormalFlow` |
| Upgrade history | `Progression.UpgradeComponent.PickedUpgradesListInPickOrderWithStacks` |

### Pending (developer, in the Editor)

| Item | Why |
|---|---|
| The buff toast appears under the clock, names the stat change, and fades after a few seconds | Asked in the first SCRUM-39 quiz, but that round's answers aren't in the transcript, and the later round didn't ask again. |
| HUD at a small window size after the SCRUM-39 changes (gold rows, toast) | The size check was done before those changes. |

## 10. Extension Ideas

- Tune the score weights, or add kills to the score through `UCombatEventsSubsystem`.
- A designer-editable Blueprint child for layout and fonts.
- Icons for buffs and upgrades instead of text rows.
- A timed buff source (rare enemy drop) to use the green countdown rows in real play.

## 11. Source-Control Checkpoint

| Item | Value |
|---|---|
| Jira | SCRUM-45 (with SCRUM-39 follow-ups) |
| Branch | `SCRUM-45-HUD` |
| Commits | `ada819a` Hud Template for vertical slice; `c7bc516` merge of `main`; `e6b32ac` Finished hud and tweaks on Totems |
| PR | Not opened yet at the time of writing |

The AI did not commit; the developer committed.

---

# Part C – AI Workflow Log

**Tool:** Copilot (an AI assistant in VS Code), working on the repository on the developer's PC.

| # | Purpose | Prompt (developer) | Result | Decision | Verification |
|---|---|---|---|---|---|
| 1 | Scope and rules | "claude will handle documentation externally"; testing philosophy | Saved a memory note not to write docs | Accepted | — |
| 2 | Request | SCRUM-45 brief | Read the UI classes, controller, game mode, run controller, components, tests | Accepted | Read from source |
| 3 | Missing pieces | AI asked: score source, buff durations | Developer chose XP-and-time score and a timed-buff API | Developer decided | — |
| 4 | Implementation | (continued) | Upgrade history, buff component, `FRunHudFormat`, `FRunUiPolicy`, controller rules, widget, `ARunHUD` rewrite, tests; UMG API read from engine headers | Accepted | Compiled after one failed build |
| 5 | Targeted tests | (automatic) | UI 10/10; 24 targeted tests in total | Accepted | Automation test |
| 6 | PIE quiz | 11 yes/no items at two sizes | All confirmed | Accepted | Developer reported |
| 7 | SCRUM-39 (same chat) | Totems, readable bar, "something in the hud to maybe pop up and say what stat was buffed" | Found the existing effect system; deleted the duplicate buff component; HUD moved to effects; toast added | Accepted | UI, Effects, Rewards passed; full 188/188 |
| 8 | Permanent buffs | "Instead of counting it down it just stays there as a permanent random buff" | `FormatBuffLine` permanent mode; gold rows | Accepted | Full 192/192; developer reported |

**Where AI helped most:** finding the gaps (no score, no buff durations) before building and asking about
them; splitting the HUD's rules into pure code that can be tested without looking at the screen.

**Where it needed a human:** the score definition, everything about readability at both window sizes, and
catching (indirectly, through SCRUM-39) that the buff system already existed.

---

# Part D – Video Voice-Over Script

## Opening
**SAY:** "Our HUD was debug text on the canvas. Today it becomes one readable HUD that also plays nicely
with every menu in the game."

## Acceptance Criteria
**SAY:** "Health, clock, score, level, XP, buffs and the boss, all live; and once a run is over, nothing
can reopen an upgrade choice or resume combat."

## Engineering Principle
**SAY:** "Keep the rules out of the widget. The score, the text and who may pause are plain functions with
tests. The widget just shows them."

## Step-by-Step Demonstration

### 1. Ask before inventing
- **SAY:** "The ticket asks for a score and buff timers. Neither existed, so the AI asked instead of
  guessing."
- **SHOW:** the quiz question and `ComputeScore`. *(media 02)*

### 2. The rules
- **SAY:** "These few functions decide which screen may pause, unpause or take input."
- **SHOW:** `RunUiPolicy.h`. *(media 03)*

### 3. Bind, then refresh
- **SAY:** "When the HUD binds to a player or run, it unsubscribes from the old one and fills every value
  straight away. Restart a dozen times and there's still exactly one HUD."
- **SHOW:** `BindPlayer`. *(media 04)*

### 4. Tests
- **SHOW:** the `GrantMoney.UI` tests running green in Session Frontend. *(media 05; see Media Capture List)*

### 5. Play it
- **DO:** at 1080p and a small window: GiveXp, level-up, pause, boss, death, victory, restart.
  *(media 06 to 10; step-by-step in the Media Capture List)*

### 6. Buffs
- **SAY:** "Totem buffs are permanent now, so they sit in gold. A timed buff counts down in green, and a
  toast tells you what you just got."
- **SHOW:** `GrantMoney.GiveTotemBuff Frenzy`, then `GrantMoney.GiveBuff 15`. *(media 11)*

## Common Mistakes
**SAY:** "Search for the idea, not just the word. We built a buff system the project already had, because
the search looked for 'buff' and the existing one was called 'effect'."

## Verification Checkpoint
**SAY:** "Tests cover the rules and the bindings. Readability at both sizes was checked by eye."

## Next Milestone
**SAY:** "With the HUD in place, the vertical slice reads like a game from first spawn to Victory."

---

# Media Capture List

Store under `Media/SCRUM-45/` (outside the repository). File names stay fixed so media you already captured still match. Only record what actually happens; if something looks different from what is described here, record it and note it.

**Setup for the gameplay shots:**
1. Open `PlayGame1` (Content/Maps) and press **Play**. Press the backtick key for the console.
2. Type `GrantMoney.PlayerHealth 100000` so the slimes (about 10 seconds to kill you otherwise) don't end the shot. This also makes the health bar read 100000 / 100000. For the layout screenshots, `GrantMoney.PlayerHealth 250` gives a more natural number.
3. **Level-ups pause the game and the upgrade menu covers the HUD.** For HUD screenshots, don't run `GrantMoney.GiveXp` right before capturing. Pick the card first, wait a second, then capture.
4. Where the HUD sits: **top left** level, health bar, XP bar, buffs and upgrades taken. **Top centre** clock, run phase, enemy count and the buff toast. **Top right** score. **Bottom** boss bar during the fight.

---

### `01-branch.png` — Screenshot (replaced: now "the prompt that started it")

**Say:** "Our HUD was debug text on the canvas. Today it becomes one readable HUD that also plays nicely with every menu in the game. Here's what I asked for."

**Show:**
1. Open the AI chat (or a text editor) with **§5 AI Prompts by Stage**.
2. Frame the **Request** row ("Consolidate the placeholder UI into one readable gameplay HUD…") with the **Scope** row above it.
3. If you have the original chat, include the AI's first reply listing the existing UI classes it read (`RunHUD`, `GameOverWidget`, `PauseMenuWidget`, `LevelUpWidget`).

**Viewer should see:** the one-paragraph brief behind the whole HUD.

**Note:** this file name used to be a git-branch screenshot. The name stays the same so the media folder still matches.

---

### `02-score.png` — Screenshot

**Say:** "The ticket asks for a score and buff timers. Neither existed, so the AI asked instead of guessing."

**Show:**
1. Left half: the AI's question from the chat, asking where the score should come from (kills, XP, or skip it) and what to do about buff durations, plus the developer's answer, "a mix of XP and time". If the chat isn't available, use the **Score and buffs** row from §5.
2. Right half: in the IDE, open `Public/RunHudFormat.h` and show `ScorePerXp = 10` and `ScorePerSurvivalSecond = 5`. Then show `ComputeScore` in `Private/RunHudFormat.cpp`.
3. One-line explanation: "Score = XP × 10 + seconds survived × 5. Change these two numbers to retune it."

**Viewer should see:** the AI asking about a design decision, and the answer turned into two clear constants.

---

### `03-ui-policy.png` — Screenshot

**Say:** "These few functions decide which screen may pause, unpause or take input."

**Show:**
1. In the IDE, open `Public/RunUiPolicy.h`.
2. Show the five functions: `IsTerminal`, `CanOpenPauseMenu`, `CanShowLevelUp`, `CanResumeFromPauseMenu`, `ShouldReturnToGameplayAfterLevelUp`.
3. Read two of them out in plain English: "The pause menu can't open over a level-up or after the run is finished." "No level-up choice once the run is over."

**Viewer should see:** the rules for which screen wins, written as plain yes/no functions.

---

### `04-bind-refresh.png` — Screenshot

**Say:** "When the HUD binds to a player or run, it unsubscribes from the old one and fills every value straight away. Restart a dozen times and there's still exactly one HUD."

**Show:**
1. In the IDE, open `Private/GameplayHudWidget.cpp` and scroll to `BindPlayer`.
2. Point at the three parts in order: `UnbindPlayer()` removes the old player's bindings, the `AddUniqueDynamic` lines listen to the new player's health, stats, level, upgrades and effects, then the refresh call fills every value at once.
3. One-line explanation: "Forget the old player, listen to the new one, and show the current numbers at once."

**Viewer should see:** a short, readable bind-then-refresh pattern.

---

### `05-tests-pass.png` — Screenshot

**Say:** "The rules and the bindings have tests the AI wrote, so I don't have to eyeball every number."

**Show:**
1. In the Editor, open **Tools → Session Frontend** (or **Tools → Test Automation**) → **Automation** tab.
2. Type `GrantMoney.UI` in the filter, tick it, and click **Start Tests**.
3. Take the screenshot when it's green, with `GrantMoney.UI.GameplayHud` expanded so names like `BindingShowsCurrentValuesAtOnce` are readable.

**Viewer should see:** the HUD tests passing.

**Note:** record the count you actually get today.

---

### `06-hud-1080p.png` — Screenshot

**Say:** "Everything you need at a glance: health, level and XP on the left, the clock in the middle, the score on the right."

**Show:**
1. In the Play dropdown, choose **New Editor Window (PIE)**. Set the window size to 1920×1080 under **Editor Preferences → Level Editor → Play → New Window Size** (or use a 1080p monitor in full screen).
2. Press Play. Type `GrantMoney.PlayerHealth 250`, then `GrantMoney.GiveXp 10` (one level-up) and pick an upgrade so the upgrades list has an entry. Then `GrantMoney.GiveFrenzy` for a gold buff row.
3. Wait about 20 seconds so the clock and score have moved, a few slimes are around, and you've taken a little damage.
4. Take the screenshot with no menu open.

**Viewer should see:** every HUD element filled in and readable against the ground.

---

### `07-hud-small.png` — Screenshot

**Say:** "And it still fits in a small window."

**Show:**
1. Same as shot 06, but set the New Window Size to something small, for example 1024×576.
2. Same setup steps, same moment in the run.
3. Screenshot. Check that no text is cut off at the edges and the top-centre column doesn't overlap the side panels.

**Viewer should see:** the same HUD, scaled down, nothing cut off.

---

### `08-levelup-pause.mp4` — Video, ~25 s

**Say:** "The HUD stays out of the way of the menus. A level-up pauses the game and can't be skipped with the pause key, and the pause menu works normally afterwards."

**Show:**
1. Setup, then `GrantMoney.GiveXp 10` (exactly one level-up; larger amounts queue several choices). The level-up menu appears over the HUD and the game pauses.
2. Press the pause key (whatever `IA_Pause` is bound to; if it's Esc, record this in **Standalone Game** so Esc doesn't stop PIE). Nothing happens and the level-up stays.
3. Pick a card. The game resumes and the new upgrade appears in the HUD's upgrades list on the left.
4. Press the pause key. The pause menu opens and the HUD phase shows "(paused)". Click **Resume** and play continues.

**Viewer should see:** each screen takes its turn, and the HUD updates with the chosen upgrade.

---

### `09-boss-ui.mp4` — Video, ~20 s

**Say:** "When the boss arrives the HUD changes with it: phase, the arrival message, and a boss health bar."

**Show:**
1. Setup, then `GrantMoney.SkipToBoss`.
2. Hold on the HUD. The clock hits 0, the phase text changes to the boss phase, **BOSS ARRIVED** shows for about 4 seconds, and a boss health bar appears at the bottom with the boss's name.
3. Let the auto-firing weapon hit the boss for a few seconds (stand near it) so the bar visibly drains. `GrantMoney.BossHealth 600` makes the drain quicker to see.

**Viewer should see:** the boss readouts appear on their own and the bar tracks damage.

---

### `10-results-restart.mp4` — Video, ~40 s

**Say:** "Once a run is over, nothing can reopen an upgrade choice or resume combat, and Restart gives you one fresh HUD every time."

**Show:**
1. Play. Without raising health, let the slimes kill you, or `GrantMoney.DamagePlayer`. Game Over appears over the HUD.
2. Press the pause key. Nothing opens.
3. Click **Restart**. The HUD is back at full health, level 1, 0 XP, 3:00, and there's only one HUD (no doubled text).
4. Win once: `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.BossHealth 200`, and stand near the boss until it dies. The Victory screen appears. Click **Restart** and you get one clean HUD again.

**Viewer should see:** both endings lock the game, and each Restart gives exactly one fresh HUD.

---

### `11-buffs-toast.mp4` — Video, ~30 s

**Say:** "Totem buffs are permanent now, so they sit in gold. A timed buff counts down in green, and a toast tells you what you just got."

**Show:**
1. Setup. Find a reward totem on the map and stand next to it until the bar above it fills (it drains if you step away). Totems are placed by **BP_RewardTotemSpawner** when you press Play. They don't appear in Simulate. To find one quickly, press **F8**, type `RewardTotem` in the Outliner, double-click one to fly to it, then press **F8** again and walk there.
2. When the bar fills, a gold toast under the clock names the buff and its stat change for about 3 seconds, and a **gold** row is added to the buff list on the left with no timer.
3. Shortcut if you can't reach a totem: `GrantMoney.GiveTotemBuff Might` (or `Swiftness`, `Frenzy`, `Piercing`) gives the same reward.
4. Type `GrantMoney.GiveBuff 15`. A **green** row with a countdown appears, and a toast shows. Hold until the countdown ends and the row disappears.

**Viewer should see:** permanent buffs in gold, a timed buff counting down in green, and a toast naming each one.

**Note:** in normal play, nothing grants a timed buff yet (§8), so the green row only comes from `GrantMoney.GiveBuff`. Say so if you narrate it. The original session didn't confirm the toast on its own (§9 Pending), so record what actually appears.
