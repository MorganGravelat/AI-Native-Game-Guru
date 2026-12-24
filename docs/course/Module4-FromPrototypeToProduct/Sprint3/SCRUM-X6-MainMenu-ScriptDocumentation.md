# SCRUM-X6 – Main Menu

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X6` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the sixth Module 4 feature: the demo's entry point. Until now pressing Play dropped the player straight into a run. Now the game opens on a **main menu** drawn over the live level:

| Button | What it does |
|---|---|
| **Play** | Starts the three-level campaign on Grassy Plains. That level is already loaded behind the menu, so the menu just closes and the run starts. |
| **Level Select** | Opens a list built from the level definitions: **Level 1: Grassy Plains**, **Level 2: Desert**, **Level 3: Hell**, and **Highlands (experimental)**. A campaign level starts the campaign from that level; Highlands is played on its own. |
| **Quit** | Closes the game. |

Under the buttons are a controls line (move, jump, dash and pause, read from the keys that are actually mapped) and a version line. The whole menu is built in C++; there is no widget Blueprint.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

> **Behaviour change you will notice first.** Pressing Play in `PlayGame1` no longer starts the run. It shows the main menu, and the run starts when you click **Play** on it. Every Module 3 guide, and every Module 4 guide before this one, assumes that Play goes straight into gameplay.
>
> **To get the old behaviour back for development and recording:** type `GrantMoney.SkipMainMenu 1` in the console. It can be typed in the Editor's **Cmd** box at the bottom of the window *before* pressing Play, and it stays set until you type `GrantMoney.SkipMainMenu 0` or close the Editor. Typed while the menu is up, it closes the menu and starts the run. The permanent switch is **Show Main Menu On Start** in the game mode's Class Defaults (§6A).
>
> For Module 3 re-recordings you want both commands: `GrantMoney.SkipMainMenu 1` (no menu) and, after pressing Play, `GrantMoney.SingleLevel Plains` (the boss's death is Victory again, see the SCRUM-X5 guide).

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18). This feature changes the game mode's run start and the player controller, so the whole `GrantMoney` suite was run at the end: **391 of 391** (378 before this feature, 13 new). **Nothing has been played in the Editor.** What the menu looks like, whether keyboard and gamepad focus behave, whether the level behind it looks right and whether the reload into a chosen level is smooth is the developer's check (§10).

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project or engine source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no player controller, no viewport and no screen. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X6 | Add a main menu to give the demo a proper entry point: Play, level select (including Highlands) and Quit, shown at game start in the same map file, before the run starts. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| A menu built in C++ with a title, Play, Level Select, Quit, a controls hint and a version line | `UMainMenuWidget` (its tree is constructed in `EnsureLayout`, like `UGameplayHudWidget`) | Test `Menu.Widget.BuildsItsTitleButtonsAndLevelListInCode`. The look is the developer's check. |
| The level list comes from the level definitions, with Highlands marked experimental | `FMainMenuLogic::BuildLevelEntries` | Tests `Menu.Logic.LevelListIsTheCampaignThenTheExperimentalLevels`, `Menu.Widget.BuildsItsTitleButtonsAndLevelListInCode` |
| Play starts the campaign on Grassy Plains; a campaign level starts the campaign there; Highlands plays on its own | `UMainMenuWidget::ChoosePlay / ChooseLevel`, `AGrantMoneyGameMode::ApplyMainMenuChoice` (`StartCampaignAt` / `StartSingleLevel`) | Tests `Menu.Widget.ButtonsReportTheRightChoice`, `Menu.GameMode.ChoosingAnotherLevelPointsTheCampaignAtItAndAsksForAReload` |
| Shown once per game session: not after Restart, not after a portal | `FMainMenuSession` on `UGrantMoneyCampaign` (game instance), `FMainMenuLogic::ShouldShowOnStart` | Tests `Menu.Logic.ShownOnTheFirstLoadAndNotAgain`, `Menu.Logic.SessionLivesOnTheCampaignAndOutlivesARestart` |
| While the menu is up the run does not start: no clock, no spawning | `FRunUiPolicy::CanStartRun`, checked in `AGrantMoneyGameMode::CheckRunReady` | Tests `UI.RunUiPolicy.MainMenuHoldsTheRunAndOwnsTheScreen`, `Menu.GameMode.RunWaitsForTheMenuAndStartsWhenItIsDismissed` (12 s held, then started), `Menu.GameMode.DismissingBeforeTheLevelIsReadyStartsItWhenReady` |
| Play on the loaded level needs no reload; another level reloads the map and the menu does not come back | `FMainMenuLogic::NeedsTravel`, `ApplyMainMenuChoice` | Tests `Menu.Logic.OnlyADifferentLevelOrModeNeedsAReload`, `Menu.GameMode.ChoosingAnotherLevelPointsTheCampaignAtItAndAsksForAReload`. The reload itself cannot run in a test. |
| The player cannot move, be hurt or pause behind the menu; the HUD is hidden; the level is a live backdrop | `AMapCameraPlayerController::ShowMainMenu / TickMainMenu`, `ARunHUD::SetGameplayHudVisible`, `UHealthComponent::AddInvulnerability`; the world is never paused | Read from source. Not testable headlessly: the developer's check. |
| A way to skip the menu for development and recording | `bShowMainMenuOnStart` on the game mode, `GrantMoney.SkipMainMenu`; automation tests and headless runs never get a menu | Tests `Menu.Logic.SkipSwitchesAndHeadlessRuns`, `Menu.GameMode.SkipVariableReleasesAHeldRunAndTestsNeverGetAMenu`; all 378 earlier tests still start their runs |
| A way back to the menu | `GrantMoney.MainMenu`; the **M** key on the pause menu and the Game Over / Victory screen; an optional `MainMenuButton` in those two widget Blueprints | Tests `UI.RunUiPolicy.MainMenuHoldsTheRunAndOwnsTheScreen`, `Menu.GameMode.ChoosingAnotherLevelPointsTheCampaignAtItAndAsksForAReload` (the state it leaves). The key, the button and the reload are the developer's check. |
| Mouse, keyboard and gamepad | Ordinary focusable buttons; `UMainMenuWidget::UpdateFocusAndHighlight` | Read from source. The developer's check. |
| A click sound and a menu music slot | `UMainMenuWidget::ClickSound` (defaults to the same `ButtonPress` as the other screens), `AGrantMoneyGameMode::MenuMusic` (empty) | Test `Audio.DefaultSlotsPointAtRealAssets` (the click sound's path). Not heard. |

---

# Part A – Change Report

## Milestone Summary

A widget whose whole tree is made in C++, a small struct of pure rules (when the menu shows, what its level list holds, when a choice needs a reload), one flag on the game-instance campaign so the menu is shown once per session, one early return in the game mode's run-start poll, and the player controller taking the screen while the menu is up. No asset was created or changed: `PlayGame1.umap`, `WBP_PauseMenu` and `WBP_GameOver` were not touched.

## Files Created

| File | Purpose |
|---|---|
| `Public/MainMenuLogic.h`, `Private/MainMenuLogic.cpp` | `FMainMenuLevelEntry`, `FMainMenuSession`, `FMainMenuStartContext`, `EMainMenuStartResult` and `FMainMenuLogic`: the level list, "show on start?", "needs a reload?", the two hint lines, and the `GrantMoney.SkipMainMenu` console variable. No world access. |
| `Public/MainMenuWidget.h`, `Private/MainMenuWidget.cpp` | `UMainMenuWidget` (the menu), `UMainMenuLevelButtonRelay` (tells the menu which level button was pressed) and `UMainMenuHintWidget` (the "M  -  Main Menu" line on the pause and result screens). |
| `Private/MainMenuDebugCommands.cpp` | `GrantMoney.MainMenu` (not in shipping builds). |
| `Private/Tests/MainMenuTestTypes.h` | Test helper: a game mode whose "is the level ready?" answer the test sets. |
| `Private/MainMenuLogicTests.cpp`, `MainMenuWidgetTests.cpp`, `MainMenuGateTests.cpp` | The new tests (area `GrantMoney.Menu`). |

## Files Modified

| File | Change |
|---|---|
| `Public/GrantMoneyGameMode.h`, `.cpp` | `bShowMainMenuOnStart`, `MenuMusic`; `ShouldShowMainMenuFor`, `BeginMainMenuGate`, `ApplyMainMenuChoice`, `StartRunFromMainMenu`, `PrepareReturnToMainMenu`, `ReturnToMainMenu`, `IsMainMenuBlocking`; `HandleStartingNewPlayer` decides the hold before `PrepareRun`; `CheckRunReady` returns early while held; `IsRunReady` is now virtual (for the test game mode). |
| `Public/MapCameraPlayerController.h`, `.cpp` | `ShowMainMenu`, `HideMainMenu`, `TickMainMenu` (pawn input off, HUD hidden, camera orbit), `BuildControlsHint`, `ReturnToMainMenu` and its runtime **M** input action, the hint line; camera input and the pause key are ignored while the menu is up. |
| `Public/RunUiPolicy.h`, `.cpp` | `CanStartRun`, `CanReturnToMainMenu`; `CanOpenPauseMenu` takes "main menu showing" (defaulted, so old callers are unchanged). |
| `Public/GrantMoneyCampaign.h` | Holds the `FMainMenuSession` (`GetMenuSession`). |
| `Public/RunHUD.h`, `.cpp` | `SetGameplayHudVisible`. |
| `Public/PauseMenuWidget.h`, `.cpp`; `Public/GameOverWidget.h`, `.cpp` | An optional `MainMenuButton` (`BindWidgetOptional`). Nothing changes until a button with that name is added in the Editor. |
| `Public/GrantMoneyPlayerCharacter.h` | `GetMoveAction()` (for the controls line). |
| `Private/RunUiPolicyTests.cpp`, `AudioTests.cpp` | One new policy test; the menu's click sound added to the sound-slot test. |
| `Private/TemporaryEffectComponent.cpp`, `GroundTelegraphAttack.cpp` | A constant renamed in each (`EngineShapeSize` → `AuraShapeSize`, `TelegraphShapeSize`). No behaviour change: see §9.2. |

## Files Not Changed

- `Game/Content/**`: no `.uasset` or `.umap` was created, edited or read.
- `ARunController`, `AEnemySpawner`, `ABossEncounter`, `ARewardTotemSpawner`: none of them knows about the menu. They already do nothing until the run is started, and the menu works by not starting it.
- `UGameplayHudWidget`: only its owner (`ARunHUD`) hides and shows it.
- `UGrantMoneyLevelSelection` and the level definitions: the menu reads them as they are.

---

# Part B – Developer Implementation Guide

## 1. Objective

Give the demo a first screen, in the same map file, without a widget Blueprint, and without the level behind it starting to play.

## 2. Why This System Exists

A demo that opens mid-run tells the player nothing: not what the game is called, not which keys do what, not that there are three levels and an experimental fourth. SCRUM-X5 made the campaign and SCRUM-X2 made Highlands, but both were only reachable through console commands. The menu is the one place a player can choose between them.

## 3. Prerequisites

- SCRUM-X5: `UGrantMoneyCampaign` (`StartCampaignAt`, `StartSingleLevel`, `StartCampaign`, `Travel`, `GetLevelOrder`), and the fact that the game mode's `CheckRunReady` is the single place a run is started.
- SCRUM-X2: `UGrantMoneyLevelSelection::GetDefinitions` (ids and display names), the Highlands level.
- SCRUM-X1: the runtime input pattern (an input action and mapping context made in C++), `UHealthComponent::AddInvulnerability`, the jump and dash key lists.
- Module 3: `UGameplayHudWidget` (a widget built in C++), `AMapCameraPlayerController` (who owns the cursor and the input mode), `FRunUiPolicy`, `UPauseMenuWidget`, `UGameOverWidget`.

## 4. Architecture Overview

**Who owns what**

| Piece | Lives on | Owns |
|---|---|---|
| `FMainMenuSession` | `UGrantMoneyCampaign` (game instance) | "The menu was dismissed this session" and "someone asked for the menu again". Outlives every map reload. |
| `AGrantMoneyGameMode` | The level | The decision to hold the run (`bMainMenuBlocking`), what a menu choice does to the campaign, the reload. |
| `AMapCameraPlayerController` | The local player | Showing and hiding the widget, the cursor, the input mode, switching the pawn's input and the HUD off and on, the camera orbit, the **M** shortcut. |
| `UMainMenuWidget` | The viewport (layer 80, above every other screen) | Its own buttons, highlight and focus. It reports a choice; it decides nothing about the run. |
| `FMainMenuLogic`, `FRunUiPolicy` | Nowhere (pure functions) | Every rule, so every rule is unit tested. |

**What happens when the map starts**

1. `InitGame`: the campaign builds its current level, as before.
2. The player joins (`HandleStartingNewPlayer`). The game mode asks `ShouldShowMainMenuFor`. On the first load of a session the answer is yes, and it calls `BeginMainMenuGate` **before** `PrepareRun`.
3. `PrepareRun` creates the run controller, spawner, totems and boss encounter as always, and starts polling `CheckRunReady` every 0.1 s.
4. `CheckRunReady` sees the hold and returns without starting the run and without counting towards its 10-second give-up limit. The run controller stays in `Starting`: the clock is at zero and the spawner, which asks the run controller, spawns nothing.
5. The player controller's `BeginPlay` sees `IsMainMenuBlocking` and calls `ShowMainMenu`.
6. The player chooses. The controller calls `StartRunFromMainMenu(LevelId, bCampaign)`:
   - **the level behind the menu** (`NeedsTravel` is false): the session is marked dismissed, the hold ends, the controller hides the menu, and `CheckRunReady` starts the run on the spot;
   - **another level**: the campaign is pointed at it (`StartCampaignAt` or `StartSingleLevel`), the session is marked dismissed, and the map is loaded again. The hold on the old world is never released. In the new world `ShouldShowMainMenuFor` says no, and the run starts as it always did.

**The world is not paused.** Pausing would freeze the sky, the totems' effects and the camera, and the level would be a still picture. Not starting the run costs one `if`.

**Returning to the menu** (`GrantMoney.MainMenu`, **M** on the pause menu or a result screen): the session's `bRequested` is set, the campaign becomes a fresh run on Grassy Plains, and the map is loaded again. A request beats both skip switches, and is cleared when the menu is next dismissed.

## 5. Design decisions

| Decision | Chosen | Why |
|---|---|---|
| How the run is held | The game mode does not call `StartRun` while the menu is up | Agreed in the plan ("before the run starts"). Nothing else in the game has to know: the spawner, the boss and the clock already wait for the run. Pausing the world would have frozen the backdrop. |
| Where "shown already" lives | On `UGrantMoneyCampaign`, as a plain struct | It needs exactly the campaign's lifetime (the game instance), and a second subsystem for two booleans is more than the feature needs. |
| What counts as a session | One game instance: one launch of the game, or one press of Play in the Editor | That is what "once at startup" means in each case. In the Editor it means the menu comes up on every Play, which is why the skip switch exists. |
| Who shows the widget | The player controller, from its own `BeginPlay` | It already owns the pause, level-up and result screens. And its `BeginPlay` sets the input mode to game-only: a menu shown earlier (when the player joins) would lose the cursor one step later. |
| Input mode | Game and UI, like the other screens | UI-only would stop the console key reaching the game, and the console is how recordings are set up. The pawn's input is switched off separately (`DisableInput`). |
| Play on the loaded level | No reload | The level is right there. Only a different level, or the same level in the other mode, reloads (`NeedsTravel`). |
| Which levels are "experimental" | Every defined level that is not in the campaign's order | Today that is Highlands. A new level registered later shows up in the list without touching the menu. |
| Level Select → a campaign level | Starts the campaign from there (`StartCampaignAt`) | As specified. Choosing Desert plays Desert then Hell, with nothing carried in. |
| The skip switch | A console variable, plus a game mode property | A console variable can be typed before Play and survives Stop/Play. The property is the permanent switch but changes an asset. |
| `GrantMoney.SkipMainMenu 1` while the menu is up | Closes it and starts the run | Otherwise the command would seem to do nothing until the next Play. |
| `GrantMoney.MainMenu` against the skip switch | The request wins, and a menu shown that way is not closed by a skip variable that was already 1 | You asked for the menu. To close it from the console anyway, set the variable to 0 and to 1 again. |
| Back to the menu from the pause / result screens | The **M** key (runtime input action), a small hint line, and an *optional* button | Those screens are widget Blueprints with fixed bound buttons; C++ cannot add a button to their layout safely without knowing it. `BindWidgetOptional` makes it a two-minute Editor step (§6A). |
| Where the menu comes back to | Always Grassy Plains, as a fresh campaign | The backdrop is always the same level and Play never needs a second load. |
| Player while the menu is up | Input off, cannot be hurt | Nothing spawns before the run starts, but a developer command could still hurt or move the player. |
| Camera | Circles the player at 4°/s; put back when the menu closes | A live backdrop that moves. Restoring it means the run always starts from the same view, which matters for retakes. `MainMenuOrbitDegreesPerSecond`, 0 for a still camera. |
| Button look | One flat brush, coloured in code each frame | A button focused by keyboard or gamepad must look exactly like one under the mouse; Slate's own hover style only knows about the mouse. |
| Hover and keyboard together | Moving the mouse onto a button moves focus there once | Two highlighted buttons (one hovered, one focused) read as a bug. "Once" keeps the arrow keys usable while the mouse rests on a button. |
| Focus stealing | The menu takes keyboard focus only from nothing, from the game viewport or from itself | The console's input line must keep its focus, or no command could be typed while the menu is up. |
| Menu music | A slot, empty | Empty means the level's music plays from the start, exactly as before. |
| Title and texts | Properties on the widget with C++ defaults | Changeable in a Blueprint child without touching the layout code. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
Read the game mode's `HandleStartingNewPlayer`, `PrepareRun` and `CheckRunReady`, the player controller's three screens, the HUD widget's `EnsureLayout`, the pause and result widgets, the campaign and the level selection. Found: a run is started in exactly one place; the spawner and the boss do nothing in `Starting`; the controller's `BeginPlay` resets the input mode; the pause and result widgets bind fixed button names.

### Step 2 – The rules first
`FMainMenuLogic` and the three new `FRunUiPolicy` functions, with their tests, before any widget existed.

### Step 3 – The widget
`UMainMenuWidget::EnsureLayout`: a canvas, a dimming backdrop, a centred column with the title and two button panels (root and level list), the controls line and the version line. Each level button gets a small relay object, because a button's click delegate carries no parameters.

### Step 4 – The hold
`BeginMainMenuGate`, the early return in `CheckRunReady`, `ApplyMainMenuChoice` and `EndMainMenuGate` in the game mode.

### Step 5 – The controller
`ShowMainMenu`, `HideMainMenu`, `TickMainMenu`; the runtime **M** action; the hint line; the pause key and camera input ignored while the menu is up.

### Step 6 – The way back and the switches
`PrepareReturnToMainMenu` / `ReturnToMainMenu`, `GrantMoney.MainMenu`, `GrantMoney.SkipMainMenu`, the optional buttons.

### Step 7 – Tests, then the whole suite
12 `Menu` tests and one `UI` test; the first build failed twice (§9.1, §9.2), one test was wrong about test worlds (§9.3).

## 6A. Designer / Developer Setup

**Nothing is required.** The menu appears on Play with no Editor work. **None of the steps below was performed by the AI.**

**A. Switch the menu off while developing or recording (pick one)**

1. *Per Editor session (recommended):* in the **Cmd** box at the bottom of the Editor (or the in-game console, backtick) type `GrantMoney.SkipMainMenu 1`. Type `GrantMoney.SkipMainMenu 0` to get the menu back.
2. *Permanently:* Content Browser → `Content/Blueprints` → open **BP_GrantMoneyGameMode** → **Class Defaults** → category **Main Menu** → untick **Show Main Menu On Start** → Compile → Save. This changes the asset: do not commit it unticked if the demo should open on the menu.

**B. Add a real "Main Menu" button to the pause menu and the result screen (optional)**

Without this, **M** does the same job on both screens.

1. Content Browser → `Content/UI` → open **WBP_PauseMenu**.
2. In the **Designer**, drag a **Button** from the Palette next to the Quit button (same parent panel). Drag a **Text** onto it and set the text to `Main Menu`.
3. Select the new Button. In the Details panel, at the very top, rename it to exactly `MainMenuButton` and leave **Is Variable** ticked.
4. Compile → Save.
5. Repeat steps 1–4 in **WBP_GameOver** (the Victory screen is the same widget).
6. Press Play, pause, click the new button: the map reloads into the main menu.
7. The changed `.uasset` files are binary: they go through Git LFS like the other widgets.

If the name is not exactly `MainMenuButton` nothing breaks; the button just does nothing.

**C. Menu music (optional)**

1. Import a looping track (turn on **Looping** in the Sound Wave).
2. **BP_GrantMoneyGameMode** → Class Defaults → **Audio → Menu Music** → pick it.
3. The level's music then starts when the menu is dismissed. Empty keeps today's behaviour (the level's music from the start).

**D. Change the title, texts, backdrop or click sound (optional)**

- The defaults are in the constructor of `UMainMenuWidget` (`Private/MainMenuWidget.cpp`): `TitleText`, `SubtitleText`, `VersionText`, `ClickSound`.
- Without a rebuild: Content Browser → right-click → **User Interface → Widget Blueprint** → parent class **MainMenuWidget** → name it `WBP_MainMenu`. Leave its Designer empty (the C++ builds the tree). In its **Class Defaults** set **Main Menu → Title Text**, **Subtitle Text**, **Version Text**, **Backdrop Color** and **Audio → Click Sound**. Then set **Main Menu → Main Menu Widget Class** to `WBP_MainMenu` in the Class Defaults of the player controller Blueprint the game mode uses. *Not verified:* whether this project's game mode uses a Blueprint player controller could not be read from the assets; if it uses the C++ class directly, change the defaults in C++ instead.

## 7. Tunable values

**`AGrantMoneyGameMode`** (Class Defaults of `BP_GrantMoneyGameMode`)

| Property | Default | Effect |
|---|---|---|
| Main Menu → **Show Main Menu On Start** | on | Off = Play goes straight into the run. |
| Audio → **Menu Music** | empty | Looping music while the menu is up. Empty = the level's music. |

**`AMapCameraPlayerController`** (Class Defaults of the player controller in use)

| Property | Default | Effect |
|---|---|---|
| Main Menu → **Main Menu Widget Class** | empty (= `UMainMenuWidget`) | A Blueprint child with other texts and colours. |
| Main Menu → **Main Menu Orbit Degrees Per Second** | 4 | How fast the camera circles the player behind the menu. 0 = still. Negative = the other way. |
| Main Menu → **Main Menu Keys** | M, gamepad View/Back | Keys that go back to the menu from the pause menu and the result screens. Empty = no shortcut. |
| Main Menu → **Show Main Menu Hint** | on | The "M  -  Main Menu" line at the bottom of those screens. |

**`UMainMenuWidget`** (constructor, or Class Defaults of a Blueprint child)

| Property | Default | Effect |
|---|---|---|
| **Title Text** | Grant Money | The big title. |
| **Subtitle Text** | Survive. Level up. Take the portal. | One line under it. Empty hides it. |
| **Version Text** | Demo build  -  Module 4 | Bottom right. |
| **Backdrop Color** | black-blue at 45% | How much the level behind is dimmed. Alpha 0 = not at all, 1 = hidden. |
| **Click Sound** | `/Game/Sound/UI/ButtonPress` | Played by every menu button. Empty = silent. |

**Console**

| Command | Effect |
|---|---|
| `GrantMoney.SkipMainMenu <0\|1>` | 1 = no menu on Play. Changed to 1 while the menu is up, it closes the menu and starts the run. A console variable: it keeps its value until changed or the Editor is closed. |
| `GrantMoney.MainMenu` | Ends the current run and reloads into the main menu, on Grassy Plains. Works from anywhere in a run, and even when the skip variable is 1. Not in shipping builds. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read GrantMoneyGameMode (HandleStartingNewPlayer, PrepareRun, CheckRunReady), MapCameraPlayerController, GameplayHudWidget, PauseMenuWidget, GameOverWidget, GrantMoneyCampaign and GrantMoneyLevelSelection. Tell me the one place a run is started, what the spawner and the boss do before that, and how the pause and result screens take the cursor." |
| Plan | "I want a main menu when the game starts: the title, Play, Level Select and Quit. Play starts the three-level campaign on Grassy Plains. Level Select lists the three campaign levels and Highlands marked experimental; a campaign level starts the campaign from there, Highlands plays on its own. Build it in C++ like the HUD, no widget Blueprint. It is shown in the same map, over the live level, and the run must not start until I choose: no timer, no enemies. Show me the plan before writing code." |
| Rules | "Write the rules as pure functions and test them first: when the menu is shown on a map load, the level list built from the level definitions and the campaign order, and when a choice needs the map loaded again." |
| Once per session | "The menu must show once when the game starts, not after Restart and not after going through a portal. Every level is a reload of the same map, so where does that flag have to live?" |
| The hold | "Do not pause the world, I want the level alive behind the menu. Hold the run by not starting it, in the game mode's ready check. Play on the level that is already loaded must not reload anything." |
| Controller | "While the menu is up: cursor on, the player cannot move, jump, dash or pause, the HUD is hidden, and the camera slowly circles the player. Put all of it back when the menu closes." |
| Keyboard and gamepad | "The buttons must work with mouse, arrow keys and a gamepad. The focused button must look the same as the hovered one. Do not let the menu steal focus from the console." |
| Skip switch | "Every time I press Play in the Editor I will now get the menu. Give me a console variable that skips it and survives Stop and Play, a property on the game mode, and make sure automation tests never get a menu." |
| Way back | "I cannot let you edit WBP_PauseMenu or WBP_GameOver. Give me a console command and a key that go back to the main menu from those two screens, and make a button possible later with one Editor step." |
| Verification | "Test the rules, the widget's content and what each button reports, and a real game mode that is held and then released. Never load a map in a test. Run every area you touched, then the whole suite. Tell me what only I can check by playing." |

## 9. Common Mistakes

The first three happened during this work.

### 9.1 A local variable named like an engine member
The first build stopped on `const AGrantMoneyPlayerCharacter* Character` inside a player controller function: `AController` already has a member called `Character`, and the project treats hiding a member as an error (C4458). Renamed the local.

### 9.2 Adding files reshuffled the unity build
The same build also failed in two files this feature never touched: `'anonymous-namespace'::EngineShapeSize: redefinition` between `TemporaryEffectComponent.cpp` and `PlayerAttackMath.cpp`. Unreal compiles several `.cpp` files as one ("unity" build), and new or edited files change which files are grouped together. Three files each had a constant called `EngineShapeSize` in an unnamed namespace; until now no two of them had landed in the same group. Two were renamed. For the same reason the menu's colour constants are called `MenuPanelColor`, `MenuGold` and so on: the HUD's file already has `PanelColor` and `Gold`. **The lesson:** a name in an unnamed namespace is only private until the build groups the files differently. Give such names a prefix.

### 9.3 A test that was wrong about test worlds
One new test asserted that going back to the menu is refused "because a test world has no game instance". It failed: the test world does have one, with a real campaign on it. The assertion was removed, and the game-mode tests were given their own free-standing campaign (`SetMenuCampaignOverride`) so they do not depend on what the test world happens to hold.

### 9.4 Avoided on paper (not hit, but worth knowing)
- Showing the menu when the player joins is one step too early: the controller's `BeginPlay` runs afterwards and sets the input mode back to game-only. The menu is shown from that `BeginPlay`.
- The run-start poll gives up after 100 checks with an error. A held run must not count towards that, or a player who reads the menu for ten seconds would never get a run.
- A hover highlight plus a focus highlight is two lit buttons. And "focus follows hover every frame" makes the arrow keys useless while the mouse rests on a button.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Menu` (first build) | Build failed (§9.1, §9.2) |
| `--filter GrantMoney.Menu` (after the fixes) | 11 of 12 (§9.3), then 12 of 12 |
| `--filter GrantMoney` (the whole suite) | 391 of 391 |

Per area (before → now): Menu 0 → 12, UI 16 → 17. Every other area is unchanged and still passing, including the two whose files had a constant renamed (Effects 12, Enemies 31) and Audio 4 (its slot test now also covers the menu's click sound).

What the world tests use: a real `AGrantMoneyGameMode` (through a test subclass that answers "is the level ready?"), the real run controller, spawner, totem spawner and boss encounter it creates, and a free-standing campaign and level selection. The widget is created as a plain object and initialised by hand, as the HUD tests do. **No test loads a map, creates a player controller, or draws anything.**

### Pending: not verified in the Editor

None of the following has been observed:

- That the menu appears on Play at all, over the level, with the cursor visible.
- What it looks like: the title size, the button column, the dimming, the controls and version lines, at the Editor viewport's size and full screen.
- Mouse: hover highlight, click, the click sound.
- Keyboard and gamepad: that focus starts on Play, arrow keys / D-pad move it, Enter / Space / A press it, Escape / Backspace / B leave the level list, and that focus comes back after clicking on empty space.
- That the console can be opened and typed into while the menu is up.
- The backdrop: that the level is built and lit behind the menu, the camera circles smoothly and snaps back cleanly on Play.
- That nothing happens behind the menu: no enemies, no clock, the player standing still, WASD / Space / Shift / the pause key doing nothing.
- That the HUD is hidden behind the menu and appears on Play, with the level toast.
- Play: that the run starts immediately with no reload and no hitch.
- Level Select → Desert, Hell, Highlands: the reload, no second menu, the right level, the right level line on the HUD.
- Restart and portal travel: no menu.
- **M** on the pause menu and on Game Over / Victory, and the hint line on those screens (its position against the widgets' own layout).
- Whether **M** is already used by something in `IMC_MapCamera` (the asset could not be read).
- The controls line: which keys it names for Move and Pause (they are read from `IMC_MapCamera` at runtime).
- `GrantMoney.SkipMainMenu` typed in the Editor's Cmd box before Play, and typed while the menu is up; `GrantMoney.MainMenu`.
- The optional `MainMenuButton`, menu music and a Blueprint child of the widget (§6A B–D).
- A standalone or packaged build, where the session is the whole launch.

**Developer check (yes/no):**

1. Does pressing Play show the main menu over the level, with a mouse cursor?
2. Is the level behind it alive (lit, camera slowly circling) but with no enemies and the player standing still?
3. Do WASD, Space, Left Shift and the pause key do nothing while the menu is up?
4. Is the gameplay HUD hidden behind the menu?
5. Does the button under the mouse highlight, and does a click play the button sound?
6. Do the arrow keys move the highlight, and does Enter press the highlighted button?
7. Does **Play** close the menu and start the run at once (HUD appears, "Level 1/3: Grassy Plains", clock counting), with no reload?
8. Is the camera back where it normally starts when the run begins?
9. Does **Level Select** list Level 1: Grassy Plains, Level 2: Desert, Level 3: Hell and Highlands (experimental), with a Back button?
10. Does choosing Desert load the Desert and start the run with no second menu, reading "Level 2/3: Desert"?
11. Does choosing Highlands load Highlands, with Victory at its boss?
12. After Game Over, does **Restart** go straight into a run, with no menu?
13. After going through a portal, does the next level start with no menu?
14. Does **M** on the pause menu, and on the Game Over screen, go back to the main menu, and is the "M  -  Main Menu" line readable on both?
15. Does `GrantMoney.SkipMainMenu 1` typed before Play make Play go straight into the run, and does `GrantMoney.MainMenu` bring the menu back?
16. Can you open the console and type a command while the menu is up?
17. Does **Quit** close the game (in the Editor: end Play)?
18. Does the controls line at the bottom name the right keys?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- In the Editor the menu appears on every Play (each Play is a new session). `GrantMoney.SkipMainMenu 1` is the answer; it has to be typed once per Editor launch. Setting the variable from a config file so it sticks across launches was **not tried**.
- No options screen: no volume, no key rebinding, no resolution.
- The pause menu and the result screens have no Main Menu *button* until the developer adds one (§6A B). The key and the hint line work without it.
- The hint line is a separate widget at the bottom centre of the screen. It may overlap something in `WBP_PauseMenu` or `WBP_GameOver`; turn it off with **Show Main Menu Hint** if it does.
- Returning to the menu always resets the run and reloads the map. There is no "back to the menu and continue".
- Level Select starts a campaign level with nothing carried: Hell from the menu is Hell at character level 1.
- Totems are already placed and lit behind the menu, and their effects run. The player cannot reach them.
- A level-up screen forced by a console command (`GrantMoney.GiveXp`) while the menu is up would open under it and pause the world. Don't.
- The menu text is not localised and uses the engine's default font.
- Keyboard and gamepad focus depend on the game viewport having focus; in the Editor that needs a click in the viewport first.
- Only the first local player gets a menu.

## 12. Extension Ideas

- An options panel (music and sound volume through `UGrantMoneyAudioSubsystem`).
- A best-run line on the menu (the campaign already knows levels cleared and survival time).
- A short description and a seed field next to each level in Level Select.
- A fade between the menu and the run, using the camera fade the portal already uses.
- A scripted camera path behind the menu instead of an orbit.
- "Continue" once runs can be saved.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the game mode, the player controller, the HUD widget, the pause and result widgets, the campaign and the level selection. | The developer had agreed in the Module 4 plan: built in C++, no widget Blueprint; Play, level select including Highlands, Quit; shown at game start in the same map, before the run starts. |
| 2 | Wrote the pure rules (`FMainMenuLogic`, three `FRunUiPolicy` functions), the widget, the game mode's hold, the controller's side, the way back, the console command and variable, and the optional buttons. | None needed. |
| 3 | First build failed twice: a local named `Character` (§9.1) and a unity-build collision between two files this feature did not touch (§9.2). Renamed, and prefixed the menu's own constants. | None needed. |
| 4 | Ran the `Menu` tests: 11 of 12. The failing assertion was wrong about test worlds (§9.3); removed it and gave the game-mode tests their own campaign. 12 of 12. | None needed. |
| 5 | Ran the whole suite: 391 of 391. | Play checks left to the developer (§10 Pending). |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X6\` (outside the repository). Record what actually happens.

**Setup (off camera):**
- Open `PlayGame1`. Make sure the skip switch is off before the menu shots: type `GrantMoney.SkipMainMenu 0` in the Editor's **Cmd** box (bottom of the window).
- Press **Play**. Click once inside the viewport so it has keyboard focus. The console is the backtick key; it works while the menu is up.
- `GrantMoney.PlayerHealth 100000` after the run starts, so nothing ends a take early. It is not carried across a reload: type it again after Level Select or Restart.
- `GrantMoney.DamagePlayer 1000000` ends the run on the Game Over screen (the run must have started: wait until the clock is counting).
- Class Defaults screenshots are taken with Play stopped. During Play use **F8**, select in the Outliner, **F8** again.
- Don't save the map or any Blueprint you opened only to screenshot.

| File | What to record |
|---|---|
| `01a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | The **Plan** prompt from §8 in the AI chat. |
| `01b-SCRUM-X6-MainMenu-ScriptDocumentation.png` | The AI's reply saying where the "shown once" flag lives and that the run is held by not starting it (no pause), if you have it. |
| `02a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | `Private/MainMenuLogic.cpp`: `FMainMenuLogic::ShouldShowOnStart` and `NeedsTravel`, both whole. |
| `02b-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Same file: `BuildLevelEntries`, from the campaign loop to the end of the experimental loop. |
| `02c-SCRUM-X6-MainMenu-ScriptDocumentation.png` | `Private/MainMenuWidget.cpp`, `EnsureLayout`: from `// Panel 1: Play, Level Select, Quit.` to the `Place(Column, ...)` line. |
| `02d-SCRUM-X6-MainMenu-ScriptDocumentation.png` | `Private/GrantMoneyGameMode.cpp`, `CheckRunReady`: from the top of the function to the `if (IsRunReady(Reason))` line, so the early return for the menu shows. |
| `02e-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Same file: `ApplyMainMenuChoice`, whole. |
| `02f-SCRUM-X6-MainMenu-ScriptDocumentation.png` | `Private/MapCameraPlayerController.cpp`: `ShowMainMenu` from `bMainMenuShowing = true;` to the end, and `TickMainMenu`. |
| `03a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Not playing. Open **BP_GrantMoneyGameMode** → **Class Defaults**: the **Main Menu** category (Show Main Menu On Start ticked) and, under **Audio**, the empty **Menu Music** slot. |
| `04a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Press Play. The main menu as it first appears: title, Play / Level Select / Quit, the controls line, the version line, the level visible behind. |
| `04-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` | The menu and Play. Press Play and hold on the menu for about 10 seconds so the camera's slow circle shows and nothing spawns. Press W, Space and Left Shift (nothing moves). Move the mouse over each button (highlight). Move the mouse off the buttons and use the Down and Up arrow keys (the highlight moves). Click **Play**: the menu closes, the HUD appears, the level toast shows, the clock starts counting and the first enemies arrive. |
| `05a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Stop, press Play, click **Level Select**: the level list with the four levels and Back. |
| `05-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` | Level Select. From the root menu click **Level Select**, click **Back**, click **Level Select** again, click **Level 2: Desert**: the map reloads as the Desert and the run starts with no second menu; hold on the HUD reading "Level 2/3: Desert". Then stop, press Play, **Level Select** → **Highlands (experimental)**: the island loads and the run starts. One clip, the two takes joined. |
| `06-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` | Shown once, and the way back. Press Play, click **Play**, wait for the clock to count. Press the pause key: the pause menu with the "M  -  Main Menu" line at the bottom; resume. `GrantMoney.DamagePlayer 1000000`: Game Over, with the same line. Click **Restart**: the run starts again with **no** menu. `GrantMoney.DamagePlayer 1000000` again, and on the Game Over screen press **M**: the map reloads into the main menu. |
| `07-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` | The skip switch. Press Play (the menu shows). Open the console and type `GrantMoney.SkipMainMenu 1`: the menu closes and the run starts. Type `GrantMoney.MainMenu`: the map reloads into the menu, although the variable is 1. Stop. Press Play again (keep the Editor's Cmd box in frame): the run starts at once, no menu. Finish, off camera, with `GrantMoney.SkipMainMenu 0`. |
| `08a-SCRUM-X6-MainMenu-ScriptDocumentation.png` | Only if you do §6A B: **WBP_PauseMenu** in the Designer with the new button selected, the Hierarchy showing it named `MainMenuButton` and **Is Variable** ticked in the Details panel. |
