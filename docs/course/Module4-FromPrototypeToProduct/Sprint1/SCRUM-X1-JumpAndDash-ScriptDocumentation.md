# SCRUM-X1 – Player Jump and Dash

## Module 4 Sprint 1 – Development and Recording Guide

`SCRUM-X1` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the first Module 4 feature: the player can now **jump** (Space) and **dash** (Left Shift). The jump is tuned as a height in centimetres and forgives slightly early or late presses. The dash is a short straight burst with a cooldown, one air dash per airtime and a brief immunity window; it shows on the HUD and can be shortened by a new upgrade, **Quick Step**. It comes first because the hilly terrain in SCRUM-X2 needs a jump that clears one terrain step.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written. The project builds, and the scoped Automation tests pass (run by the AI session, 2026-12-18): `GrantMoney.Movement` 17 of 17 (all new), plus every area whose files were touched: `Combat` 33 of 33, `Progression` 13 of 13, `UI` 12 of 12, `Run` 28 of 28, `Pickups` 29 of 29, `Rewards` 22 of 22. **Nothing has been played in the Editor yet.** How the jump and dash look and feel is the developer's check: see §10 Pending.

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project or engine source (for example the engine's `Character.cpp` jump rules). Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no floor, no controller and no screen. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X1 | Further improve movement: add a responsive, tunable jump and a dash ability, ready for the stepped terrain that follows. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| Space jumps; height, gravity and air control are tunable | `AGrantMoneyPlayerCharacter` **Movement\|Jump** properties, pushed to the movement component by `ApplyJumpSettings` | Test `Movement.Player.JumpReachesItsHeight` (a real jump in a ticking world peaks within 12 cm of `JumpHeight`) |
| The jump clears one terrain step (about 100 cm) and cannot clear the boundary wall (300 cm) | Default `JumpHeight` 160 cm | Tests `Movement.JumpMath.HeightVelocityAndDistance`, `Movement.Player.JumpReachesItsHeight` |
| Coyote time and jump buffering | `FJumpAssistState` (pure), the engine hook `ACharacter::CanJumpWhileFalling` | Tests `Movement.JumpAssist.CoyoteTime`, `Movement.JumpAssist.JumpBuffer`; the world jump test goes through the coyote path |
| Left Shift dashes along the movement input, or the facing direction with no input | `UDashComponent::RequestDash`, `FDashMath::ResolveDirection` | Tests `Movement.DashLogic.DurationLimitAndMath`, `Movement.DashComponent.TravelsItsDistanceThenCoolsDown` |
| Fixed distance and duration, cooldown, state machine Ready → Dashing → Cooldown | `FDashState` (pure), driven by `UDashComponent` | Tests `Movement.DashLogic.*` (5), `Movement.DashComponent.TravelsItsDistanceThenCoolsDown` (a real dash covers 450 cm ± 15 in about 0.18 s, flat and straight) |
| Works in the air, one air dash per airtime | `FDashSettings::MaxAirDashes` | Test `Movement.DashLogic.AirDashLimitResetsOnLanding` |
| Stops at walls, never teleports | The dash is a root motion source on the movement component, so the capsule is swept like any other move | Read from source. Not observed against a wall: see §10 Pending |
| Cannot leave the playable map | The dash is shortened to keep the player's centre on playable cells (`FSpawnArena`, the boss lunge's rule) | Test `Movement.DashComponent.StaysInsideThePlayableArea` |
| Optional immunity during the dash | `UHealthComponent::AddInvulnerability` / `RemoveInvulnerability`, used by the dash for `InvulnerabilitySeconds` | Tests `Combat.HealthComponent.InvulnerabilitySources`, `Movement.DashComponent.InvulnerabilityFollowsTheDash` |
| Neither fires while paused, after the run ends or when dead | `IsMovementAbilityBlocked` / `UDashComponent::IsBlocked`; the runtime input actions also do not trigger while paused | Test `Movement.DashComponent.BlockedWhilePausedDeadOrRunOver` |
| Input made in C++, no new assets, keys editable | `BuildAbilityMappingContext`, `JumpKeys` / `DashKeys` | Test `Movement.Player.RuntimeMappingContextMapsTheKeys`. Real key presses: §10 Pending |
| Dash readiness on the HUD | A dash bar under the XP bar in `UGameplayHudWidget` | Tests `UI.GameplayHud.DashBarFollowsTheCooldown`, `UI.RunHudFormat.DashReadout`. Layout: §10 Pending |
| An upgrade can shorten the cooldown | New `DashCooldown` stat, new **Quick Step** upgrade | Tests `Movement.DashComponent.CooldownUsesTheDashCooldownStat`, `Progression.UpgradeComponent.Defaults` |
| Animation and sound slots | `JumpAnimation`, `DashAnimation`, `JumpSound`, `LandSound`, `DashSound` (all empty by default) | Test `Movement.Locomotion.PoseSelection`. Empty slots change nothing; assigning them is SCRUM-X7 |
| Other code can knock the player back safely | `AGrantMoneyPlayerCharacter::ApplyKnockback` | Test `Movement.Player.KnockbackEndsTheDash` |

