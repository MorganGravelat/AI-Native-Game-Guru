# SCRUM-X9 – Boss Attacks: Splitting Slam and Sky Fall

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X9` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers two new moves for the slime boss. The **slam** uses the Brute's leap: the boss jumps into a marked circle, throws everyone in it outward, bursts into eight pieces that race back together, and grows out of them. The **sky fall** happens once, at half health: the boss flies up, grows until it fills the sky and falls face first on the player while the level darkens. After a blackout and the impact the big boss is gone: the second half of the fight is a swarm of small slimes raining down all over the map, and three that meet may merge into a half-size boss. The swarm is the rest of the boss's health bar: each small slime is an equal slice, and the boss dies with the last one.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written, the project builds and the scoped Automation tests pass (§10). **Nothing has been played in the Editor yet.** How both moves look, sound and feel is the developer's check: see §10 Pending.

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project or engine source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run: a synthetic game world with a floor, but no screen, no sound and no player controller. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X9 | Give the slime boss a slam that splits it, and a spectacular second phase at half health. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| The slam is built on the Brute's slam | `FBruteLeapState`, `FLeapMath`, `AGroundTelegraphAttack`, and `AEnemyBase::PlanLeapLanding`, which the Brute now uses too | Tests `Boss.Slam.*`, `Enemies.BruteEnemy.*` |
| It hurts the player only and throws the player and nearby enemies | `SlamDamage`, `bKnockbackEnemies` | Test `Boss.Slam.ThrowsTheCrowdEvenOffAWall` |
| It splits into pieces (first four, now eight) that land wide apart, run back and become one boss | `FBossSplitState`, `ABossSlimeFragment` | Test `Boss.Slam.SlamsSplitsAndGrowsBackTogether` |
| A piece below a cliff climbs back quickly | `ABossSlimeFragment` climb speed, `FBossSplitMath::FindWaypoint` | Tests `Boss.Slam.APieceBelowACliffClimbsBackQuickly`, `Boss.Split.WayBackGoesRoundGapsInTheMap` |
| At half health the boss flies up, grows giant and falls face down on the player | `FBossSkyFallState`, `ABossSlimeEnemy::AdvanceSkyFall` | Test `Boss.SkyFall.AtHalfHealthItFallsFromTheSkyOnce` |
| The whistle plays during the fall | `SkyFallWhistleSound`; the fall lasts as long as the sound | Read from source. Not heard: §10 Pending |
| The level darkens, goes black, then comes back with the impact sound | `ASkyLightingActor::SetBrightness`, a camera fade, `SkyFallImpactSound` | Tests `Boss.SkyFall.DarkensThenComesBack`, `AtHalfHealthItFallsFromTheSkyOnce` (light). The screen and sound: §10 Pending |
| The big boss does not come back; a large swarm rains down all over the map, spaced out | `BeginSwarm`, `FBossSkyFallMath::PickRainPoints` | Tests `Boss.SkyFall.AtHalfHealthItFallsFromTheSkyOnce`, `NeverSwellsIntoTheGroundAndRainsOnTheMap` |
| Each slime is its fraction of the remaining health bar; when the group is dead, so is the boss | `AdvanceSwarm`, `SwarmSlices` | Test `Boss.Swarm.EachSlimeIsASliceOfTheHealthBar` |
| The rain is slow enough to be seen as the picture comes back | `MiniRainHeight`, `MiniRainFallSeconds`, the camera part of the way up during the fade | Test `AtHalfHealthItFallsFromTheSkyOnce` (some are in the air at the first frame and at the end of the fade). On screen: §10 Pending |
| The swarm pursues the player from all over | `UpdateDetour` (the split pieces' way-finding) | Test `Boss.Swarm.WalksRoundAGapInTheMap` |
| The merge is slow enough to notice | `MergeSeconds` 2.5, the half boss pulses in the warning colour while it grows | Test `Boss.Summons.ThreeTogetherBecomeAHalfBoss` (timing) |
| Small slimes are a little faster than slimes, with a single dash | `ABossMiniSlime` | Tests `Boss.SkyFall.NeverSwellsIntoTheGroundAndRainsOnTheMap`, `Boss.Summons.MiniSlimeDashesOnceAndNeverSlams` |
| Three close together may merge into a half-size boss with a three-part dash and a slam without the split | `ABossMiniSlime::TryMerge`, `ABossHalfSlime` | Tests `Boss.Summons.ThreeTogetherBecomeAHalfBoss`, `MergingIsUpToChance` |

**Related tickets:** SCRUM-42 and SCRUM-43 (the boss and its dash), SCRUM-X3 (the Brute and the ground circle), SCRUM-X5 (level difficulty, sky tint).

---

# Part A – Change Report

## Milestone Summary

The boss has three attacks that take turns (dash combo, slam, and once the sky fall). The rules are pure structs tested with plain numbers; the boss applies them. The mini slimes and the half-size boss are the boss class itself with other numbers, so they share its dash, slam, look and tests.

## Files Created

| File | Purpose |
|---|---|
| `Public/BossSplit.h`, `Private/BossSplit.cpp` | Slam: the split's phases, where the pieces land, when a piece counts as back, and the way back. No world access. |
| `Public/BossSlimeFragment.h`, `Private/BossSlimeFragment.cpp` | Slam: one piece of the split boss. |
| `Public/BossSkyFall.h`, `Private/BossSkyFall.cpp` | Sky fall: its phases, the darkness, the camera look-up, the growth and the rain spots. No world access. |
| `Public/BossSummons.h`, `Private/BossSummons.cpp` | Sky fall: `ABossMiniSlime` and `ABossHalfSlime`. |
| `Private/BossSplitTests.cpp`, `BossSlimeFragmentTests.cpp`, `BossSkyFallTests.cpp`, `BossSummonsTests.cpp` | The tests listed in §10. |

## Files Modified

| File | Change | Why |
|---|---|---|
| `BossSlimeEnemy` | The slam, the split, the sky fall, `SpawnCopy`, `BodySize`, `bSummoned`. | The boss runs all its own moves. |
| `EnemyBase`, `BruteEnemy` | The Brute's landing search moved to `AEnemyBase::PlanLeapLanding`; `CanBeTargeted` is virtual; new `GetHitHealth`. | One landing rule for both. A hit on a piece must count against the boss. |
| `GroundTelegraphAttack.cpp` | Shoved enemies go through `ApplyKnockback`. | See §9.1. |
| `CombatDamageSubsystem.cpp` | Reads `GetHitHealth`. | Hits on a piece show damage numbers. |
| `SlimeEnemy` | `RestoreRestPose`, split out of `HandleDeath`. | Copies must not be made from a squashed body. |
| `SkyLightingActor` | `SetBrightness`. | Dims the sun and ambient light and puts them back exactly. |
| `MapCameraPawn` | `SetSkyLook`, `SkyLookPitch`. | See §9.3. |
| `BossDebugCommands.cpp` | `GrantMoney.BossSlam`, `GrantMoney.BossSkyFall`. | Testing and recording without waiting. |

## Files Not Changed

- `BossEncounter`, `GameplayHudWidget`, `RunController`: the boss actor is never destroyed or replaced, not even in the swarm phase, so the health bar and the win condition work as before.
- `Game/Content/**`: the AI edited no asset. The developer added `SlimeBossFallingWhistle` and `SlimeBossFallingImpact`.

---

# Part B – Developer Implementation Guide

## 1. Objective

Two boss moves that can be read, dodged and tuned: one that keeps coming back, and one the player remembers.

## 2. Why This System Exists

With a ten-minute first level (SCRUM-X5) the boss is the end of a long build-up, and a dash combo alone was not enough of a fight. The slam uses the terrain and the crowd. The sky fall splits the fight into two halves.

## 3. Prerequisites

- SCRUM-X3 (Brute, ground circle) and SCRUM-X5 (level difficulty).
- The two sounds in `Content/Sound/Enemy`: `SlimeBossFallingWhistle`, `SlimeBossFallingImpact`.
- The Unreal Editor closed while building.

## 4. Architecture Overview

```
ABossSlimeEnemy::Tick
  ├─ half health, in one piece ──► sky fall (once)
  │     FBossSkyFallState: Rising ─► Falling ─► Blackout ─► FadeIn
  │       Rising   flies up, grows x25, camera looks up
  │       Falling  whistle, circle on the ground, light and screen darken
  │       Blackout black screen, player immune, boss back to its own size
  │       FadeIn   circle goes off, impact sound, light returns on the raining swarm
  │
  ├─ swarm phase (from the blackout to the end; the boss is hidden and only keeps the health bar)
  │     80 ABossMiniSlime, one group, each worth 1/80 of the health that was left
  │       ├─ three close together, by chance ──► ABossHalfSlime, worth 3/80 (at most 6, 3 s apart)
  │       └─ last one dead ──► boss dead
  │
  ├─ slam (every 12 s, between dash combos)
  │     FBruteLeapState: crouch ─► leap ─► land ─► circle goes off
  │     FBossSplitState: Scattering ─► Landed ─► Crawling ─► grow back
  │                    └─ ABossSlimeFragment x8 (damage goes to the boss)
  └─ dash combo (unchanged)
```

## 5. Design decisions

| Decision | Reason |
|---|---|
| The big boss is gone after the sky fall, and its remaining health bar is the swarm | The developer's rule: each slime is its fraction of the remaining bar, and killing the group kills the boss. The bar drops with each kill, not with each hit. |
| A half boss is worth the three slimes it was made of | Merging neither heals the boss nor hurts it. |
| The bar is counted from who is left, not added up from kills | A slime that leaves the world any other way cannot keep the fight from ending. |
| Merging has a limit (6 half bosses) and a gap (3 s) | Each mini slime rolls its own chance. Dozens packed around the player would otherwise all merge at once. |
| Only some of the swarm's dashes make a sound | Dozens dash every second. |
| The swarm is made during the blackout | Creating 80 enemies takes a moment, and nobody can see it. |
| The circles of the slam and the sky fall follow the player at 60% of their starting speed. The sky fall's stops when the screen goes black | The developer asked for it: standing still is punished, running away works. Nobody can dodge what they cannot see. |
| The giant turns toward the player on the way up, then tilts over and drifts above them during the first part of the fall | It used to snap to face down, and to the spot above the player, in one frame. The tilt is done while the camera still looks up. |
| The fall lasts as long as the whistle sound | Replacing the sound needs no other change. Sounds over 12 s are ignored. |
| The player cannot be hurt while the screen is black, except by the impact itself | Nobody should die to something they cannot see. |
| The screen is darkened as well as the light | The camera's automatic exposure would brighten a dimmed level again. |
| Mini slimes and the half boss are the boss class with other numbers | One dash, one slam, one set of tests. They copy the boss's mesh, materials and colour, level tint included. |
| Mini slimes are ordinary enemies | They are shot, thrown and drop XP like any enemy. They do not count toward the spawner's cap. |
| While split, the boss waits hidden at the landing spot and keeps the health bar | The HUD and the win condition need no change. |
| The split pieces pass through the crowd, the player and each other, and climb at 900 cm/s instead of 80 | Nothing can hold one up. Cliffs are climbed straight over; only a gap in the map is walked around. |
| An attack that hits several pieces hurts the boss once per piece | Splitting is a chance for area attacks. |

## 6. Step-by-Step Implementation

### Step 1 – Share the Brute's landing search
Move `PlanLeap` from `ABruteEnemy` to `AEnemyBase::PlanLeapLanding`. The Brute's tests must still pass unchanged.

### Step 2 – The split as pure rules
`FBossSplitState` and `FBossSplitMath`, with tests, before any actor exists.

### Step 3 – The pieces and the slam
`ABossSlimeFragment`, then the slam on the boss: crouch, leap, land, split, regroup, re-form.

### Step 4 – The sky fall as pure rules
`FBossSkyFallState` and `FBossSkyFallMath`: timing, darkness, growth, rain spots.

### Step 5 – The sky fall on the boss
Apply each phase. Put every restore (light, screen, camera, immunity) in one function, `EndSkyFall`, and call it on finish, on death and on removal.

### Step 6 – The summons
`SpawnCopy` makes a resized copy of the boss. `ABossMiniSlime` adds the rain and the merge; `ABossHalfSlime` only sets numbers.

### Step 6b – The swarm phase
From the blackout on the boss stays hidden. It spawns the group once and sets its own health to the part of the group that is left. Melt the swarm if the boss is removed some other way.

### Step 7 – Console commands and tests

## 6A. Designer / Developer Setup

Nothing is required: the sounds are found by path. Optional:

1. `BP_BossSlime` → **Class Defaults** → **Boss|Audio**: `Slam Sound` is empty.
2. To give the mini slimes or the half boss their own look or numbers, make a Blueprint child of `BossMiniSlime` or `BossHalfSlime` and set it as `Mini Class` (on the boss) or `Half Boss Class` (on the mini slime).

## 7. Tunable values

**`BP_BossSlime` → Class Defaults → Boss|Sky Fall**

| Property | Default | Effect |
|---|---|---|
| `Sky Fall Health Fraction` | 0.5 | Health at which it happens. 0 = never. |
| `Giant Scale` / `Sky Height` | 25 / 12000 cm | How big and how high. |
| `Sky Rise Seconds` / `Sky Blackout Seconds` / `Sky Fade In Seconds` | 1.8 / 0.5 / 2.5 s | Timing around the fall. |
| `Sky Fall Seconds` | 3.5 s | Used only without a whistle sound. |
| `Sky Tilt Seconds` | 1.3 s | How long the giant takes to tilt over to face down. 0 = at once. |
| `Sky Impact Radius` / `Sky Impact Damage` | 900 cm / 35 | The circle, and what standing in it costs. |

**Boss|Swarm**

| Property | Default | Effect |
|---|---|---|
| `Mini Count` | 80 | The whole swarm, and so how many slices the remaining bar has. More = a longer second half and more for the computer to run. 0 = no swarm: the boss comes back instead. |
| `Mini Rain Radius` / `Mini Spacing` / `Mini Keep Clear` | 5000 / 350 / 500 cm | How far around the player, how far apart, and how far from the player they land. |
| `Mini Rain Height` / `Mini Rain Fall Seconds` | 4500 cm / 5 s | How high they start and how slowly they come down. |
| `Mini Rain Spread Seconds` | 4 s | They start over this time; some are already under way when the bang comes. |
| `Max Half Bosses` / `Swarm Merge Gap Seconds` | 6 / 3 s | Limits on merging. |

**Boss|Slam and Boss|Split**

| Property | Default | Effect |
|---|---|---|
| `Slam Cooldown Seconds` / `First Slam Delay Seconds` | 12 / 6 s | How often, and how soon the first time. |
| `Slam Min Range` / `Slam Max Range` | 250 / 1400 cm | How far away you must be. |
| `Slam Radius` / `Slam Damage` | 500 cm / 25 | The circle and its damage to the player. Enemies are never hurt. |
| `Slam Knockback Speed` / `Slam Knockback Up Speed` | 1400 / 650 cm/s | How hard the throw is. |
| `Slam Windup Seconds` | 1.3 s | The warning. With the flight it has to be long enough to outrun the circle. |
| `Slam Chase Speed` (and `Sky Chase Speed` under Sky Fall) | 0.6 | How fast the circle follows, as a part of the player's starting speed. 0 = it stays put. |
| `Fragment Count` / `Fragment Scale` | 8 / 0.5 | How many pieces, and their size. 0 = a plain slam. |
| `Scatter Distance` / `Fragment Pause Seconds` | 900 cm / 0.35 s | How far out they land, and your warning. |
| `Fragment Damage` | 10 | One touch of a piece (each at most once a second). |
| `Max Crawl Seconds` / `Reform Seconds` | 6 / 0.9 s | Time limit for coming back, and the growing. |

**Boss:** `Boss Max Health` 20000 (Desert x1.8, Hell x3).

**The summons** (a Blueprint child, or select one during Play)

| Property | Mini slime | Half boss | Effect |
|---|---|---|---|
| `Body Size` | 0.35 | 0.5 | Size compared with the boss. |
| `Boss Max Health` / `Move Speed` | 40 / 300 | 300 / 210 | A slime walks at 250. |
| `Lunge Combo Count` | 1 | 3 | Dashes in a row. |
| `Merge Chance` / `Merge Check Seconds` / `Merge Radius` | 0.12 / 1 s / 300 cm | – | How likely and how close. Each of the three looks around, so a lone group merges after about 3 s on average. |
| `Merge Seconds` | 2.5 s | – | How long the half boss takes to grow out of the three, pulsing. |
| `Slam Damage` | – | 12 | The half boss's slam. |

Camera: `Sky Look Pitch` (62°) on the map camera pawn, **Camera|Pitch**.

**Console commands**

| Command | Effect |
|---|---|
| `GrantMoney.SkipToBoss` | Brings the boss in now. |
| `GrantMoney.BossSlam` | Slams as soon as it is between dash combos and has you in range. |
| `GrantMoney.BossSkyFall` | Starts the sky fall, whatever the boss's health. Once per boss: there is no big boss left afterwards. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Slam | "Create a slam move based off the same code as the slam move from the Brute, but for the boss. It knocks me back and also the enemies around me, and when he lands he splits into 4 smaller versions of the boss that quickly crawl back into one solid mass. The crawling back is its own attack: they land wide apart, and since the level has elevation they need to path back quickly, so one that gets knocked off a cliff quickly climbs back up to the centre." |
| Slam damage | "The slam should do damage to the player only, the other enemies will just be knocked back." |
| Sky fall | "Once the slime boss hits half health he flies into the air and grows giant, filling the sky, then soars down above the player. The whistle plays while he falls, facing down as a massive model of himself, and the lighting grows darker. After the whistle the screen goes dark as he blots out the sun, and the impact sound plays when the screen fades from black back to the original lighting. Small versions of him fall randomly around the map: slightly faster slimes with his dash, one at a time. There is a random chance when three are next to each other that they form a half-sized boss, which can do the Brute's slam without the split, and a three part dash." |
| Swarm | "I would like a bunch of the mini slimes raining from the sky when the screen fades back, so slow their descent slightly, maybe start them higher up. Set a spawner for them to randomly populate around the map, spaced out a bit, but do not cap things at 12: I want a ton of them, pursuing the player from all over. The big original boss will not be present after the halfway phase, just the mini slimes that form up. Make the animation for them forming into a half-sized boss slower so the player notices it." |
| Health bar | "As many as he spawns should be the remaining health bar, and once you kill the remaining group he dies, so each slime represents its fraction of the remaining health bar." |
| Tilt | "I would like the boss tilting down to face the player instead of just snapping." |
| Documentation | "Add the documentation for all of these changes like we have been doing in the SCRUM-X documentation of Module 4." |

## 9. Common Mistakes

### 9.1 An enemy thrown off a wall could never climb again
- **Symptom (caught while reading the code):** the ground circle threw enemies with a plain `LaunchCharacter`.
- **Cause:** an enemy thrown while climbing kept believing it was climbing, with gravity back on. Nothing used that option by default until the boss slam.
- **Fix:** enemies are thrown through `AEnemyBase::ApplyKnockback`, which ends the climb and respects their weight.

### 9.2 A piece that could not be knocked off a cliff
- **Symptom:** test `APieceBelowACliffClimbsBackQuickly` failed at "Over the edge".
- **Cause:** the piece had ten times the normal air control and steered back in mid-flight.
- **Fix:** the engine's default air control. The test was right and did not change.

### 9.3 A giant nobody could see
- **Symptom (caught on review after the first build):** the map camera cannot look higher than 5° below the horizon, so a boss falling from the sky would never be on screen.
- **Fix:** `AMapCameraPawn::SetSkyLook` turns the lens up while the boss rises and early in the fall, then back down in time to see the circle. The player's own camera control is untouched.

### 9.4 A half boss that hit twice in one instant
- **Symptom:** test `ThreeTogetherBecomeAHalfBoss` expected 12 damage from the slam and measured 24.
- **Cause:** it lands right next to the player, and its touch counted in the same frame as its slam.
- **Fix:** no touch damage until it has recovered from the slam.

### 9.5 A test that watched the wrong sky
- **Symptom:** the test said the level never got dark.
- **Cause:** the game mode had already put the default sky in, and the test added a second one and measured that.
- **Fix:** the test uses the level's own sky. The code was right.

### 9.6 A mini slime on the player's head
- **Symptom:** test `NeverSwellsIntoTheGroundAndRainsOnTheMap` found one landing on the player.
- **Cause:** spots were guessed inside a circle around the player. In a corner of the map most guesses miss it, and after 30 misses the player's own position was used.
- **Fix:** spots are picked from the map's playable cells.

### 9.7 A test that depended on luck
- **Symptom:** `EachSlimeIsASliceOfTheHealthBar` passed or failed from run to run.
- **Cause:** the slimes land at random. Some were still dashing, some stood closer to the merge than the three the test had lined up, some were climbing over each other.
- **Fix:** the test places every slime itself and reads the survivors from the swarm. It was then repeated six times. The game code did not change.

## 10. Verification

### Performed

| Test | Action | Result | Kind |
|---|---|---|---|
| Build | `python scripts/run_tests.py` builds `GrantMoneyEditor`, 2026-12-19 | Succeeded | Compiled |
| Slam | `GrantMoney.Boss`, `Enemies`, `Combat` after the slam | **129 of 129 passed** (first run 128, see §9.2) | Automation test |
| Sky fall | `GrantMoney.Boss`, `Enemies`, `Combat`, `Camera`, `Campaign`, `Levels`, `Run`, `Movement` | **227 of 227 passed** (first run of the first six areas 160 of 162, see §9.4 and §9.5) | Automation test |
| Swarm | `GrantMoney.Boss`, `Enemies`, `Combat`, `Camera`, `Campaign`, `Levels`, `Run`, `UI` | **218 of 218 passed**, then `GrantMoney.Boss` six more times, 53 of 53 each (see §9.6 and §9.7) | Automation test |
| Tilt | 219 of 219 tests passed for `GrantMoney.Boss`, `Movement`, `Player`, `Menu`, `Run`, `Enemies` and `Combat`. | See left | Automation test |

**New tests**

| Group | Tests |
|---|---|
| `Boss.Split` | `PhasesRunInOrderAndNeverStaySplit`, `PiecesLandWideApartAndOnTheMap`, `AtTheFootOfTheCliffIsNotBack`, `WayBackGoesRoundGapsInTheMap` |
| `Boss.Slam` | `SlamsSplitsAndGrowsBackTogether`, `ThrowsTheCrowdEvenOffAWall`, `APieceBelowACliffClimbsBackQuickly`, `PiecesHurtThePlayerOnlyWhileRunningBack`, `HittingAPieceHurtsTheBossAndCanKillIt`, `CutShortLeavesNothingBehind`, `WaitsForTheLungeComboAndTheCooldown` |
| `Boss.SkyFall` | `PhasesRunInOrder`, `DarkensThenComesBack`, `NeverSwellsIntoTheGroundAndRainsOnTheMap`, `AtHalfHealthItFallsFromTheSkyOnce`, `CanBeDodgedAndAlwaysGivesTheLightBack`, `CameraCanLookUpAndComesBack` |
| `Boss.Swarm` | `EachSlimeIsASliceOfTheHealthBar`, `WalksRoundAGapInTheMap` |
| `Boss.Summons` | `MiniSlimeDashesOnceAndNeverSlams`, `ThreeTogetherBecomeAHalfBoss`, `MergingIsUpToChance` |

### Pending: not verified in the Editor

- What either move looks like: the size of the giant, whether it fills the view, its shadow, the pieces, the growing back.
- Both sounds, and whether the whistle and the blackout line up.
- The screen fade and the camera tilt with a real player and camera.
- Whether the circle leaves enough time to escape.
- The frame rate with all 80 of the swarm alive, how long the second half lasts, and how often the level-up choice comes up in it.
- `BP_BossSlime` with its own mesh and settings. The tests use the C++ class.

**Developer check (yes/no):**

1. Does the slam throw you and the enemies in the circle outward, and only hurt you?
2. Does the boss burst into eight small copies that land clearly apart, and can you dodge them as they run back?
3. On Highlands, does a piece below a cliff climb it quickly and rejoin the others?
4. Does shooting a piece lower the boss's health bar and show a damage number?
5. At half health, can you see the boss fly up, grow, tilt over smoothly to face you and come down?
6. Does the level get darker through the whistle and go black as it ends?
7. Does the impact sound play as the picture comes back, and is the light exactly as before?
8. Is there enough time to run out of the circle?
9. As the picture comes back, can you see lots of small slimes coming down, and is the big boss gone?
10. Do they then come at you from all over the map, one dash at a time?
11. Do you notice three of them merging, and does the half boss slam without splitting?
12. Does the boss's health bar drop a little with each one you kill, and does the fight end (portal or Victory) with the last one?
13. Does the game stay smooth with the whole swarm alive?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

### Update: chasing circles, eight pieces and far more health (December 2026)

**Prompt:** "also the slam move the boss does give it 4 more little slimes that burst out and then crawl back into the mass, I plan to make the boss slightly bigger since the level is so big. The boss also needs way more health since the new 10 minute buildup offers a ton of level up potential for the player." The same message asked for the circles to follow the player (SCRUM-X3 guide, last section).

- **Health:** 3000 to 20000. In the log of the developer's last run, at 7:45, the boss lost its first half about 11 seconds after it arrived, roughly 130 damage a second. At 200 a second the first half now takes about 50 seconds. The second half depends on the swarm's own health, which did not change.
- **Making the boss bigger** is the developer's step: in `BP_BossSlime`, select the **Capsule Component** and set its **Scale** (1.3 = 30% bigger). Its reach, landing and giant form follow. `Slam Radius` does not: raise it by hand, and then `Slam Windup Seconds` with it, or the circle can no longer be outrun.
- **Verification:** 367 of 367 tests passed for `GrantMoney.Run`, `Enemies`, `Levels`, `Campaign`, `Boss`, `Combat`, `Terrain`, `Map`, `Portal`, `Movement`, `Rewards` and `Weapons`. `Boss.Slam.TheBlueprintBossHasTheNewNumbers` checks that nothing saved in `BP_BossSlime` overrides the health, the pieces or the chase. New: `Boss.SkyFall.TheCircleFollowsUntilTheScreenGoesBlack`.

Yes/no: does the fight last long enough now? Can you get out of both circles by running? Are eight pieces running back fair?

### Update: pieces held up by scenery leap back (December 2026)

**Prompt:** "when the boss slime does his big smash and slam in phase 1 his little minions that re conjoin with eachother get stuck on models around them pretty easily causing a big delay in his reforming, can you make it so they rapidly path or climb anything infront of them?"

**Cause.** The pieces only climb, never walk round (`MaxDetourDistance` 0). The pushable boulders and pillars (SCRUM-X11) are marked `NoClimbTag`, because they move, and overhangs are too steep. A piece behind one pushed into it until the boss gave up waiting (`MaxCrawlSeconds`, 6 s).

**Fix.** A piece that is trying to move but has gone less than 40 cm in 0.3 s leaps in an arc to the rally point. The arc is the same kind of flight as the scatter, and passes through scenery. Climbing counts as moving, so a cliff is still climbed, and being knocked through the air does not count. Once back, it stays put.

- New: `FBossFragmentProgress` (`BossSplit.h`), the `Leaping` phase of `ABossSlimeFragment`.
- Tuning on the piece class: **Boss > Fragment > Stuck Seconds** (0.3), **Stuck Leap Height** (300 cm, plus half the height difference).
- Nothing touches the player during the leap, and it cannot be knocked out of it.

Tests: `Boss` 56, `Enemies` 42, `Run` 45, `Combat` 56: 199 of 199. New: `Boss.Slam.APieceHeldUpByAPropLeapsBack`. `Boss.Slam.APieceBelowACliffClimbsBackQuickly` now also checks that a climbable cliff causes no leap. **Not seen in play.**

### Update: the boss catches up (December 2026)

**Prompt:** "the boss doesn't teleport when the player gets far away, they should tele nearby when the player gets out of radius to stop them from having to slowly persue."

**Cause.** Enemies left far behind already sink and come up near the player, but only those the `EnemySpawner` spawned. The boss comes from `ABossEncounter`, so it walked (170 cm/s) after a player who runs 600 or more.

**Fix.** Further than **Catch Up Distance** (2200 cm along the ground) from the player, the boss sinks into the ground in 0.5 s. It comes up again in 0.5 s, 700 to 1100 cm from the player, on ground the spawner has checked, facing them.
- Never during a lunge, slam, split, sky fall, swarm or merge (`CanSink`); it waits until the move is over.
- Health and everything else are kept; it cannot be hit while it is under, as with any rising enemy.
- The phase 2 halves and swarm slimes are the same class, so they do it too.
- If there is no free spot next to the player, it stays under and tries again five times a second.

Tuning on the boss (`BP_BossSlime`), **Boss > Catch Up**: `Catch Up Distance` (0 turns it off), `Catch Up Min Distance` / `Max Distance`, `Catch Up Sink Seconds`.

Files: `BossSlimeEnemy.h`/`.cpp` (`UpdateCatchUp`, `CanSink`), `BossEncounterTests.cpp`. New test: `Boss.Encounter.BossLeftFarBehindComesUpNearThePlayer`. It caught up in under a second. **Not seen in play.**

## 11. Known Limitations

- The sky fall cannot interrupt a slam or a split; it waits until the boss is whole. A boss killed from above half health in one burst never does it, and never has a swarm.
- Every summon drops XP, so the second half gives a lot of it.
- On Hell's narrow ground a mini slime can land in another arena and walk into a wall, as any enemy there can.
- The screen fade does not cover the HUD.
- A light placed by hand in a level is not dimmed, only the default sky's sun and ambient light.

## 12. Extension Ideas

- A camera shake and a dust ring (Niagara) on the impact.
- A crater or cracked-ground decal where the giant landed.
- A different second phase per level: sand in the Desert, fire in Hell.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the Brute, the boss, climbing and the ground circle. Found the wall bug (§9.1) before it could show. | The developer described the slam in their own words. |
| 2 | Wrote the split rules, the pieces and the slam. First run 128 of 129; the failure was a real flaw in the piece (§9.2). | None needed. |
| 3 | Set the slam's damage to 25. | It was 0, like the Brute's. The developer asked for damage to the player only. |
| 4 | Wrote the sky fall, the mini slimes and the half boss. | The developer designed the move and added both sounds. |
| 5 | Checked the camera limits after the first build and added the look-up (§9.3). | None needed. |
| 6 | Wrote 9 tests for the sky fall and the summons. One failure was a real flaw (§9.4), one a mistake in the test (§9.5). | None needed. |
| 7 | Replaced the returning boss by the swarm phase, slowed the rain and the merge, and added the limits a large swarm needs. | The developer played the first version ("pretty great already") and asked for this. |
| 8 | First let the swarm keep coming and share its damage with the boss, then replaced that. | The developer changed the rule: one group, each slime a slice of the bar. |
| 9 | Made the giant tilt over instead of snapping. | The developer saw the snap while playing. |
| 10 | Wrote this guide, and moved the slam's write-up here from the SCRUM-42 guide. | The developer asked for it in the Module 4 format. |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X9\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box so Play goes straight into the game.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000`, then `GrantMoney.BossHealth 100000` so neither dies during a take, then `GrantMoney.SkipToBoss`.
- `GrantMoney.PlayerWeapon 0` when the shot is about the boss's attack.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | The **Slam** prompt from §8 in the AI chat. |
| `01b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | The **Sky fall** prompt from §8 in the AI chat. |
| `02a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | `Public/BossSplit.h`: `EBossSplitPhase` and `FBossSplitState`. |
| `02b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | `Private/BossSplit.cpp`: `FindWaypoint`, the breadth-first search from the goal. |
| `02c-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | `Public/BossSkyFall.h`: `EBossSkyFallPhase` with its comments. |
| `02d-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | `Private/BossSlimeEnemy.cpp`: `SkyImpact`, from the circle going off to the mini slimes. |
| `02e-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | `Private/BossSummons.cpp`: `TryMerge`. |
| `03a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | Not playing. `BP_BossSlime` → **Class Defaults** → **Boss → Sky Fall**. |
| `03b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` | Same, **Boss → Slam** and **Boss → Split**. |
| `04-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | Slam. Weapon off, some slimes nearby. `GrantMoney.BossSlam` and stand still: crouch, circle, leap, everyone thrown, eight pieces, the run back, the boss growing. Again, and walk out of the circle. Again, and dash as it lands. |
| `05-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | The pieces on hills: `GrantMoney.Highlands`, the setup again, stand near a cliff, `GrantMoney.BossSlam`: a piece climbs back up. |
| `06-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | Sky fall, uncut, with sound: `GrantMoney.BossSkyFall`, stand still through the rise, the whistle, the dark, the impact and the swarm raining down as the picture comes back. |
| `07-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | Sky fall again, running out of the circle as soon as the camera comes down (not hurt). |
| `08-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | The real trigger: `GrantMoney.BossHealth 400`, weapon on, shoot the boss to half health. Hold on the health bar as it takes off. |
| `09-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | Merging. Weapon off, after a sky fall: keep running in circles so the mini slimes bunch up until three merge (the pulsing half boss). Then the half boss: its three-part dash, and its slam with no split. |
| `10-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` | The end of the fight: the sky fall, weapon on. Show the health bar dropping a slice with each kill, then (cut) the last slime and the boss dying with it. Set `Mini Count` to 10 on `BP_BossSlime` for a short take; don't save it. |
