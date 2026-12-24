# SCRUM-X5 – Three Levels and the Charge-Up Portal

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X5` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the fifth Module 4 feature. Until now a run was one level: survive three minutes, kill the boss, Victory. Now a run is **three levels joined by portals**:

| Level | In one line |
|---|---|
| **1. Grassy Plains** | The Module 3 map, unchanged: flat, the TileGen tiles and props, the default enemy mix. |
| **2. Desert** | A wide basin of low sand dunes pinched into two lobes. Flyers and Archers rule the open ground, and every so often a whole swarm of Flyers arrives at once. |
| **3. Hell** | Five jagged arenas of tall dark rock around a central one, joined by narrow necks. Brutes and Spitters fill the tight ground, and red circles erupt around the player. |

Between them: when the boss of level 1 or 2 dies, a **portal** appears: a swirling vortex with a charging zone. The player stands in the zone to charge it while enemies swarm, steps out and the charge drains (very slowly), and at 100% walks into the vortex. The next level loads and the player **keeps their level, XP, upgrades, permanent buffs and stat boosts**. Hell's boss ends the run with Victory and the run's totals.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

> **Behaviour change you will notice first.** Pressing Play in `PlayGame1` now starts the **campaign**. Killing the boss on Grassy Plains no longer shows Victory: it opens the portal to the Desert. Every Module 3 guide that says "the boss dies and the Victory screen appears" describes the old flow. To get that flow back for re-recording Module 3 material, type `GrantMoney.SingleLevel Plains` in the console after pressing Play (in code: `UGrantMoneyCampaign::StartSingleLevel(UGrantMoneyLevelSelection::PlainsId)`). Everything before the boss's death is unchanged either way.

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18). This feature changes the run controller, the game mode, the boss encounter, the spawner, the HUD and the result screen, so the whole `GrantMoney` suite was run at the end: **378 of 378** (326 before this feature, 52 new). **Nothing has been played in the Editor.** What the levels and the portal look like, how the map reload feels, whether the swarm is survivable and whether the campaign is balanced is the developer's check (§10).

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project or engine source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no player controller and no screen. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X5 | Build three playable levels with different layouts and encounter challenges (Grassy Plains, Desert, Hell), joined by a charge-up portal, with the player's progress carried from level to level. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| Three levels in order, all in one map file | `UGrantMoneyCampaign` (game instance subsystem) with `FCampaignProgress`; `UGrantMoneyLevelSelection` says what the next load builds | Tests `Campaign.Progress.*` (3), `Campaign.Subsystem.*` (6) |
| Grassy Plains is Module 3's level, untouched | Its definition is all "leave it alone" values, and as the campaign's first level nothing is selected at all | Tests `Levels.Definitions.CampaignLevelsDifferAndGetHarder`, `Campaign.Subsystem.PrepareWorldBuildsTheCurrentLevel`, `Campaign.GameMode.AppliesALevelsRulesToTheRunSpawnerAndBoss` |
| Desert and Hell have their own layouts | `FGeneratedFootprint::Generate` with the new `Basin` and `Shards` shapes; each generated level has its own map number and storage in `FMapArrays` | Tests `Map.GeneratedFootprint.BasinIsWideOpenAndPinchedInTheMiddle`, `ShardsAreArenasJoinedToTheCentre`, `EachGeneratedLevelHasItsOwnMap` |
| Every level can be walked end to end | Terrain generated from each definition, checked with `CountUnreachable(start, 0)` | Tests `Levels.Definitions.EveryLevelCanBeBuiltAndWalked`, `DesertAndHellBuildInTheWorld` |
| Each level has its own theme, enemy mix, pacing and twist | `FGrantMoneyLevelDefinition` (roster, multipliers, run length, boss, sky, twist) applied by `AGrantMoneyGameMode::ApplyLevelDefinition` | Tests `Levels.Definitions.CampaignLevelsDifferAndGetHarder`, `Campaign.GameMode.*`, `Campaign.Twist.*` (5), `Campaign.Sky.*` |
| Later levels are harder for a player who kept their upgrades | `AEnemyBase::ApplyDifficultyScaling`, called by the spawner and the boss encounter right after spawning | Tests `Combat.EnemyBase.DifficultyScalingMultipliesHealthAndDamage`, `Run.EnemySpawner.LevelDifficultyIsAppliedToEverySpawn`, `Boss.Encounter.LevelScalesAndRecoloursTheBoss`, `Enemies.ArcherEnemy.ArrowDamageFollowsTheLevelDifficulty` |
| The boss's death on levels 1 and 2 opens a portal instead of winning | New run states `PortalPhase` and `LevelComplete`; `ARunController::RequestBossDefeated` | Tests `Run.RunController.BossDefeatOpensThePortalPhaseOnALevelWithANextOne`, `Boss.Encounter.BossDeathOpensThePortalPhaseWhenALevelFollows` |
| Dying while charging the portal is a loss; a dead player cannot go through | `RequestPortalPhase` / `RequestLevelComplete` refuse a dead player; `PortalPhase -> Lost` is legal | Test `Run.RunController.DyingInThePortalPhaseIsALoss` |
| The portal charges while the player stands in its zone and drains very slowly outside | `FPortalCharge`, `APortal` | Tests `Portal.Charge.*` (2), `Portal.Actor.ChargesInTheZoneAndDrainsSlowlyOutside` |
| Enemies swarm while it charges | `APortal` puts the level's spawner in swarm mode from the moment it appears | Tests `Portal.Actor.ChargesInTheZoneAndDrainsSlowlyOutside`, `OpensAtFullChargeAndIsEnteredOnce`, `SetChargeAndRemovalBehave` |
| At full charge it opens and the player goes through, once | `APortal::AdvanceCharge`, `OnEntered` | Test `Portal.Actor.OpensAtFullChargeAndIsEnteredOnce` |
| It appears on reachable, level ground a moderate walk away | `FPortalPlacement` | Tests `Portal.Placement.*` (2) |
| Level, XP, upgrades, permanent buffs, stat boosts and health carry over; nothing is applied twice | `FPlayerRunSnapshot`, `FPlayerRunSnapshotter::Capture / Apply` | Tests `Campaign.PlayerSnapshot.*` (2), `Campaign.Subsystem.CarriesThePlayerToTheNextLevelAndNotPastARestart` |
| Restart starts a fresh run on level 1 with nothing carried | `UGameOverWidget::HandleRestart` calls `UGrantMoneyCampaign::ResetRun` | Tests `Campaign.Subsystem.AdvancingSelectsTheNextLevelAndRestartGoesBackToTheFirst`, `CarriesThePlayerToTheNextLevelAndNotPastARestart`. The button click itself is not tested. |
| Victory only after Hell's boss, with the run's totals | `IsFinalLevel`, `AGrantMoneyGameMode::ShowRunResult`, `FRunHudFormat::FormatResultTimeLine / FormatResultXpLine` | Test `UI.RunHudFormat.LevelLinesAndRunTotals` (the text); the screen itself is the developer's check |
| The HUD says which level this is and where the portal is | `UGameplayHudWidget` level line and portal panel, `FPortalHint` | Tests `UI.GameplayHud.PortalPhaseShowsTheChargeAndWhereThePortalIs`, `Portal.Hint.DescribesWhereThePortalIs` |
| Highlands stays outside the campaign and still works | Single-level mode | Tests `Campaign.Subsystem.SingleLevelModeIsTheModule3Flow`, `FollowsALevelSelectedOutsideTheCampaign`; the 17 `Terrain.*` tests pass unchanged |

---

# Part A – Change Report

## Milestone Summary

A game-instance subsystem that knows where the run is, a plain struct that carries the player across a map load, two new run states, a portal actor with its charge rules as pure math, two new footprint shapes on their own generated maps, a level definition that now also describes how a level plays, one place where level difficulty reaches an enemy, and a small director for each level's twist. Every look is engine shapes made in C++. No asset was created or changed: `PlayGame1.umap` and `WBP_GameOver` were not touched.

## Files Created

| File | Purpose |
|---|---|
| `Public/CampaignProgress.h`, `Private/CampaignProgress.cpp` | `FCampaignProgress`: the pure rules of a run. The level order, the current level, campaign or single-level mode, advance, reset, "is this the final level", totals. No world access. |
| `Public/PlayerRunSnapshot.h`, `.cpp` | `FPlayerRunSnapshot` (what is carried) and `FPlayerRunSnapshotter::Capture / Apply` (how). |
| `Public/GrantMoneyCampaign.h`, `.cpp` | `UGrantMoneyCampaign`, the game-instance subsystem: owns the progress and the snapshot, tells the level selection which level to build, follows it when something else changes it. |
| `Public/PortalLogic.h`, `.cpp` | Pure logic: `FPortalCharge` (fill, slow drain, open once), `FPortalPlacement` (where a portal may stand), `FPortalHint` (the HUD's words). |
| `Public/Portal.h`, `.cpp` | `APortal`: the charging zone, the vortex built from engine shapes, the beacon, the swarm, the enter event, and the Niagara / material / sound slots. |
| `Public/ChargeBarComponent.h`, `.cpp` | `UChargeBarComponent`: the totem's world progress bar as a reusable component. The portal uses it. |
| `Public/LevelTwistDirector.h`, `.cpp` | `FLevelTwistTimer` and `ALevelTwistDirector`: Desert's Flyer swarms and Hell's fire eruptions. |
| `Private/CampaignDebugCommands.cpp` | `GrantMoney.StartCampaign`, `NextLevel`, `SetLevel`, `SingleLevel`, `CampaignStatus`, `SpawnPortal`, `PortalCharge`, `KillBoss`, `LevelTwist`, `TwistNow` (not in shipping builds). |
| `Private/Tests/PortalTestListener.h` | Test helper: records the portal's events. |
| `Private/CampaignProgressTests.cpp`, `PlayerRunSnapshotTests.cpp`, `GrantMoneyCampaignTests.cpp`, `PortalLogicTests.cpp`, `PortalTests.cpp`, `ChargeBarComponentTests.cpp`, `LevelTwistDirectorTests.cpp` | The new tests (areas `GrantMoney.Campaign` and `GrantMoney.Portal`). |

## Files Modified

| File | Change |
|---|---|
| `Public/RunController.h`, `.cpp` | States `PortalPhase` and `LevelComplete` (added at the end of the enum); `RequestBossDefeated`, `RequestPortalPhase`, `RequestLevelComplete`, `IsFinalState`, `bBossDefeatOpensPortal`. |
| `Public/RunUiPolicy.h`, `.cpp` | `IsTerminal` now includes `LevelComplete`; new `ShowsResultScreen` (Won and Lost only). |
| `Public/BossEncounter.h`, `.cpp` | Tells the run "the boss is defeated" instead of "win"; per-level health and damage multipliers and body colour; ends cleanly when the portal phase starts. |
| `Public/GrantMoneyGameMode.h`, `.cpp` | Asks the campaign what to build; `ApplyLevelDefinition`; restores the carried player before the run starts; `SpawnPortal`, the portal transition, `TravelToNextLevel`; result screen with totals; level music and sky tint. |
| `Public/GrantMoneyLevelDefinition.h` | The definition now also holds the footprint, sky tint, run length, roster, multipliers, spawn distances, boss, music and twist. |
| `Public/GrantMoneyLevelSelection.h`, `.cpp` | `DesertId`, `HellId`, their definitions, `ResolveLevelName`. The old `GrantMoney.SetLevel` command moved to `CampaignDebugCommands.cpp`. |
| `Public/TerrainTypes.h` | `EFootprintShape`, `FFootprintSettings`; boundary wall colour in `FTerrainTheme`. |
| `Public/GeneratedFootprint.h`, `.cpp` | `Generate` (any shape), the `Basin` and `Shards` generators, `MakeDefaultSettings`. |
| `Public/MapArrays.h`, `.cpp` | Three generated maps (`HighlandsLevel` 100, `DesertLevel` 101, `HellLevel` 102), each with its own storage, seed and shape; `SetGeneratedMapFootprint`, `GetGeneratedMapFootprint`. |
| `Private/TileMapRenderer.cpp` | `ApplyLevelDefinition` shapes a generated map at once; the boundary wall can take the theme's colour. |
| `Public/EnemyBase.h`, `.cpp` | `ApplyDifficultyScaling`, `GetAttackDamageScale`. |
| `Private/ArcherEnemy.cpp`, `SpitterEnemy.cpp`, `BruteEnemy.cpp` | Arrow, spit and slam damage use the scale. |
| `Public/EnemySpawner.h`, `.cpp` | `EnemyHealthMultiplier`, `EnemyDamageMultiplier` (applied to every spawn), `bRequireClearPathToPlayer`. |
| `Public/EnemySpawnPlacement.h`, `.cpp` | `FSpawnArena::IsSegmentPlayable`. |
| `Public/StatsComponent.h`, `.cpp` | `AddPermanentModifier`, `GetPermanentModifiers`. |
| `Private/StatBoostPickup.cpp` | A stat boost pickup now adds a *permanent* modifier, so it can be carried. |
| `Public/LevelComponent.h`, `.cpp` | `RestoreProgress` (level and XP put back without level-up events). |
| `Public/HealthComponent.h`, `.cpp` | `RestoreHealthFraction` (health put back without it counting as a hit). |
| `Public/SkyLightingActor.h`, `.cpp` | `ApplyTint`. |
| `Public/GameplayHudWidget.h`, `.cpp` | Level line, portal panel, `ShowMessageToast` / `ShowMessage`, `BindPortal`; the score counts the time of the levels already cleared. |
| `Public/RunHudFormat.h`, `.cpp` | Portal phase text, `FormatLevelLine`, `FormatLevelIntro`, `FormatResultTimeLine`, `FormatResultXpLine`. |
| `Public/GameOverWidget.h`, `.cpp` | `SetResultLines`; Restart resets the run before reloading. |
| `Public/MapCameraPlayerController.h`, `.cpp` | `ShowRunResultLines`. |
| `Private/BossDebugCommands.cpp` | `GrantMoney.BossHealth` / `PlayerHealth` now fill to the real maximum (a level's multiplier included). |
| Tests: `RunControllerTests`, `RunUiPolicyTests`, `RunHudFormatTests`, `GameplayHudWidgetTests`, `BossEncounterTests`, `EnemyBaseTests`, `EnemySpawnerTests`, `EnemySpawnPlacementTests`, `ArcherEnemyTests`, `StatsComponentTests`, `LevelComponentTests`, `HealthComponentTests`, `GeneratedFootprintTests`, `GrantMoneyLevelSelectionTests` | New cases for everything above. One existing case registered its own test level called "Desert"; it is now "Canyon" (§9.3). |

## Files Not Changed

- `Game/Content/**`: no `.uasset` or `.umap` was created, edited or read. `WBP_GameOver` keeps its bound text blocks; only what they say changes.
- `ARewardTotem`: it keeps its own bar (its bar parts are named sub-objects a Blueprint child may reference). The new `UChargeBarComponent` is the same bar as a component.
- The player character, the weapons and the SCRUM-X4 attacks: nothing in them changed. They are carried by re-granting upgrades.
- `UPauseMenuWidget`: it has Resume and Quit only, so there was no Restart to change.

---

# Part B – Developer Implementation Guide

## 1. Objective

Turn "one level, then Victory" into "three different levels in one run, with a moment of pressure between them", without creating a single asset and without disturbing Module 3's level.

## 2. Why This System Exists

A survivors game is about getting stronger, and one three-minute level ends just as the build comes together. Keeping the build and raising the stakes twice gives the upgrades from SCRUM-X4 and the roster from SCRUM-X3 somewhere to matter. The portal is the breather that is not a breather: the boss is dead, but the player has to hold a small circle of ground for twenty seconds while the whole roster comes at once.

## 3. Prerequisites

- SCRUM-X1: the jump (terrain steps), `UHealthComponent::AddInvulnerability`, the dash.
- SCRUM-X2: generated maps, `FTerrainHeightField`, `FSpawnArena::GetGroundZAt / IsLevelGround`, `UGrantMoneyLevelSelection`.
- SCRUM-X3: the roster (`FEnemyRosterEntry`), `AEnemySpawner::SetSwarmMode`, `AGroundTelegraphAttack`.
- SCRUM-X4: `UUpgradeComponent::GrantUpgrade` and `GetPickedUpgrades` (how upgrades are carried).
- Module 3: `ARunController`, `ABossEncounter`, `ARewardTotem` (the charge-by-standing pattern), the HUD and the result screen.

## 4. Architecture Overview

**Who owns what**

```
Game instance (lives across map loads)
  UGrantMoneyLevelSelection   what the next map load builds (SCRUM-X2, unchanged role)
  UGrantMoneyCampaign         where the run is: FCampaignProgress + FPlayerRunSnapshot

World (rebuilt on every level)
  AGrantMoneyGameMode         InitGame: campaign -> selection -> renderer
                              PrepareRun: ApplyLevelDefinition -> run, spawner, boss, twist
                              run ready: restore the carried player, start the run
                              PortalPhase: SpawnPortal; portal entered: fade, capture, travel
  ARunController              Starting -> Active -> BossPhase -> Won
                                                             \-> PortalPhase -> LevelComplete
                              (Lost from Active, BossPhase and PortalPhase)
  ABossEncounter              boss dies -> RequestBossDefeated (the run decides what that means)
  APortal                     FPortalCharge + visuals + swarm on/off + OnEntered
  ALevelTwistDirector         FLevelTwistTimer + Flyer swarm / fire eruptions
```

**One level change, step by step**

1. The boss dies. `ABossEncounter` calls `ARunController::RequestBossDefeated`. On a level with another after it (`bBossDefeatOpensPortal`, set by the game mode from `UGrantMoneyCampaign::IsFinalLevel`) the run enters `PortalPhase`; otherwise it is `Won`, exactly as before.
2. The game mode hears `PortalPhase`, brings the level music back and calls `SpawnPortal`: `FPortalPlacement` gathers every cell where the whole charging zone fits on the map, the ground is level and the player can walk to it, and picks one 7 to 13 m away.
3. `APortal::BeginPlay` puts the spawner in swarm mode. `AdvanceCharge` runs `FPortalCharge` every tick: fill while a player is within `ChargeRadius`, drain at `DrainPerSecond` otherwise, open once at 100%.
4. Open, and a player within `EnterRadius`: `OnEntered` fires once. The game mode asks for `LevelComplete` (refused if the player is dead), makes the player invulnerable and unable to move, fades the camera to black and starts a 1.2 s timer.
5. The timer: `UGrantMoneyCampaign::CapturePlayer` fills the snapshot, `AdvanceToNextLevel` moves the progress on and selects the next level, `Travel` reloads the map.
6. The new world: `InitGame` builds the selected level; `PrepareRun` applies its definition; when the map is built and the new player has begun play, `RestorePlayer` puts the snapshot on them, the HUD shows "Level 2 of 3  -  Desert", and the run starts.

**What is carried (`FPlayerRunSnapshot`)**

| Carried | How it is put back |
|---|---|
| Character level, XP into it, XP total | `ULevelComponent::RestoreProgress`: no level-up events, so no upgrade is offered again |
| Upgrades and their stacks | `UUpgradeComponent::GrantUpgrade(Id, Stacks)`: this re-adds each upgrade's stat modifier, which is why raw upgrade modifiers are *not* copied |
| Permanent stat boosts from pickups | `UStatsComponent::AddPermanentModifier` (recorded again, so they carry to the level after) |
| Permanent totem buffs | Copies of the effects, applied through `UTemporaryEffectComponent::ApplyEffect` |
| Health | As a fraction of max health, plus `ArrivalHealFraction` (25%), set after everything that changes max health |
| Unanswered level-up choices | `UUpgradeComponent::NotifyLevelGained` once per choice |

Not carried: timed buffs, cooldowns, the dash (reset), base stats changed by console commands.

**The levels (`UGrantMoneyLevelSelection::MakeDefaultDefinitions`)**

| | Grassy Plains | Desert | Hell | Highlands |
|---|---|---|---|---|
| Id / map number | `Plains` / 1 | `Desert` / 101 | `Hell` / 102 | `Highlands` / 100 |
| Layout | TileGen map 1 | `Basin`: fill 0.97, pinch 0.55 | `Shards`: 5 arenas of radius 9 cells, necks 7 wide | `Island` |
| Terrain | flat | seed 2101, 2 steps, features 22 cells wide, ramps 3 x 3 | seed 6660, 6 steps, features 8 cells wide, cliffs 3 steps | as SCRUM-X2 |
| Colours | the tiles | sand tops, darker sand sides, sand wall, warm bright sun | dark rock tops, lava-red sides, near-black wall, dim red sun | as SCRUM-X2 |
| Survival time | 600 s (see the updates below) | 600 s | 600 s | 600 s |
| Enemy health / damage / cap | x1 / x1 / x1 | x1.6 / x1.3 / x1.2 | x2.4 / x1.7 / x1.4 | x1 / x1 / x1 |
| Roster (weight, max alive; slimes from 0:00, one more type every 2 minutes in random order) | Slime 10; Flyer 2, 18 alive, packs of 3; Archer 2, 8; Spitter 1.5, 6; Brute 1.5, 6 | Slime 8; Flyer 4, 24 alive, packs of 3; Archer 3, 12; Spitter 1, 6; Brute 1, 6 | Slime 7; Brute 3, 12; Spitter 3, 10; Flyer 1.5, 18, packs of 3; Archer 1.5, 8 | as Grassy Plains |
| Spawn rule | Module 3 | Module 3 | clear path to the player, 6 to 15 m away | Module 3 |
| Boss | Slime Boss, x1 | "Dune Tyrant", health x1.8, yellow | "Infernal Slime", health x3, lava red | Slime Boss, x1 |
| Twist | none | Flyer swarm: 6 Flyers, first at 30 s, then every 35 s | Fire eruptions: 3 circles, first at 20 s, then every 9 s | none |
| In the campaign | level 1 | level 2 | level 3 (final) | no |

### Update: Grassy Plains lasts ten minutes (December 2026)

**Prompt:** "Set up the difficulty scaling to now work over 10 minutes on the first level."

The old run was 3 minutes with a 2.5-minute ramp, so a longer timer alone would have stopped getting harder a quarter of the way in. Two new level definition fields fix that, and at first only Plains used them:

| Field | Plains | Effect |
|---|---|---|
| `RunDurationSeconds` | 600 | The boss arrives after ten minutes. |
| `DifficultyRampSeconds` (new) | 600 at first, now 0 | Spawn rate, batch size and the enemy cap keep rising until the boss. 0 = the length of the round (see the next update). |
| `EnemyHealthGrowth` (new) | 2.5 | Enemies spawned at the end have 2.5 times the health of those at the start, so they keep up with the player's upgrades. 1 = no growth. |
| `Roster` | five types | A new enemy type every two minutes (at first 1:30, 3:30, 5:30 and 7:30). |

The ramp still eases in (`DifficultyCurveExponent`, now 1.25), so the first minutes are gentle. The values are in `UGrantMoneyLevelSelection::MakeDefaultDefinitions`. To check a moment without waiting, `GrantMoney.SpawnerTime 450` makes the spawner behave as at 7:30.

**Difficulty follows the round timer (later prompt).** "Can you change it so the difficulty and the round timer match up? And also can you double the size of the level that is experimental and generated? I want it to feel more sprawling so wider ramps and areas and do this by overall doubling the size for now." Only Plains had a ramp as long as its round. Desert, Hell and Highlands used the spawner's fixed 2.5 minutes, so they stopped getting harder before the boss came: 30 seconds early on the 3-minute levels and a minute early in Hell. The spawner now takes the ramp from the round timer itself:

| Setting (`AEnemySpawner`, Difficulty) | Default | Effect |
|---|---|---|
| `bMatchRoundTimer` (new) | on | The ramp is `ARunController::RunDurationSeconds`. Change a level's round length and the difficulty follows. |
| `DifficultyRampSeconds` | 150 | Only used when the switch above is off, or when a level definition sets its own ramp. |

The times at which new enemy types appear (`StartSeconds` in each roster) are still plain seconds. Change them by hand if you make a round much shorter or longer. Verified by `Run.EnemySpawner` (the ramp for rounds of 180, 210 and 600 seconds) and the campaign test for Plains and Hell.

**Highlands lasts ten minutes too (later prompt).** "Also the game time is still only 3 minutes even if you made the difficulty scale for 10." Only Plains had been given ten minutes. Highlands had no length of its own, so it used the run controller's default of 180 seconds; the log of the developer's last play session showed it ("run starting (duration 180 s...)" on Highlands). It now has Plains' length, health growth and enemy times. Desert and Hell kept 180 and 210 seconds until the next prompt.

**Desert and Hell too (later prompt: "Make both ten minutes").** Every level now lasts 600 seconds. Desert and Hell also got Plains' health growth (2.5), and their enemy types arrive spread over the round instead of all in the first two minutes. Their flyer swarms and fire eruptions keep their old intervals, so there are more of them in a round.

**Two-minute chunks and bigger crowds (later prompt).** Every level now starts with two minutes of slimes and adds one type every two minutes, in a random order each run. The crowds are three to four times as big, and enemies left behind come up again near the player. See the SCRUM-X3 guide, "Bigger crowds that keep up".

**XP costs (second prompt: "Raise the XP costs").** The last `LevelThresholds` entry (100 XP) used to repeat for ever. That hardly showed in 3 minutes, but in ten the level-up choice could have come up every few seconds. Past the table each level now costs 15% more than the one before (`CostGrowthPastTable` on `ULevelComponent`, rounded to 5 XP): 115, 130, 150, 175, and about 400 ten levels on. This applies on every level, since the player's level carries over. Levels up to 10 cost the same as before. The pacing is an estimate until it has been played.

## 5. Design decisions

| Decision | Chosen | Why |
|---|---|---|
| What a plain Play does | The campaign, on its first level | It is the product. The level-select and Module 3 flows are one call or one console command away. |
| How Grassy Plains is built in the campaign | Nothing is selected, so the map plays exactly as set up in the Editor | SCRUM-X2's rule ("no selection = the Editor's level") keeps Module 3 untouched. `StartSingleLevel(Plains)` selects it by name instead. |
| New run states | `PortalPhase` and `LevelComplete`, added at the end of the enum | The portal phase is not a win and not the boss fight. Adding at the end keeps saved Blueprint values pointing at the same states. |
| When the swarm starts | The moment the portal appears | The boss is dead and normal spawning is off; without the swarm the level would be empty while the player walks to the portal. It also pushes the player toward the zone. |
| How the player goes through | By walking into the vortex once it is open | It leaves the choice of when to leave (pick up the last XP first, or go). Standing on the centre when it opens goes straight through. |
| Open portal | Stays open | Draining an open portal would punish the player for the pickup run it was opened for. |
| Drain | 2% of the bar per second (fill is 5% per second) | "Very slowly": ten seconds out costs four seconds of charging. |
| Timed buffs at a level change | Not carried | A timed buff is a reward for that fight. Permanent ones are the build. |
| Health at a level change | The fraction left, plus a quarter | Arriving at 5 health on a harder level is a restart, not a challenge. `ArrivalHealFraction` on `UGrantMoneyCampaign`. |
| The snapshot after arriving | Kept until a new run starts | A developer reloading the same level (a new seed, a retake) gets the player they arrived with. It is never applied twice to one player. |
| Restart | Campaign: level 1 with nothing carried. Single level: the same level again. | "Reset on Restart", agreed in the plan. |
| Difficulty | Stat multipliers at spawn, in one function | Nothing is overwritten, every enemy type is covered, and the boss uses the same call. XP is not scaled. |
| Hell's layout and enemies that walk straight | Spawns need a straight line to the player that stays on the map; the ring starts at 6 m | An enemy spawned across a gap would push against the wall. |
| Desert's twist | Flyer swarm | Built from one existing call (`SpawnEnemyOfClass`). A sandstorm would have needed a speed hook on every enemy. |
| The result screen | The totals are folded into the two existing text lines | `WBP_GameOver` has fixed bound text blocks. A single level still reads exactly as in Module 3. |
| The portal's bar | A new component, the totem left alone | Reusing the look without renaming sub-objects an existing Blueprint may reference. |
| `GrantMoney.SetLevel` | Now takes names, and continues the campaign from a campaign level | `SetLevel Hell`, `SkipToBoss`, `KillBoss` is the shortest way to film the final Victory. |
| Bosses | The same slime boss, renamed, recoloured and scaled per level | A new boss class per level is a feature of its own. `BossClass` in the definition is the slot for it. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
Read the run controller, the boss encounter, the game mode, the result screen and its controller, the HUD, the level selection, the footprint and map arrays, the spawner, the totem, and every component that holds player progress. Found: restart is "open the same map again"; the boss's death calls `RequestWin` directly; an upgrade is one stat modifier; a stat boost pickup adds a modifier nothing remembers; the generated map is one shared array.

### Step 2 – Maps first
`EFootprintShape` and the two new generators; three generated maps in `FMapArrays`; the level definitions for Desert and Hell. The first tests written were the level ones: a level that cannot be walked end to end makes everything after it pointless.

### Step 3 – The run
The two states and the three requests on `ARunController`; `RequestBossDefeated` in the boss encounter; `IsTerminal` and `ShowsResultScreen`.

### Step 4 – Difficulty in one place
`AEnemyBase::ApplyDifficultyScaling`, called by the spawner for every enemy it makes and by the boss encounter for the boss.

### Step 5 – The portal
`FPortalCharge`, `FPortalPlacement` and `FPortalHint` as pure logic, then `UChargeBarComponent` and `APortal`.

### Step 6 – The campaign and the snapshot
`FCampaignProgress`, `FPlayerRunSnapshot`, then the subsystem. `AddPermanentModifier`, `RestoreProgress` and `RestoreHealthFraction` were added because the snapshot needed them (§9.5, §9.6).

### Step 7 – The game mode, the twist, the HUD, the result screen
`ApplyLevelDefinition`, the portal transition, `ALevelTwistDirector`, the HUD's level line and portal panel, the result lines, Restart.

### Step 8 – Console commands, tests, review
Ten commands, 52 tests, then a read-through on paper that changed three things no test had asked about (§9.8, §9.11, and the portal trying again to start its swarm if the spawner appears after it).

## 6A. Designer / Developer Setup

**Nothing is required.** The feature runs with engine shapes and no sound of its own.

Optional, when you have assets:

1. **A real portal.** Content Browser → right-click → **Blueprint Class** → search `Portal` → name it `BP_Portal`. In its Class Defaults:
   - **Portal → Visual → Vortex Effect**: a Niagara system. With **Hide Placeholder Vortex** ticked it replaces the shapes.
   - **Portal → Visual → Vortex Material**: a material for the shapes instead of the glow colours.
   - **Portal → Audio → Charge Sound** (turn on **Looping** in the Sound Wave), **Open Sound**, **Enter Sound**.
   Then open the game mode Blueprint the project uses (Project Settings → Maps & Modes → Default GameMode) → Class Defaults → **Portal → Portal Class** → `BP_Portal`.
2. **Level music.** The definitions are code. In `Private/GrantMoneyLevelSelection.cpp`, `MakeDefaultDefinitions`, add for example `Desert.Music = GrantMoneyAudio::DefaultSound(TEXT("/Game/Sound/Music/DesertTheme.DesertTheme"));` (and include `GrantMoneyAudio.h`). Empty keeps the game mode's Main Music.
3. **A different boss.** `Desert.BossClass = AYourBoss::StaticClass();` in the same function. Empty keeps the slime boss.
4. **Module 3 recordings.** After pressing Play: `GrantMoney.SingleLevel Plains`.

## 7. Tunable values

**`APortal`** (Class Defaults of `BP_Portal`, or the portal selected during Play)

| Property | Default | Effect |
|---|---|---|
| Charge Radius | 350 cm | Size of the charging zone (the disc shows it). |
| Charge Seconds | 20 s | Time in the zone to fill the bar. |
| Drain Per Second | 0.02 | Share of the bar lost per second outside the zone. 0 = never drains. |
| Enter Radius | 120 cm | How close to the centre the player must be to go through an open portal. |
| Swarm While Active | on | The spawner is in swarm mode while the portal is up. |
| Vortex Radius / Height / Tilt | 150 cm / 140 cm / 20° | Size and placement of the vortex. |
| Empty Vortex Scale / Open Vortex Scale | 0.4 / 1.3 | The vortex grows from 40% to full size with the charge, and to 130% when open. |
| Spin Speed At Empty / At Full | 60 / 260 °/s | The main spiral; the second turns the other way 1.7 times as fast. |
| Charging Color / Open Color | violet / cyan | Glow of the vortex, zone and beacon. |
| Beacon Height | 2500 cm | The thin marker above the portal. 0 = none. |
| Bar Height | 360 cm | Height of the charge bar. |

**`AGrantMoneyGameMode`** (Class Defaults, **Portal** and **Run**)

| Property | Default | Effect |
|---|---|---|
| Portal Class | `APortal` | What is spawned in the portal phase. |
| Portal Min / Max Distance | 700 / 1300 cm | How far from the player the portal appears, where the map allows. |
| Portal Transition Seconds | 1.2 s | Fade to black between entering and the next level loading. |
| Twist Director Class | `ALevelTwistDirector` | What runs a level's twist. |

**`UGrantMoneyCampaign`**: `ArrivalHealFraction` 0.25 (code default).

**`AEnemySpawner`** (new): Enemy Health Multiplier 1, Enemy Damage Multiplier 1, Require Clear Path To Player off. The game mode sets them from the level.

**`ABossEncounter`** (new): Boss Health Multiplier 1, Boss Damage Multiplier 1, Tint Boss off, Boss Color.

**Per level:** every row of the table in §4 is a line in `MakeDefaultDefinitions`.

**Console commands** (not in shipping builds)

| Command | What it does |
|---|---|
| `GrantMoney.StartCampaign` | A new campaign run from Grassy Plains with nothing carried. |
| `GrantMoney.NextLevel` | Goes to the next campaign level now, carrying the player. |
| `GrantMoney.SetLevel <Plains\|Desert\|Hell\|Highlands\|map number>` | A new run on that level. Plains, Desert and Hell continue the campaign from there; Highlands or a bare map number is played on its own. `0` = the map as set up in the Editor. |
| `GrantMoney.SingleLevel <Plains\|Desert\|Hell\|Highlands>` | That level on its own: no portal, the boss's death is Victory. |
| `GrantMoney.CampaignStatus` | Logs the mode, level, levels cleared, carried time and carried player. |
| `GrantMoney.SpawnPortal` | Ends the survival timer and the boss fight now and starts the portal phase. |
| `GrantMoney.PortalCharge <0..1>` | Sets the portal's charge. 1 opens it. |
| `GrantMoney.KillBoss` | Kills the boss through the normal damage path. |
| `GrantMoney.LevelTwist <0\|1>` | Level twists off or on. |
| `GrantMoney.TwistNow` | Fires this level's twist now. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read RunController, BossEncounter, GrantMoneyGameMode, GameOverWidget, MapCameraPlayerController, GameplayHudWidget, GrantMoneyLevelSelection, MapArrays, GeneratedFootprint, EnemySpawner, RewardTotem, and every component that holds something the player earned. Tell me what restarting does today, who decides that a dead boss means Victory, and where a stat boost pickup's bonus lives." |
| Plan | "I want three levels in one run: the map I have now as grassy plains, then a desert, then hell. When the boss dies on the first two a portal appears: a swirling vortex with a charging zone. I stand in the zone to charge it, if I step out it drains very slowly, and enemies swarm me the whole time. When it is full I walk in and the next level loads. I keep my level, XP, upgrades, permanent buffs and stat boosts. Hell's boss ends the run. Restart goes back to level 1 with nothing. All three levels load the same map file. No new assets. Tell me what has to live outside the world to survive the reload, what new run states you need, and which files you will add." |
| Maps | "Desert and Hell need their own layouts, not the Highlands island. Desert: wide and open, pinched into two lobes, low dunes with long ramps. Hell: tight arenas with gaps between them, joined to a middle one, tall jagged rock. Each generated level gets its own map number and its own storage so their seeds never collide. Prove every cell of each can be walked to." |
| Run states | "The boss dying on a level that has another one after it must not be a win. Add a portal phase and a level-complete state. Keep the rule that a dead player can never move the run forward, and make dying in the portal phase a loss. Find every place that switches on the run state." |
| Difficulty | "Later levels must be harder for a player who kept their build. One function on the enemy that multiplies its health and its damage, called wherever an enemy or a boss is spawned. Arrows, spit and slams have their own damage numbers: they must follow too." |
| Portal | "Charge rules as a plain struct: fill while occupied, slow drain otherwise, never below zero, opens once and stays open. Placement as pure map rules: the whole zone on the map, level ground, somewhere the player can walk to, a moderate distance away. Then the actor: engine shapes only for the vortex, spinning faster and growing with the charge, a different colour when open, a tall beacon so I can find it on a hilly map, a bar like the totem's. Slots for a Niagara system, a material and three sounds." |
| Carry | "A plain struct with capture and apply. Upgrades go back by granting them again, so do not copy their stat modifiers as well. Levels must come back without re-offering the upgrades for them. Health comes back as a fraction with a small heal. Test it with the real player character: after applying, every stat must equal the old player's exactly." |
| Level rules and twist | "Per level: run length, roster, health, damage and cap multipliers, boss name, colour and health, and one twist. Desert: a whole swarm of Flyers at once every so often. Hell: red circles that erupt around me, the first aimed where I am heading. Grassy Plains must change nothing." |
| HUD and result | "The HUD says 'Level 2/3: Desert', the phase line says what to do in the portal phase, and a bar at the bottom shows the charge and how far away the portal is and which way. Victory shows the run's totals. I cannot edit WBP_GameOver, so fold them into the two lines it already has, and keep a single level reading exactly as before." |
| Recording tools | "Console commands: start the campaign, go to the next level now with everything carried, set the level by name, play one level on its own with the old Victory, spawn the portal now, set its charge, kill the boss, fire the twist now, switch twists off." |
| Verification | "Test the campaign rules, the snapshot round trip, the new run states including death in the portal phase, the charge math, the portal in a ticking world, every level definition, the scaling at spawn, and the HUD text. Run every area you touched, then the whole suite. Tell me what only I can check by playing." |

## 9. Common Mistakes

All of these happened during this work.

### 9.1 A parameter named like an engine member
The first build stopped in Unreal Header Tool: `SetBarVisible(bool bVisible)` on a scene component "shadows" `USceneComponent::bVisible`, which UHT refuses. Renamed the parameter.

### 9.2 A class used through `TSubclassOf` needs its header
`ApplyLevelDefinition` assigns `Definition.BossClass` to the encounter. With only a forward declaration of `AEnemyBase` the build fails deep inside `SubclassOf.h` with "use of undefined type". The fix is one include; the lesson is to read the *note* lines of the error, which name the real file.

### 9.3 A test that already owned the name "Desert"
An existing SCRUM-X2 test registered a made-up level called `Desert` and expected the level count to grow by one. With a real Desert built in, registering it replaced the real one and the count stayed. The test level is now `Canyon`. First run of the area: 1 of 2.

### 9.4 Arenas that could touch
The Shards test counts the arenas by walking a circle round the map. Three seeds of twelve gave six instead of five. Two causes: the jagged edges split one arena into two runs of cells, and the seed's nudge was large enough that two neighbouring arenas could, on some seed, merge. The nudge is now small enough that a gap always remains, and the test smooths single stray samples.

### 9.5 Restoring XP the obvious way re-offers every upgrade
Setting the Experience stat on the new player to the saved total makes `ULevelComponent` level up through every threshold again, and each level-up queues an upgrade choice: a level 6 player would arrive to five choices on top of the upgrades they already have. Caught on paper before any test. `RestoreProgress` writes the level, the XP into it and the total in one silent step.

### 9.6 Restoring health the obvious way is a hit
Lowering a fresh player's health to the saved fraction through the damage path would play the hurt sound. `RestoreHealthFraction` sets the value and reports a change of 0.

### 9.7 The player's start was chosen before the map was shaped
SCRUM-X2 reshapes a generated map the first time its terrain is asked for. The game mode picks the player's start cell from the map data *before* that. With one generated map that was invisible; with three shapes it could put the player on the previous shape's safe cell. `ATileMapRenderer::ApplyLevelDefinition` now shapes and seeds the map at once. Found by reading, covered by a test.

### 9.8 A spawn ring bigger than the arena
On paper: Hell's arenas are about 17 m across and the spawner's ring starts at 9 m. With the clear-path rule on, a player standing in the middle of an arena would leave roughly one random spot in twenty valid. Hell now sets the ring to 6 to 15 m and gives each enemy 24 tries. Not measured in play.

### 9.9 A test that travelled
A game mode test asserted that "with no campaign there is nowhere to travel". The headless test world does have a game instance, so there was a campaign, and the call asked the engine to open a level from inside a test. The assertion was wrong and was removed; no test calls `Travel`.

### 9.10 Two wrong guesses about the player in tests
"Half health" was computed as damage of half the maximum after a max-health boost; the player's max-health boosts do not heal, so that left a third. And `CanDash` is false for a test player whose movement is frozen. Both were the test's mistake; the snapshot stores a fraction and the test now reads the dash's charges.

### 9.11 The boss health command and the multiplier
`GrantMoney.BossHealth` healed the boss by the number typed. With Hell's x3 that left the bar a third full. It now heals to the real maximum. The number typed is still the *base*: `GrantMoney.BossHealth 100` on Hell is a 300-health boss. Use `GrantMoney.KillBoss` to end a fight.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Levels` (the two existing tests, after the new code) | 1 of 2 (§9.3) |
| `--filter GrantMoney.Levels` (with the new tests) | 6 of 6 |
| `--filter GrantMoney.Map` | 6 of 7 (§9.4), then 7 of 7 |
| `--filter GrantMoney.Run` | 37 of 37 |
| `--filter GrantMoney.Campaign` | 16 of 18 (§9.9, §9.10), then 18 of 18 |
| `--filter GrantMoney.Portal` | 11 of 11 |
| `--filter GrantMoney` (the whole suite, twice: before and after the changes in §6 Step 8) | 378 of 378 both times |

Per area in the last run (before → now): Boss 25 → 28, Campaign 0 → 18, Combat 53 → 56, Enemies 30 → 31, Levels 2 → 6, Map 4 → 7, Portal 0 → 11, Progression 16 → 17, Run 32 → 37, UI 13 → 16. Unchanged and still passing: Audio 4, Effects 12, Environment 3, Movement 17, Pickups 29, Rewards 22, Terrain 17, Weapons 47.

What the world tests use: the real `AGrantMoneyPlayerCharacter` for the snapshot (two of them in one world, standing in for "before" and "after" the map load), the real run controller, boss encounter, spawner and slime boss, and a plain character standing in for the player at the portal. **No test loads a map**: the level change itself (`OpenLevel`, the game instance surviving it, the new world being built as the next level) is put together from tested pieces and has not been run. The game mode's portal transition (input lock, invulnerability, fade, timer) and the Restart button are not tested either.

### Pending: not verified in the Editor

None of the following has been observed:

- The level change: that entering the portal fades out, reloads `PlayGame1` as the Desert, and the player arrives with their level, upgrades, attacks, buffs and health; the same into Hell.
- What the Desert and Hell look like: the sand and lava colours through the engine's basic material, the tinted boundary walls, the tinted sun, whether Hell is too dark to read, whether the Desert's dunes read as dunes.
- Hell's layout in play: whether the necks are comfortable, whether enemies get caught on the gaps despite the clear-path rule, how Flyers and Brutes behave at the gaps, whether enough enemies spawn.
- The portal: what the vortex looks like, whether it reads as a swirl from the game camera, the beacon from across the map, the bar facing the camera, the zone disc on uneven ground.
- Where the portal appears on each real level, including next to props on Grassy Plains.
- The swarm: whether twenty seconds in the zone is survivable on each level, and whether stepping out is ever worth it.
- The HUD: the level line, the portal panel and its direction words against the real camera, the toasts.
- The result screen: that the longer lines fit `WBP_GameOver`'s text blocks, Victory after Hell, Game Over on a later level.
- Restart from both screens returning to a fresh Grassy Plains.
- The twists in play: the Flyer swarm's size, the eruptions' timing and damage.
- The scaled bosses: their colours, and whether x1.8 and x3 health is a fair fight for a carried build.
- Music across a level change (each level restarts the main theme).
- Every console command as typed.
- Balance of the whole campaign, and its length (about ten minutes of survival plus three bosses and two portals).
- Frame rate on Hell with the higher enemy cap.
- A packaged build.

**Developer check (yes/no):**

1. On Grassy Plains, is everything before the boss dies exactly as in Module 3?
2. When the Plains boss dies, does a portal appear (no Victory screen), with a beacon you can see?
3. Do enemies of every type start swarming as soon as it appears?
4. Does the bar fill while you stand in the circle, and reach full in about 20 seconds?
5. When you step out, does the bar go down, but only slowly?
6. At 100%, does the vortex change colour and grow?
7. Does walking into the vortex fade the screen and load the Desert?
8. In the Desert, do you still have your level, your upgrades and attacks, and your totem buffs?
9. Does the HUD read "Level 2/3: Desert"?
10. Does the Desert look like sand dunes, with a different shape from the Highlands island?
11. Does a swarm of Flyers arrive together every half minute or so?
12. Does the Desert's boss have its own name and colour, and does killing it open another portal?
13. Does Hell look like dark rock arenas with gaps between them, and can you walk to every arena?
14. Do red circles appear around you in Hell and hurt if you stay in them?
15. Does killing Hell's boss show Victory with "3/3 levels" and a score?
16. Does Restart from that screen put you back on Grassy Plains at level 1 with no upgrades?
17. If you die on the Desert, does Game Over say you fell on level 2/3, and does Restart go to Grassy Plains?
18. Does dying while charging a portal end the run as Game Over?
19. Does `GrantMoney.SingleLevel Plains` give the old flow (boss dies, Victory, no portal)?
20. Does `GrantMoney.Highlands` still work, with Victory at its boss?
21. Is each level harder than the one before, but beatable with a carried build?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- Enemies still walk straight at the player. The clear-path rule only decides where they *spawn*; a player who then walks round a gap in Hell can leave enemies pushing against a wall. Flyers are stopped by the boundary wall too.
- The portal's zone disc and the vortex are flat and level. Only the 3 x 3 cells under the portal are guaranteed level, so on Hell the edge of the disc can cut into a slope or hang over a drop.
- The charging zone is measured on the ground plane: a player on a ledge above the disc still charges it.
- All portal sounds are empty, and no level has its own music: each level restarts the main theme, and the boss theme is the same on all three.
- The bosses are the same slime boss with a new name, colour and health.
- The twists are the only per-level hazards. There is no sandstorm, no lava that hurts.
- XP per kill is not scaled with difficulty.
- A debug health value (`GrantMoney.PlayerHealth`) is a base stat and is not carried; type it again on each level.
- The level definitions are code, not assets: changing a roster means editing `MakeDefaultDefinitions` and rebuilding.
- Props on Desert and Hell depend on the map's populator rules (SCRUM-X2: only rules listing tile ID 1 scatter on generated maps). Not checked.
- The swarm uses the level's roster with every entry unlocked, including its `MaxAlive` limits; it is as heavy as the end of the level, not heavier.
- `GrantMoney.SpawnPortal` on the final level works, and going through shows Victory: there is nowhere to go.
- A run cannot be saved or resumed: closing the game ends it.

## 12. Extension Ideas

- A fourth and fifth level: add a definition and a name to `UGrantMoneyCampaign::MakeDefaultLevelOrder`.
- A boss class per level, through the `BossClass` slot.
- Level music and a per-level boss theme, through the `Music` slot and a matching one for the encounter.
- A choice of portals (two portals, two different next levels).
- A reward for charging without leaving the zone.
- Lava cells in Hell as a third terrain colour that hurts.
- Enemy pathing round gaps, which would let Hell's necks be narrower.
- Definitions as data assets, so levels can be tuned without a rebuild.

---

## Update: difficulty settings page

All difficulty numbers are in **Edit > Project Settings > Game > Difficulty** (`UDifficultyProjectSettings`). They are saved to `DefaultGame.ini` and count from the next time a level starts. Untouched, the page holds the level definitions' own numbers and changes nothing.

**All Levels** (dials on top of every level, 1 = unchanged): **Enemy Amount**, **Spawn Speed**, **Enemy Health**, **Enemy Damage**, **Boss Health**.

**Each Level:**

| Property | Plains | Desert | Hell | Highlands |
|---|---|---|---|---|
| Round Seconds | 600 | 600 | 600 | 600 |
| Enemy Amount | 1 | 1.2 | 1.4 | 1 |
| Enemy Health | 1 | 1.6 | 2.4 | 1 |
| Health Growth | 2.5 | 2.5 | 2.5 | 2.5 |
| Enemy Damage | 1 | 1.3 | 1.7 | 1 |
| Boss Health | 1 | 1.8 | 3 | 1 |

Changing **Round Seconds** also moves the arrival of the new enemy types, so all of them still come in a short round.

The shape of the ramp is on `BP_EnemySpawner` → **Class Defaults** → **Difficulty** (alive at once, wave size and seconds between waves, each at the start and the end, and the curve) and **Spawning > Breather**. The page multiplies those.

`FDifficultySettings::ApplyTo` puts the numbers into the level definition just before `AGrantMoneyGameMode::ApplyLevelDefinition`. Tests: `Levels.Difficulty.UntouchedSettingsChangeNothing`, `SettingsReachTheLevel`, `SpawnSpeedShortensTheInterval`. Not checked in the Editor: how the page looks, and how any changed number feels.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the run, boss, game mode, result screen, HUD, level selection, map, spawner, totem and progress components. | The developer described the three levels and the portal, and chose one branch and one map file. |
| 2 | Wrote the production code in the order of §6: maps and definitions, run states, difficulty, portal, campaign and snapshot, game mode, twist, HUD, result screen, console commands. The first build stopped in UHT (§9.1), the second on a missing include (§9.2), the third built. | None needed. |
| 3 | Ran the existing level tests against the new code: 1 of 2 (§9.3). Fixed the test's level name. | None needed. |
| 4 | Wrote the tests area by area and ran each: Levels 6 of 6; Map 6 of 7, then 7 of 7 after §9.4; Run 37 of 37; Campaign 16 of 18, then 18 of 18 after §9.9 and §9.10; Portal 11 of 11. | None needed. |
| 5 | Added the HUD's portal test and ran the whole suite: 378 of 378. | None needed. |
| 6 | Reviewed the flow on paper and changed three things no test had asked about: Hell's spawn ring (§9.8), the boss health command (§9.11), the portal trying again to start its swarm. Ran the whole suite again: 378 of 378. | Play checks left to the developer (§10 Pending). |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X5\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000` so nothing ends the take. **Type it again after every level change**: it is not carried.
- To have something to carry: `GrantMoney.GiveUpgrade OrbitBlades 2`, `GrantMoney.GiveUpgrade Shockwave`, `GrantMoney.GiveUpgrade Damage 3`, then `GrantMoney.GiveXp 60` and answer the level-up choices. Charge one totem if you want a buff in the list.
- `GrantMoney.SkipToBoss` ends the survival timer; `GrantMoney.KillBoss` kills the boss once it has appeared.
- `GrantMoney.SpawnPortal` starts the portal phase without a boss fight; `GrantMoney.PortalCharge 0.9` jumps the charge.
- `GrantMoney.SetLevel Desert` / `GrantMoney.SetLevel Hell` start a run on that level (nothing carried). `GrantMoney.NextLevel` goes on with everything carried.
- `GrantMoney.TwistNow` fires the level's twist; `GrantMoney.LevelTwist 0` turns twists off for a clean take (`1` to turn them back on).
- `GrantMoney.SpawnerEnabled 0` and `GrantMoney.ClearEnemies` give an empty level for the overview screenshots.
- To look at the whole level or select an actor during Play: **F8**, fly or click in the Outliner; **F8** again to return.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | The **Plan** prompt from §8 in the AI chat. |
| `01b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | The AI's reply saying what lives on the game instance (the campaign and the snapshot), the two new run states and the files it will add, if you have it. |
| `02a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/GrantMoneyLevelSelection.cpp`, `MakeDefaultDefinitions`: the whole **Desert** block, from `FGrantMoneyLevelDefinition Desert;` to `Result.Add(Desert);`. |
| `02b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Same function: the whole **Hell** block. |
| `02c-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/GeneratedFootprint.cpp`, `GenerateShards`: from the lobe loop to the end of the cell loop. |
| `02d-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Public/CampaignProgress.h`: the class comment and the functions down to `BossDefeatOpensPortal`. |
| `02e-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/RunController.cpp`: `RequestBossDefeated`, `RequestPortalPhase`, `RequestLevelComplete` and the `switch` in `TryTransition`. |
| `02f-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/PortalLogic.cpp`: `FPortalCharge::Advance` and `SetProgress`. |
| `02g-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/Portal.cpp`, `AdvanceCharge`: from the occupied check to the `OnEntered` broadcast. |
| `02h-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/PlayerRunSnapshot.cpp`, `FPlayerRunSnapshotter::Apply`: steps 1 to 7. |
| `02i-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/GrantMoneyGameMode.cpp`: `HandlePortalEntered` and `TravelToNextLevel`. |
| `02j-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/EnemyBase.cpp`, `ApplyDifficultyScaling`. |
| `03a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | During Play, `GrantMoney.SpawnPortal`, **F8**, select **Portal** in the Outliner: Details, **Portal → Charge** and **Portal → Swarm** (Charge Radius 350, Charge Seconds 20, Drain Per Second 0.02, Enter Radius 120, Swarm While Active). |
| `03b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Same selection: **Portal → Visual** (the vortex sizes, the two spin speeds, the two colours, Beacon Height, the empty Vortex Effect and Vortex Material slots) and **Portal → Audio** (three empty sound slots). |
| `03c-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `GrantMoney.SetLevel Hell`, **F8**, select **EnemySpawner**: Details, **Difficulty** (Enemy Health Multiplier 2.4, Enemy Damage Multiplier 1.7, Max Active Enemies 8 and 42), **Spawning → Roster** expanded (five entries) and **Placement** (Require Clear Path To Player ticked). |
| `03d-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Same session, select **BossEncounter**: **Boss** (Boss Display Name "Infernal Slime", Boss Health Multiplier 3, Tint Boss ticked, Boss Color). |
| `03e-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Same session, select **LevelTwistDirector**: **Twist → Settings** expanded (Type Fire Eruptions, First Delay 20, Interval 9, Count 3, Radius 220, Scatter Radius 600, Fuse 1.6, Damage 12) and Damage Multiplier 1.7. |
| `03f-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Same session, select **TileMapRenderer**: **Terrain** with **Terrain Settings** and **Terrain Theme** expanded (Hell's seed 6660, 6 steps, the dark top colour, the red side colour, Tint Boundary Wall ticked). |
| `04a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Grassy Plains from above: fresh Play, spawner off and enemies cleared, **F8**, fly up until the whole map is in frame. |
| `04b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Desert from above: `GrantMoney.SetLevel Desert`, spawner off and enemies cleared, `GrantMoney.LevelTwist 0`, **F8**, the whole basin in frame so the two lobes and the pass show. |
| `04c-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Hell from above: `GrantMoney.SetLevel Hell`, same setup, the central arena and the five around it in frame. |
| `05-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | The portal phase on Grassy Plains. With upgrades and health set up: `GrantMoney.SkipToBoss`, wait for the boss, `GrantMoney.KillBoss`. Hold while the portal appears (the toast, the HUD's portal line, the beacon). Walk to it while the swarm arrives. Stand in the circle until the bar is about half. Step out for ten seconds and keep fighting (the bar drops a little). Step back in. |
| `06-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | Through the portal. Continue from 05 (or `GrantMoney.PortalCharge 0.9` in the circle). The bar fills, the vortex changes colour and grows. Walk into the vortex: the fade, the Desert loads, the level toast. Hold on the HUD: "Level 2/3: Desert", the same character level, the same upgrade list and buffs. Move a few steps so the carried attacks are seen working. |
| `07-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | The Desert. `GrantMoney.PlayerHealth 100000`. Walk across a dune and through the pass. `GrantMoney.SpawnerTime 60` so Flyers and Archers are in the mix, fight for 15 seconds, then `GrantMoney.TwistNow` (the Flyer swarm arrives from all sides). `GrantMoney.SkipToBoss`, hold on the yellow "Dune Tyrant" and its bar, `GrantMoney.KillBoss`, and the second portal appears. |
| `08-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | Into Hell and its twist. From 07: `GrantMoney.PortalCharge 1`, walk in, Hell loads ("Level 3/3: Hell", upgrades still there). `GrantMoney.PlayerHealth 100000`. Walk from the central arena through a neck into an outer arena, with a ramp or a jump on the way. `GrantMoney.SpawnerTime 60`, fight Brutes and Spitters for 15 seconds, then stand still for `GrantMoney.TwistNow` (three red circles fill and erupt) and walk out of the next one. |
| `09-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | The end of the run. On Hell with the carried build: `GrantMoney.SkipToBoss`, hold on the red "Infernal Slime", fight it for a few seconds, `GrantMoney.KillBoss`. The Victory screen appears (no portal). |
| `09a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | The Victory screen from 09: the title, "Survived … - 3/3 levels" and "XP: … - Score …". |
| `10-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | Restart. From the Victory screen click **Restart**. Grassy Plains loads: hold on the HUD showing "Level 1/3: Grassy Plains", character level 1, no upgrade list, no buffs. |
| `10a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | Game Over on a later level: fresh Play, `GrantMoney.NextLevel`, don't raise your health, let the enemies kill you. The Game Over screen reading "Survived … - fell on level 2/3". |
| `11-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | The Module 3 flow. Fresh Play, `GrantMoney.SingleLevel Plains`, `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.KillBoss`: the Victory screen appears straight away, no portal, reading "Survived …" and "XP: …" as in Module 3. |
| `12-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | Live tuning. `GrantMoney.SpawnPortal`, `GrantMoney.SpawnerEnabled 0`, `GrantMoney.ClearEnemies`. Stand in the circle to about a third, step out and watch the slow drain. **F8**, select **Portal**, set **Drain Per Second** to 0.3 and **Charge Seconds** to 5, **F8** back: outside the bar now empties in a few seconds, inside it fills in five. Then **F8**, set **Vortex Radius** to 300 and **Spin Speed At Full** to 700, **F8** back and charge it to full. |
| `13a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` | `Private/GrantMoneyLevelSelection.cpp`: the Plains definition with its ten-minute run, ramp, health growth and roster. |
| `13-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` | The ten-minute curve, shortened: Plains, `GrantMoney.PlayerHealth 100000`, then hold for a few batches each at `GrantMoney.SpawnerTime 30`, `240`, `480` and `600`. `GrantMoney.SpawnerTime -1` afterwards. |