**Related tickets:** SCRUM-33 (stats and health), SCRUM-36 (upgrades), SCRUM-43 (the boss lunge this dash is modelled on), SCRUM-X2 (terrain, needs the jump), SCRUM-X3 (the Brute's slam uses `ApplyKnockback`), SCRUM-X7 (assigns the animation slots).

---

# Part A – Change Report

## Milestone Summary

The player has a jump and a dash. Both are created entirely in C++: no input asset, no widget Blueprint and no map change. The rules are pure structs (`FJumpAssistState`, `FDashState`) that can be tested with plain numbers, and thin glue on the character and a new `UDashComponent` applies them to the movement component.

## Files Created

| File | Purpose |
|---|---|
| `Public/DashLogic.h`, `Private/DashLogic.cpp` | `FDashSettings`, `FDashState` (Ready → Dashing → Cooldown, charges, air-dash limit, immunity timer) and `FDashMath`. No world access. |
| `Private/DashLogicTests.cpp` | 5 tests, `GrantMoney.Movement.DashLogic.*`. |
| `Public/DashComponent.h`, `Private/DashComponent.cpp` | `UDashComponent`: moves the owner, keeps it on the map, grants immunity, reads the `DashCooldown` stat, plays `DashSound`, three dev console commands. |
| `Private/DashComponentTests.cpp` | 8 tests in a ticking test world: `GrantMoney.Movement.DashComponent.*` (5) and `GrantMoney.Movement.Player.*` (3). |
| `Public/PlayerMovementLogic.h`, `Private/PlayerMovementLogic.cpp` | `FJumpMath` (height ↔ launch speed, air time, distance), `FJumpAssistState` (coyote time, jump buffer), `FPlayerLocomotion` (which animation slot to show). |
| `Private/PlayerMovementLogicTests.cpp` | 4 tests, `GrantMoney.Movement.JumpMath.*`, `JumpAssist.*`, `Locomotion.*`. |
| `docs/course/Module4-FromPrototypeToProduct/Sprint1/SCRUM-X1-JumpAndDash-ScriptDocumentation.md` | This document. |

## Files Modified

| File | Change | Why |
|---|---|---|
| `Public/GrantMoneyPlayerCharacter.h`, `Private/GrantMoneyPlayerCharacter.cpp` | Jump properties and `ApplyJumpSettings`; `RequestJump`, `RequestDash`, `ApplyKnockback`, `IsMovementAbilityBlocked`; runtime input actions and mapping context; `Dash` component; `JumpAnimation` / `DashAnimation`; `JumpSound` / `LandSound`; `GrantMoney.JumpHeight` command. The actor now always ticks (it used to tick only for the built-in idle/jog animation). | The player owns input and the jump; the tick runs coyote time and the jump buffer. |
| `Public/HealthComponent.h`, `Private/HealthComponent.cpp` | `AddInvulnerability(FName)`, `RemoveInvulnerability(FName)`, `IsInvulnerable()`; `ApplyDamage` returns 0 while any source is registered. | The smallest hook that makes all damage (contact, projectiles, console) respect dash immunity, because all of it already goes through `ApplyDamage`. |
| `Public/GrantMoneyStatTypes.h` | New stat `DashCooldown`, added at the end of the enum. | Lets upgrades and buffs shorten the dash cooldown. |
| `Private/UpgradeComponent.cpp` | New upgrade **Quick Step** (`DashCooldown`, multiplicative −0.15, 4 stacks) in the default pool. | The upgrade hook the ticket asked for. |
| `Public/RunHudFormat.h`, `Private/RunHudFormat.cpp` | `FormatDash`; `FormatStatName` knows `DashCooldown`. | HUD text for the dash bar. |
| `Public/GameplayHudWidget.h`, `Private/GameplayHudWidget.cpp` | A dash bar under the XP bar, refreshed every tick. | Dash readiness on the HUD. |
| `Private/HealthComponentTests.cpp`, `RunHudFormatTests.cpp`, `GameplayHudWidgetTests.cpp`, `UpgradeComponentTests.cpp` | One new test in each of the first three; the upgrade defaults test now expects six upgrades and checks Quick Step. | Cover the changed logic. |

## Files Not Changed

- `Game/Content/**`: no asset or map was created or edited. `IMC_MapCamera` and the `IA_*` assets are untouched.
- `MapCameraPlayerController`: the pause, level-up and result screens work as before. Jump and dash are blocked by asking the world whether it is paused, not by changing those screens.
- `BossLunge.h`: reused as it is (`FBossLungeMath::ComputeSafeDistance` keeps the dash on the map).

---

# Part B – Developer Implementation Guide

## 1. Objective

Give the player two movement abilities that feel good with default numbers, are easy to retune from the Details panel or the console, and expose clean hooks (stat, upgrade, HUD, knockback, animation, sound) for the features that follow.

## 2. Why This System Exists

Module 3's player could only walk. Module 4 adds stepped terrain (SCRUM-X2) that is crossed by walking ramps and jumping one step, and enemies whose attacks are meant to be dodged (SCRUM-X3: a slam that knocks back, a ground circle that fills, arrows). A jump and a dash are the player's answer to both.

## 3. Prerequisites

- Module 3 complete (player, stats, health, upgrades, HUD, run controller).
- The Unreal Editor closed while building.

## 4. Architecture Overview

```
Space / Left Shift
      │  runtime UInputAction + UInputMappingContext (made in C++, priority 1)
      ▼
AGrantMoneyPlayerCharacter
  RequestJump ──► FJumpAssistState (coyote, buffer) ──► ACharacter::Jump
  RequestDash ──► UDashComponent::RequestDash
                    ├─ FDashState (charges, cooldown, air limit, immunity timer)
                    ├─ FSpawnArena + FBossLungeMath::ComputeSafeDistance (stay on the map)
                    ├─ FRootMotionSource_ConstantForce on the movement component (the actual move)
                    ├─ UHealthComponent::AddInvulnerability("Dash")
                    └─ UStatsComponent::GetStatFromBase(DashCooldown, CooldownSeconds)
  ApplyKnockback ─► cancels the dash, then ACharacter::LaunchCharacter

UGameplayHudWidget ──reads──► UDashComponent::GetReadyFraction / GetCooldownRemaining / GetCharges
UUpgradeComponent  ──"Quick Step"──► DashCooldown stat modifier
```

## 5. Design decisions

| Decision | Reason |
|---|---|
| Jump is tuned as a **height in cm**, not a launch speed. | The terrain is built from steps of a known height. `ZVelocity = sqrt(2 × gravity × height)` keeps the jump height where it was set when the gravity scale changes. |
| Default `JumpHeight` 160 cm, gravity scale 2.5. | Clears a 100 cm step with 60 cm to spare, stays far below the 300 cm boundary wall, and the higher gravity makes the jump short and snappy (about 0.72 s in the air). |
| The dash is a **root motion source**, not a teleport, a launch or a temporary speed change. | The movement component sweeps the capsule, so walls stop it; it overrides input and gravity for its length, so it behaves the same on the ground and in the air; and it does not touch `MaxWalkSpeed`, which the `MoveSpeed` stat owns. |
| The dash is **flat**: an air dash does not fall until it ends. | A predictable gap-crosser for the terrain. |
| A dash shortened at the map edge ends at a **standstill**; a full dash ends at no more than top walking speed. | Found by a test: an air dash that stopped at the edge kept 600 cm/s of momentum and drifted off the map. |
| Immunity is a set of **named sources** on `UHealthComponent`, not a bool. | The portal (SCRUM-X5) or another ability can add its own without the dash ending it early. |
| The dash cooldown's base number lives on the component; the stat holds only modifiers. | Same pattern as the weapon's damage (`GetStatFromBase`). Nothing has to remember to set a base stat. |
| Dash immunity also dodges `ApplyKnockback` (unless the caller forces it). | An immune dash should get through the Brute's slam. |
| One stored dash by default; `MaxCharges` exists for a later upgrade. | Simple first, extensible later. |
| Jump and dash keys live on the player (`JumpKeys`, `DashKeys`), mapped at runtime at priority 1. | No input asset can be added from C++. Priority 1 wins if `IMC_MapCamera` (priority 0) already uses the same key. |
| The dash bar is drawn by the existing C++ HUD. | `UGameplayHudWidget` already builds its whole layout in C++, so no widget Blueprint step is needed. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
The AI read the player character, the controller's pause rules (`RunUiPolicy`), how damage reaches `UHealthComponent`, the boss lunge (`BossLunge.h`) as the house pattern for a pure state machine, and the engine's own jump code. The engine read found `ACharacter::CanJumpWhileFalling`, a hook made for coyote jumps, which replaced a planned override of `CanJumpInternal`.

### Step 2 – The dash rules as a pure struct
`FDashState::TryStart`, `Advance`, `Interrupt`, `NotifyGrounded`. The cooldown counts only while no dash is in progress. Charges recharge one at a time. `Advance` returns at most one event (`DashEnded`, `ChargeRestored`).

### Step 3 – The jump rules as a pure struct
`FJumpAssistState::Press` answers "jump now?"; if not, the press is kept for `BufferSeconds`. `Advance` fires a kept press on landing. `NotifyJumped` closes the coyote window so it cannot be used for a double jump.

### Step 4 – `UDashComponent`
Starts the dash with a `FRootMotionSource_ConstantForce` (override mode, `Distance / Duration` cm/s, finish velocity clamped). It ticks **after** the movement component so the last slice of travel is applied before the component ends the dash. It shortens the dash with `FBossLungeMath::ComputeSafeDistance` when a built map exists.

### Step 5 – Immunity hook on `UHealthComponent`
`ApplyDamage` already is the single entry point for damage (engine damage reaches it through `OnTakeAnyDamage`), so one early-out covers everything.

### Step 6 – The player: input, jump, knockback, animation
`SetupPlayerInputComponent` creates two `UInputAction` objects and a `UInputMappingContext` with `NewObject`, maps the keys, adds the context to the local player's Enhanced Input subsystem and binds `ETriggerEvent::Started`. `BeginPlay` calls `ApplyJumpSettings`. `Tick` advances the jump assist and picks the animation pose.

### Step 7 – Stat, upgrade and HUD
`DashCooldown` stat, **Quick Step** upgrade, `FRunHudFormat::FormatDash` and the dash bar.

### Step 8 – Console commands and tests
Four dev commands (see §7) and 20 new tests.

## 6A. Designer / Developer Setup

Nothing is required: the feature works with no Editor step. Optional:

1. **Change the keys.** If the player is a Blueprint child, open it → Class Defaults → **Input** → `Jump Keys` / `Dash Keys`. Otherwise edit the two lists in the `AGrantMoneyPlayerCharacter` constructor.
2. **Tune while playing.** Press Play, F8, select the player in the Outliner. Jump values are under **Movement → Jump** on the actor; dash values are on the **Dash** component under **Dash**. After editing jump values in the Details panel during Play, run `GrantMoney.JumpHeight` with the new height so they are re-applied (or use the console command alone).
3. **Sounds.** Import sounds, then assign `Jump Sound` and `Land Sound` (player, **Audio**) and `Dash Sound` (Dash component, **Audio**). Empty slots are silent.
4. **Animations.** `Jump Animation` and `Dash Animation` (player, **Animation**) are empty; SCRUM-X7 covers assigning them. Empty slots keep the idle/jog behaviour.

## 7. Tunable values

**Player → Movement | Jump**

| Property | Default | Effect |
|---|---|---|
| `JumpHeight` | 160 cm | How high the feet rise. Keep it above one terrain step and well under the 300 cm wall. |
| `JumpGravityScale` | 2.5 | Higher = shorter, snappier jump for the same height. Also affects every fall and knockback. |
| `JumpAirControl` | 0.7 | Steering in the air, 0 to 1. |
| `CoyoteTimeSeconds` | 0.12 s | Grace period after walking off a ledge. 0 = off. |
| `JumpBufferSeconds` | 0.12 s | A press this early before landing still jumps. 0 = off. |

With the defaults (world gravity 980): launch speed about 885 cm/s, about 0.72 s in the air, about 434 cm forward at 600 cm/s move speed.

**Dash component → Dash**

| Property | Default | Effect |
|---|---|---|
| `DashDistance` | 450 cm | Length of one dash on open ground. |
| `DashDurationSeconds` | 0.18 s | Speed is distance ÷ duration (2500 cm/s by default). |
| `CooldownSeconds` | 1.5 s | Time to get a charge back, before `DashCooldown` modifiers. |
| `MinCooldownSeconds` | 0.25 s | Upgrades cannot go below this. |
| `MaxCharges` | 1 | Dashes that can be stored. |
| `MaxAirDashes` | 1 | Per airtime. 0 = none, −1 = unlimited. |
| `bInvulnerableWhileDashing` | true | Immunity from the start of each dash. |
| `InvulnerabilitySeconds` | 0.25 s | Length of that immunity. |
| `bKeepInsidePlayableArea` | true | Shorten a dash that would leave the map cells. |

**Other**

| Where | Value | Default |
|---|---|---|
| Player → Input | `JumpKeys` | Space, gamepad bottom face button |
| Player → Input | `DashKeys` | Left Shift, gamepad right face button |
| Player → Audio | `LandSoundMinFallSpeed` | 300 cm/s |
| Upgrade pool | Quick Step | −15% dash cooldown per pick, 4 picks (1.5 s → 0.6 s) |

**Console commands (not in Shipping builds)**

| Command | Effect |
|---|---|
| `GrantMoney.JumpHeight <cm> [gravityScale]` | Sets and applies the jump; logs launch speed, air time and distance. No arguments = just log. |
| `GrantMoney.DashCooldown <seconds>` | Sets the base cooldown and refills the dash. |
| `GrantMoney.DashDistance <cm> [seconds]` | Sets dash distance and optionally duration. |
| `GrantMoney.DashCharges <count> [airDashes]` | Sets stored dashes and optionally the air-dash limit. |

## Update: the slide (December 2026)

**Prompt:** "Set up a sliding mechanic" with a written description of a momentum slide: it keeps the speed you enter with, gains speed downhill, loses it slowly on the flat and quickly uphill, sharp turns cost speed, and jumps carry the speed on.

**How it plays.** Hold **Left Ctrl** (gamepad: left shoulder) while moving. The player leans back and glides. Let go to stand up. Jump out of it to keep the speed in the air, and land with the key held to glide on. A jump pressed just before landing keeps the speed even without the slide.

**Second prompt, after playing it:** "The slide mechanic is very slow. I would like it to have better momentum and work with the dash, carrying the acceleration from the dash. Still it would slow over time, but sliding downhill should be decently fast or at least faster, if you can make it editable for me."

**What that changed.** A slide now starts with a push, so it beats running on flat ground. A slide held through a dash, or started within a quarter of a second after one, takes 75% of the dash's speed along. Hills pull more than twice as hard going down and less than that going up. Speed now wears off faster the faster you are. All the numbers moved to a settings page.

**What changed.**

| File | Change |
|---|---|
| `Public/SlideProjectSettings.h` | New: the settings page, **Project Settings → Game → Player Slide**. |
| `DashComponent` | Says whether the last dash was cut short, so a dash stopped at the map edge passes no speed on. |
| `GrantMoney.Build.cs` | Uses the engine's `DeveloperSettings` module. |
| `Public/SlideLogic.h`, `Private/SlideLogic.cpp` | New, pure rules: how speed changes (`FSlideMath`), and when a slide starts, ends and carries over (`FSlideState`). |
| `Public/SlideComponent.h`, `Private/SlideComponent.cpp` | New: applies the rules to the movement component. |
| `GrantMoneyPlayerCharacter` | The key, the leaning pose, and a knockback ending the slide. |
| `PlayerMovementLogic`, `GrantMoneyCharacterVisualData.h` | A Slide pose and an optional slide animation slot. |
| `MainMenuLogic`, `MapCameraPlayerController.cpp` | The controls line names the slide key. |

**Design decisions**
- The slide first gave no speed of its own. Played, that was too slow, so it now starts with a push (`Start Boost`). The push never adds up: it stops at running speed plus the boost, and comes at most every 1.5 s.
- Hills are where the most speed comes from, so it shows best on Highlands, Desert and Hell. Grassy Plains is flat: there it is the push and the dash.
- The player has no Blueprint, so values on the player could only be changed during Play and were lost afterwards. A settings page is saved with the project and applies at once, during Play too.
- A slide that runs out needs a new press (or a jump). Otherwise holding the key while running would start and stop it over and over.
- The player keeps its normal collision shape. Sliding does not go under anything or dodge attacks.
- A dash without a slide still ends at running speed, as before. A dash cut short at the map edge passes no speed on.

**Tunable values.** In the Editor: **Edit → Project Settings → Game → Player Slide**. Leave the window open while playing: changes apply at once and are saved. The arrow beside a value puts the default back.

| Property | Default | Effect |
|---|---|---|
| `Start Speed` | 300 cm/s | Speed needed to start. Running is 600. |
| `Start Boost` / `Start Boost Cooldown` | 350 cm/s / 1.5 s | The push at the start, and how often you can get it. |
| `Dash Carry` / `Dash Carry Window` | 0.75 / 0.25 s | How much of the dash's speed (2500) goes into the slide, and how soon after the dash you must press. |
| `Slope Acceleration` | 4200 | **How fast hills make you.** |
| `Uphill Resistance` | 0.45 | How much hills hold you back going up. |
| `Max Speed` | 3200 cm/s | The fastest a slope can make you. |
| `Deceleration` / `Speed Drag` | 100 / 0.15 | **How quickly you slow down:** a fixed loss, and one that grows with speed. Lower = longer slides. |
| `End Speed` | 180 cm/s | The slide is over at this speed. |
| `Turn Rate Degrees` / `Sharp Turn Drag` | 150 / 0.9 | How fast you can steer, and what sharp turns cost. |
| `Landing Grace Seconds` | 0.12 s | Window for chaining jumps without losing speed. |

On the player itself: **Animation** → `Slide Animation`, `Slide Lean Degrees` (55), `Slide Feet Forward` (45); **Input** → `Slide Keys`.

**Verification.** The tests for the changed areas (`Movement`, `Boss`, `Levels`, `Campaign`, `Run`, `Menu`, `Player`, `Enemies`): 174 of 174. New tests: `Movement.Slide.*` (4, the rules) and `Movement.SlideComponent.*` (5, the real player on a floor and on a 20 degree slope in a ticking test world). Real key presses and the look of the pose are not verified in the Editor. After the second prompt: 219 of 219 tests passed for `Boss`, `Movement`, `Player`, `Menu`, `Run`, `Enemies` and `Combat`. New tests: `Movement.SlideComponent.StartsWithAPushAndCarriesTheDash` and `ReadsTheProjectSettings`. The developer played the first version; the faster one has not been played yet.

**Yes/no checks for the developer**
1. Does holding Left Ctrl while running start a low glide, and letting go end it?
2. On Highlands, do you clearly speed up downhill and slow down uphill?
3. Does a jump out of a slide keep its speed, and does landing with the key held glide on?
4. Do sharp turns cost more speed than gentle ones?
5. Does the leaning pose look acceptable until there is a slide animation?
6. Does Left Ctrl (or the gamepad's left shoulder) still do everything else it did before, if anything?
7. Is a slide clearly faster than running now, and much faster down a Highlands slope?
8. Does holding the slide through a dash shoot you forward and then slow down gradually?
9. Does a change under Project Settings → Player Slide take effect while you are playing, and is it still there after restarting the Editor?

## 8. AI Prompts by Stage

Adapted prompts for this lesson, written as the developer would type them.

| Stage | Prompt |
|---|---|
| Inspection | "Read CLAUDE.md. Then read the player character, the map camera player controller, RunUiPolicy, HealthComponent and BossLunge.h. Tell me how movement input, pausing and damage work today before you change anything." |
| Plan | "I want a jump on Space and a dash on Left Shift. I can't add input assets, so create the input actions in C++. Put the dash rules in a pure struct like BossLunge so they can be tested without a world. Tell me the files you will touch." |
| Jump | "Add a jump I can tune as a height in cm, with gravity scale and air control. It has to clear a 100 cm step and must not get over the 300 cm boundary wall. Add coyote time and jump buffering if the engine has a clean hook for it." |
| Dash | "Add the dash: fixed distance and duration, cooldown, one air dash per airtime, direction from movement input or facing. Move with the movement component so walls stop it, and keep the player on the playable map like the boss lunge does." |
| Immunity | "Make the player immune to damage for a short tunable time during the dash. Find the smallest hook: check how contact damage and projectiles reach HealthComponent first." |
| Hooks | "Show dash readiness on the gameplay HUD. Add a DashCooldown stat and a Quick Step upgrade that shortens the cooldown. Add empty animation and sound slots for jump, land and dash. Add a knockback function other code can call safely during a dash." |
| Verification | "Write tests for every rule, including a real dash and a real jump in a ticking test world. Run the Movement tests and every area whose files you changed. Report real numbers and list what you could not check without playing." |

## 9. Common Mistakes

All of these happened during this work.

### 9.1 An air dash that stopped at the map edge drifted off the map
- **Symptom:** test `StaysInsideThePlayableArea` failed: the player ended past the last playable cell, and a "full distance" dash measured 588 cm instead of 450.
- **Cause:** the dash ended with its exit speed clamped to top walking speed (600 cm/s). In the air nothing brakes that, so the player kept sliding after the dash.
- **Fix:** a dash that was shortened to stay on the map now ends at a standstill. The test measures distance at the moment the dash ends, not 0.4 s later.

### 9.2 A character with no controller has no movement mode
- **Symptom (caught while writing the test, from reading `ACharacter::PostInitializeComponents`):** in a test world the player has no controller, so the engine never gives the movement component a starting mode and nothing moves.
- **Fix:** the test scene sets `bRunPhysicsWithNoController` and calls `SetDefaultMovementMode()` itself. There is no floor, so the character starts falling, which is why the world jump test goes through the coyote window.

### 9.3 Float arithmetic in a test
- **Symptom (caught on review before the first build):** a first draft expected the immunity to end after `0.3 − 0.2 − 0.1` seconds. In 32-bit floats that leaves a few billionths of a second, so the player would still be immune.
- **Fix:** the test steps slightly past the boundary. The rule itself (`> 0`) is unchanged.

### 9.4 A test expectation that contradicted the rule
- **Symptom:** `CooldownUsesTheDashCooldownStat` expected a 0.1 s base cooldown with one Quick Step to become 0.085 s; it stayed 0.1 s.
- **Cause:** the floor is "the smaller of `MinCooldownSeconds` and the base cooldown", so a base below the floor becomes its own floor.
- **Fix:** the code was right; the expectation and its comment were corrected.

### 9.5 A slide that lost the dash's speed one frame later
- **Symptom:** `StartsWithAPushAndCarriesTheDash` measured 597 cm/s after a dash instead of about 1875, but only with the slide key held through the dash.
- **Cause:** the engine clamps a finished root motion source's speed when it cleans the source up, which is on the next move, after the slide had already taken the speed over.
- **Fix:** the dash turns that late clamp off when it ends. It already limits its own exit speed.

## 10. Verification

### Performed

| Test | Action | Result | Kind |
|---|---|---|---|
| Build | `python scripts/run_tests.py --filter GrantMoney.Movement` builds `GrantMoneyEditor` | Succeeded | Compiled |
| New area | `GrantMoney.Movement`, 2026-12-18 | **17 of 17 passed** (all new) | Automation test |
| Touched areas | `GrantMoney.Combat` 33/33, `GrantMoney.Progression` 13/13, `GrantMoney.UI` 12/12, `GrantMoney.Run` 28/28, `GrantMoney.Pickups` 29/29, `GrantMoney.Rewards` 22/22 | All passed (3 of these tests are new, 1 changed) | Automation test |

The whole `GrantMoney.*` suite was not run; the project rule is to run only the touched areas. `Boss`, `Weapons`, `Effects`, `Map`, `Environment` and `Audio` were not run.

**New tests**

| Group | Tests |
|---|---|
| `Movement.DashLogic` | `ReadyDashingCooldownReady`, `StoredChargesRechargeOneAtATime`, `AirDashLimitResetsOnLanding`, `InvulnerabilityWindowAndInterrupt`, `DurationLimitAndMath` |
| `Movement.JumpMath` / `JumpAssist` / `Locomotion` | `HeightVelocityAndDistance`, `CoyoteTime`, `JumpBuffer`, `PoseSelection` |
| `Movement.DashComponent` | `TravelsItsDistanceThenCoolsDown`, `InvulnerabilityFollowsTheDash`, `CooldownUsesTheDashCooldownStat`, `StaysInsideThePlayableArea`, `BlockedWhilePausedDeadOrRunOver` |
| `Movement.Player` | `KnockbackEndsTheDash`, `JumpReachesItsHeight`, `RuntimeMappingContextMapsTheKeys` |
| `Combat.HealthComponent` | `InvulnerabilitySources` |
| `UI.RunHudFormat`, `UI.GameplayHud` | `DashReadout`, `DashBarFollowsTheCooldown` |
| `Progression.UpgradeComponent` | `Defaults` (changed: six upgrades, Quick Step checked) |

### Pending: not verified in the Editor

The tests run with no floor, no controller, no keyboard and no screen. None of the following has been observed:

- Space and Left Shift actually trigger the jump and dash in Play. The runtime mapping context is tested as data; real key presses are not.
- Whether `IMC_MapCamera` already uses Space, Left Shift or the two gamepad buttons. The AI cannot read that asset. The new context has higher priority, so jump and dash would win and the old binding on that key would stop working.
- A jump from the real floor (the world test jumps through the coyote window because there is no floor), landing, and the jump buffer on landing.
- A ground dash on the real floor, a dash into the boundary wall, into a slime and off a ledge.
- How the jump and dash feel and look; the HUD dash bar's position, size and colour.
- Quick Step appearing in the level-up choice and visibly shortening the cooldown.
- Contact damage really being ignored during a dash in play (the health hook is tested directly, not through a slime).

**Developer check (yes/no):**

1. Does Space make the player jump, about shoulder height, and land cleanly?
2. Does Left Shift dash in the direction you are moving, and forwards when standing still?
3. Do the camera, movement and pause keys all still work as before?
4. Can you dash once in the air, and not a second time until you land?
5. Does a dash into the boundary wall stop at the wall?
6. Does the HUD show a dash bar under the XP bar that empties on a dash and refills in about 1.5 s?
7. With slimes around, does dashing through one avoid the hit?
8. While the pause menu, a level-up choice or Game Over is showing, do Space and Left Shift do nothing?
9. Does Quick Step show up as a level-up option after a few level-ups?

## 11. Known Limitations

- No jump or dash animation, sound or visual effect until assets are assigned (SCRUM-X7 for the model and animations).
- The dash follows the movement input from the last movement update; on the very first frame of a key press it can use the facing direction instead.
- The map check uses the flat cell grid. SCRUM-X2's terrain heights are not considered by the dash: a dash into a raised step is stopped by collision.
- `JumpGravityScale` applies to the player all the time, so falls and knockbacks are faster than in Module 3.
- Jump values edited in the Details panel during Play need `GrantMoney.JumpHeight` (or `ApplyJumpSettings`) to take effect.
- Enemies have no dash-aware behaviour yet.

## 12. Extension Ideas

- A second dash charge or an extra air dash as upgrades (`MaxCharges`, `MaxAirDashes` are ready).
- A dash trail and a landing dust effect, bound to `UDashComponent::OnDashStarted` / `OnDashEnded` and `Landed`.
- Variable jump height (hold to jump higher) through the engine's `JumpMaxHoldTime`.
- Dash damage: hurt enemies passed through.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the project rules, the Module 4 plan, the player, controller, health, stats, upgrades, HUD and boss lunge. | Scope came from the Module 4 plan: jump before terrain. |
| 2 | Read the engine's `Character.cpp` and `CharacterMovementComponent.cpp` for the jump rules and root motion handling instead of working from memory. | Found `CanJumpWhileFalling` and confirmed an override root motion source suspends gravity and input. |
| 3 | Wrote the two pure rule structs, then the component, the health hook, the player glue, the stat, upgrade and HUD. | Design choices recorded in §5. |
| 4 | Wrote 20 tests, including a real dash and a real jump in a ticking world. First build compiled; 15 of 17 Movement tests passed. | None needed. |
| 5 | Fixed one real behaviour bug the tests found (§9.1) and one wrong test expectation (§9.4); a third run fixed a test that asked for a dash one frame before its charge came back. | None needed. |
| 6 | Ran the Movement area and the six touched areas. | Play checks left to the developer (§10 Pending). |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint1\SCRUM-X1\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000` so slimes do not end the take, except for shot 07.
- Don't use `GrantMoney.GiveXp` except in shot 09 (level-ups pause the game and cover the screen).
- To select the player during Play: **F8**, click the player in the Outliner; **F8** again to return.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | The **Plan**, **Jump** and **Dash** prompts from §8 in the AI chat. |
| `01b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | The AI's reply listing the files it will touch and the pure-struct plan, if you have it. |
| `02a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | `Public/DashLogic.h`: the `EDashPhase` enum and the `FDashState` comment (Ready → Dashing → Cooldown). |
| `02b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | `Private/DashComponent.cpp`, `RequestDash`: the block that builds the `FRootMotionSource_ConstantForce`, with its comment. |
| `02c-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | `Private/GrantMoneyPlayerCharacter.cpp`, `BuildAbilityMappingContext` and `AddAbilityMappingContext`: the input made with `NewObject` and `MapKey`. |
| `03a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | During Play, F8, select the player: Details panel, **Movement → Jump** category (Jump Height 160, Jump Gravity Scale 2.5, Jump Air Control 0.7, Coyote Time 0.12, Jump Buffer 0.12). |
| `03b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | Same selection, click the **Dash** component in the component list: its **Dash** category (Dash Distance 450, Duration 0.18, Cooldown 1.5, Max Charges 1, Max Air Dashes 1, Invulnerability). |
| `03c-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | Same selection, the player's **Input** category showing `Jump Keys` and `Dash Keys`. |
| `04-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Jump: stand still and press Space three times, then run and jump, then steer left and right in the air. Then type `GrantMoney.JumpHeight 300 1.0` and jump (high and floaty), then `GrantMoney.JumpHeight 160 2.5` and jump again. |
| `05-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Dash: run and press Left Shift in four directions, then stand still and dash (goes the way the player faces). Hold on the HUD dash bar emptying and refilling. Then jump and dash once in the air, and press Left Shift again before landing (nothing happens). |
| `06-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Walls and the map edge: walk to the boundary wall, back off a few steps and dash straight at it (stops at the wall). Then `GrantMoney.DashDistance 1500 0.3` and dash at the wall again from further away (still stops), then `GrantMoney.DashDistance 450 0.18`. |
| `07-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Immunity: restart Play without `PlayerHealth`. Let slimes close in, dash through the crowd and watch the health bar (no loss during the dash). Then stand in the crowd without dashing (health drops). `slomo 0.4` makes it easier to see; `slomo 1` afterwards. |
| `08-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Tuning live: `GrantMoney.DashCooldown 0.3` and dash repeatedly; `GrantMoney.DashCharges 3` and dash three times in a row, with the HUD reading `DASH  x3` then counting down; then `GrantMoney.DashCharges 1 1` and `GrantMoney.DashCooldown 1.5`. |
| `09a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | `GrantMoney.GiveXp 50` (repeat until it appears): the level-up choice showing **Quick Step – Dash recharges 15% sooner**. |
| `09-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Pick Quick Step, then dash and hold on the HUD: the upgrade row lists Quick Step and the dash bar refills faster than before. Then open the pause menu and press Space and Left Shift (nothing happens), and resume. |
| `10a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | The slide prompt and description (Update: the slide) in the AI chat. |
| `10b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | `Private/SlideLogic.cpp`: `FSlideMath::ComputeVelocity` (steering, friction, slope). |
| `10c-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` | **Edit → Project Settings → Game → Player Slide**: the whole page. |
| `11-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Slide. `GrantMoney.Highlands`. Run and hold Left Ctrl on flat ground (a gradual stop), down a wide slope (speeds up), then up one (slows quickly). Then a gentle curve and a sharp turn. Then dash with Left Ctrl held (the slide keeps the dash's speed and wears down). |
| `12-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` | Chaining. Slide down a slope, jump at the bottom, land with Left Ctrl held and glide on; then let go and hop with well-timed jumps, keeping the speed. |
