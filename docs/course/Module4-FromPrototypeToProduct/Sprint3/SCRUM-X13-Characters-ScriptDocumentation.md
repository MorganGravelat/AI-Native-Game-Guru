# SCRUM-X13 – Dark Wizard and Main Character

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X13` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

The Archer is now a dark wizard that throws fireballs, and the player is the new main character with his own run and slide.

**Status:** built, assets saved, scoped Automation tests pass (§6, §9). The developer played the first version and liked it. **The stepped animation and the slide transition (§9) have not been seen in play.**

---

# Part A – Change Report

## 1. Assets created

| Asset | What it is |
|---|---|
| `/Game/Characters/DarkWizard/SK_DarkWizard`, `MI_DarkWizard`, `T_DarkWizard` | The wizard: 1,500 triangles, 171 cm |
| `…/DarkWizard/Animations/A_Wizard_Idle`, `_Walk`, `_Run`, `_Cast`, `_Death` | His animations |
| `…/DarkWizard/Fireball/SM_Fireball`, `M_Fireball`, `T_Fireball` | The flame, unlit and glowing |
| `/Game/Characters/Player/SK_MainCharacter`, `MI_MainCharacter`, `T_MainCharacter` | The player: 2,586 triangles |
| `…/Player/Animations/A_Player_Idle`, `_Run`, `_Slide` | His animations |
| `…/Player/DA_PlayerVisual` | The look the player loads at start (SCRUM-X7) |
| `/Game/Characters/Materials/M_Character` | Shared character material: `Brightness`, `SelfLight`, `GlowColor`, `Glow` |

Originals: `C:\Dev\Enemy\DarkWizard` and `C:\Dev\MainCharacter`, unchanged. What was imported is in each folder's `Prepared`.

## 2. Where the animations came from

| Animation | Source |
|---|---|
| Wizard walk, run | The Meshy file, as delivered |
| Wizard cast | Meshy's 4.3 s charged spell, cut to 2 s with the throw at exactly 1.0 s |
| Wizard idle | The first moments of that spell, played back and forth |
| Wizard death | Mixamo "Death From The Front", transferred from Mixamo's dummy, played faster |
| Player run | The Meshy file, as delivered |
| Player slide | Mixamo "Running Slide", transferred: he drops down once and stays low. The getting-up part is not used |
| Player idle | **Made in code** (arms down, slow breathing); neither download had one |

The transfer was a Blender script, kept as `C:\Dev\Enemy\DarkWizard\Prepared\chars.py`. Mixamo's dummy has other proportions and a T-pose, so each bone's turn away from its rest pose is copied, not its position.

## 3. Files changed

| File | Change |
|---|---|
| `Public/FireballProjectile.h`, `.cpp` | New: `AEnemyProjectile` shown as a spinning, flickering flame. |
| `ArcherEnemy.h`, `.cpp` | The wizard's body, poses, hand flame and death in place of the placeholder shapes. |
| `PlayerMovementLogic.h`, `.cpp` | The slide pose plays once and holds instead of looping. |
| `EnemySpawner.h`, `.cpp`, `EnemyDebugCommands.cpp` | `GrantMoney.SpawnEnemy Wizard` (`Archer` still works). |
| `ArcherEnemyTests.cpp`, `FireballProjectileTests.cpp`, `GrantMoneyCharacterVisualDataTests.cpp`, `SlideLogicTests.cpp` | Tests (§6). |

---

# Part B – Developer Implementation Guide

## 4. How it works

- **The class is still `AArcherEnemy`.** Every level roster and test names it; renaming it would add risk and change nothing on screen.
- **Gameplay is unchanged:** health, range, damage, speed, cooldown and `HitRadius` (14 cm) are the Archer's.
- **The cast follows the shot.** The wind-up (1.0 s in the animation) is played at the speed that makes it last `AimSeconds`, so the hand always throws when the fireball leaves.
- **The warning** used to be the body turning red. Now a flame grows in his hand and his robe glows faintly.
- **Death.** He falls and stays for 2 seconds. The kill, drops and score still happen at once, and the body blocks nothing. Fireballs already in the air vanish when he dies, as arrows did.
- **Cost.** No animation is worked out off screen, and it updates less often far away.

## 5. Tuning

| What | Where | Value |
|---|---|---|
| Fireball speed, damage, lifetime, lead | `ArcherEnemy` → **Archer > Fireball** | 800 / 10 / 3 s / 0 |
| Fireball size, spin, flicker | `FireballProjectile` → **Projectile > Visual** | 0.9 / 420 / 0.12 |
| Fireball brightness | `M_Fireball` → `Brightness` | 3 |
| Walk or run | `ArcherEnemy` → **Archer > Animation** → `Run Above Speed` | 260 |
| Robe glow | `ArcherEnemy` → **Ranged > Visual** → `Aim Glow`, `Aim Color` | 0.35 |
| Player height | `DA_PlayerVisual` → `Fit Height` | 175 cm |
| Darkness of a character | `MI_DarkWizard`, `MI_MainCharacter` → `Brightness`, `SelfLight` | 1 / 0 |

For the class values, make a Blueprint child as in SCRUM-X3. Swapping an animation: `DA_PlayerVisual` for the player, no code needed.

## 6. Tests

Run on a separate copy of the project, because the Editor was open. All passing: `Enemies` 42, `Combat` 56, `Movement` 30, `Visual` 9, `Run` 44, `Boss` 55, `Levels` 9, `Campaign` 18, `Map` 8.

New: `Enemies.ArcherEnemy.IsTheDarkWizardWithEveryAnimation`, `.PoseFollowsWhatItDoes`, `Enemies.FireballProjectile.IsAFlameThatFliesHeadFirst`, `.HurtsLikeAnyEnemyShot`, `Visual.PlayerVisualData.TheProjectsOwnLookIsComplete`.

Two `Visual` tests failed at first: they assumed the project had no `DA_PlayerVisual`. They now start from the built-in look. `Movement.Slide.PoseNeverJogs` now expects the slide to hold instead of loop, which is a deliberate change.

## 7. Known limits

- The player has no dash, hurt or death animation.
- There is no getting-up animation after a slide; he eases into the next pose (§9).
- The wizard's collision is still the Archer's (150 cm), so his hood is above it.

## 8. Developer check in play

1. Does the wizard walk without his feet sliding much?
2. Does the fireball leave his hand as he throws?
3. Is the fireball easy to see and sidestep?
4. Does the slide look right on flat ground and down a ramp?
5. Is the player easy to see in dark clothes on Highlands?

Commands: `GrantMoney.SpawnEnemy Wizard 1 1200`, `GrantMoney.PlayerVisual none` (back to the Mannequin).

## 9. Update: stepped retro animation and smooth transitions

**Stepped poses.** Characters now show 12 poses per second, attacks 10. Each pose is held until the next one is due. Movement, collision, aiming and the camera stay smooth.

**Why not Step interpolation on each asset?** That means duplicating, resampling and editing every Animation Sequence, now and for each new one. `USteppedAnimInstance` does it while playing instead: the animation's time runs on normally and only the picture is held. No asset changed, and the look can be tuned or turned off in one place.

**Transitions.** Unreal's single-animation player cannot blend, so every change used to snap. Now a change eases from the pose on screen: 0.12 s normally, 0.3 s when the player leaves a slide, on the ground or off an edge. The easing itself is smooth; a stepped one would still look like a jump.

**The throw stays on time.** The wizard's release pose is shown the moment the fireball leaves, without waiting for the next step.

| Setting (**Project Settings > Game > Animation Style**) | Value |
|---|---|
| `Stepped Poses` | On |
| `Poses Per Second` / `Attack Poses Per Second` | 12 / 10 |
| `Blend Seconds` / `Slide Exit Blend Seconds` | 0.12 / 0.3 |

They work at once, during Play too.

**New animations.** Anything put in `DA_PlayerVisual` or the wizard's slots gets the look. A new enemy's code plays its animations with `USteppedAnimInstance::Play`. A character with its own Animation Blueprint is not covered. The slimes have no animations; see §11.

| File | Change |
|---|---|
| `SteppedAnimInstance.h`, `.cpp` | New: held poses and blending. |
| `Public/AnimationStyleSettings.h` | New: the settings page. |
| `GrantMoneyPlayerCharacter.cpp`, `ArcherEnemy.cpp` | Play their animations through it. |
| `SteppedAnimInstanceTests.cpp` and two existing test files | Tests. |

Tests: `Visual` 12, `Enemies` 42, `Movement` 30, `Combat` 56, `Run` 44, `Boss` 55, `Levels` 9, `Campaign` 18, `Map` 8: 274 of 274. New: `Visual.SteppedAnimation.ClockKeepsItsRateAtAnyFrameRate`, `.HoldsPosesButKeepsTheTiming`, `.ComesUpOutOfASlideWithoutASnap`.

Check in play: is 12 the right amount of chop? Does sliding off a cliff look smooth now?

## 10. Update: jump, fall and landing

Three Mixamo clips ("Jumping", "Falling", "Falling To Landing"), transferred onto the main character like the slide. They get the stepped look and the blends of §9.

| Animation | What is used |
|---|---|
| `A_Player_Jump` | From the push-off to hanging in the air. The wind-up is left out: the game jumps at once |
| `A_Player_Fall` | All of it, looping: flat, belly down |
| `A_Player_Land` | From the feet touching down to standing, 0.57 s |

**When each shows** (`DA_PlayerVisual`, Animation > States):

| Setting | Value | Why |
|---|---|---|
| `Fall Min Speed` | 1000 cm/s | A normal jump comes down at 885, so it never turns into a skydive. Reached after a drop of about 2 m |
| `Land Min Fall Speed` | 500 cm/s | Small steps show no landing |
| `Land Seconds` | 0.55 | Standing: the whole landing |
| `Moving Land Seconds` | 0.18 | Moving: a short dip, then he runs on |

- Off an edge without jumping he goes straight to the hanging pose, with no push-off.
- Leaving the ground for under 0.1 s without a jump changes nothing, so ramp edges do not flicker. This also keeps a slide going over small bumps.
- New blend `Fall Blend Seconds` (0.25, **Project Settings > Game > Animation Style**): into the long fall, and out of a landing cut short.
- Only the picture changed: landing never slows or locks the player.

Files: `PlayerMovementLogic`, `GrantMoneyPlayerCharacter`, `GrantMoneyCharacterVisualData.h`, `AnimationStyleSettings.h`. All of these settings are 0 for other models, which keeps the old behaviour.

Tests: `Visual` 12, `Movement` 31, `Enemies` 42, `Combat` 56, `Run` 44, `Boss` 55, `Levels` 9, `Campaign` 18, `Map` 8: 275 of 275. New: `Movement.PlayerLocomotion.LongFallsAndLandingsShowOnlyWhenTheyFit`; `Visual.PlayerVisualData.TheProjectsOwnLookIsComplete` now also takes the player through a fall and a landing. **Not seen in play.**

Check in play: does a jump flow into the landing? Is the skydive visible long enough on big drops?

## 11. Update: stepped slimes and slime boss

Slimes have no animations: `ASlimeEnemy::UpdateSquish` works out a taller or flatter shape every frame. That shape is now held between steps, with the clock the characters use: 12 shapes a second, 10 while the boss winds up an attack.

- The bounce runs on underneath at its real speed (1.5 a second). Movement, collision and attack timing are unchanged.
- The boss shares this code, so he is covered too.
- Each slime steps at its own moment, so a crowd does not change shape in the same frame.
- Rising out of the ground, sinking, and the boss's tilting are still smooth.
- Off switch for slimes alone: **Project Settings > Game > Animation Style > Step Slime Bounce**.
- For a bigger bounce: **Slime > Squish > Squish Amount** (0.1) on `BP_SlimeEnemy` or `BP_BossSlime`.

Files: `SlimeEnemy.h`/`.cpp`, `AnimationStyleSettings.h`, `SteppedAnimInstance.h`/`.cpp`, `SlimeSquishTests.cpp`. Tests: `Run` 45, `Boss` 55, `Enemies` 42, `Combat` 56, `Visual` 12, `Movement` 31: 241 of 241. New: `Run.Slime.SquishIsSteppedButKeepsItsSpeed`. **Not seen in play.**

## 12. Update: the ogre Brute and his body slam

**Assets** (`/Game/Characters/Ogre/`): `SK_Ogre` (2,981 triangles, 200 cm), `MI_Ogre`, `T_Ogre`, `Animations/A_Ogre_Idle`, `_Walk`, `_Run`, `_BodySlam`. Source: `C:\Dev\Models\Ogre\…All_animation.zip`, a Mixamo export on the ogre's own skeleton. Imported files: `C:\Dev\Models\Ogre\Prepared`. A stray default cube in the file was left out.

**The body slam** is three clips that were not made to follow each other, joined into one 3 s animation:

| Part | From | Game phase it fills |
|---|---|---|
| 0–0.7 s: crouch and take-off | "Regular Jump", up to leaving the ground | Windup |
| 0.7–1.7 s: rise, then tip forward flat | "Regular Jump" to the top, eased into "Dive Down and Land" until the body is level | The flight, however long this leap is |
| 1.7–3.0 s: belly flop and getting up | "Stand Up", from lying face down | Recovery |

"Dive Down and Land" dives head first below the ground, so only the tipping over is used. The leap's own arc lifts him, so the jump's height is taken out of the animation. Each part is played at the speed that fits its phase, so the impact pose always lands on the slam. Idle is the calm stand at the end of the jump, played back and forth.

**Gameplay** (`ABruteEnemy`):

| What | Before | Now |
|---|---|---|
| Leap reach (`LeapMaxRange`) | 1100 cm | 1600 cm |
| Jump height (`LeapApexHeight`) | 350 cm | 650 cm |
| Longest flight (`LeapMaxAirSeconds`) | 1.2 s | 1.6 s |
| Recovery (`LeapRecoverSeconds`) | 0.8 s | 1.3 s, the length of the getting up |
| Other enemies in the circle (`bSlamKnocksBackEnemies`) | Not touched | Thrown outward, never hurt, as by the boss |
| Circle (`SlamRadius`) | 320 cm | 320 cm |

The circle was tried at 420 cm. `Enemies.AttackMath.ChasingCirclesCanBeOutrunButNotIgnored` then failed: a player running straight away ends 347 cm from its centre, so any circle above that cannot be escaped. It stays 320.

- The windup now shows as a faint red glow (`Windup Glow Color`, `Windup Glow`) instead of the placeholder's squash.
- The capsule is unchanged, so his collision and landing spot are as before; the model is taller than it.
- All animations use the stepped look of §9, the slam at the attack rate. He has no death animation and still disappears at once.

Files: `BruteEnemy.h`/`.cpp`, `BruteEnemyTests.cpp`. Tests: `Enemies` 43, `Boss` 57, `Run` 45, `Combat` 56, `Visual` 12, `Levels` 9, `Campaign` 18: 240 of 240.
- New: `Enemies.BruteEnemy.IsAnOgreWhoseBellyFlopFitsTheLeap`, which checks that the crouch, the flight and the getting up each end where their phase does.
- Changed: `LeapsToAFixedSpotAndSlamsWithoutDamage` now expects enemies to be thrown by default. `SlamThrowsThePlayerAndStaysOnTheMap` counts the bystander, and `OptionalShoveForOtherEnemies` is renamed `ShovesOtherEnemies`.

**Not seen in play.**

---

## 13. Update: the Mole artillery

The Spitter is now a mole with a mortar on its back. In code it is still `ASpitterEnemy`, so spawners and level mixes are unchanged; `GrantMoney.SpawnEnemy Mole` also works.

**Assets** (`/Game/Characters/Mole/`): `SK_Mole` (1,509 triangles, 74 cm tall, 96 cm long), `MI_Mole`, `T_Mole`, and `Animations/A_Mole_Idle`, `_Walk`, `_Run`, `_Dig`, `_Burrowed`, `_Alert`. The source is `C:\Dev\Models\Artillery\…All_animation.zip`, a Meshy export where every clip is on the model's own rig, so nothing had to be retargeted. The imported files and `mole.py` (the Blender script that cuts the clips) are in `C:\Dev\Models\Artillery\Prepared`.

| Clip | From | Used for |
|---|---|---|
| Walk | "Walking" | Walking toward the player |
| Run | "Running" | Running away |
| Dig, 0.8 s | "Dog Eat", until the head is in the ground | Digging in. The body also sinks 30 cm |
| Burrowed, 2 s loop | "Dog Eat", with the head held in the ground | While buried. With the head down, the barrel on its back points forward at the player |
| Alert, 0.93 s | "Wolf Alert", rearing up and looking | Coming out of the ground |
| Idle | "Dog Eat", the first standing seconds | Standing still above ground |

**Behaviour:**

| State | What it does | What ends it |
|---|---|---|
| Walking | Walks in at `MoveSpeed` 200 | Within `DigDistance` 1900 cm: digs |
| Digging | Stays put; head goes in, then the body sinks | After `DigSeconds` 0.8 s: burrowed |
| Burrowed | Turns to face the player at 240°/s. Fires every 3 s, with a short recoil | Player within `PanicDistance` 750 cm, or beyond `AttackRange` 2500 cm: comes out |
| Surfacing | Rises out (0.35 s), then the alert pose | After `SurfaceSeconds` 0.9 s: runs if the player is close, otherwise walks |
| Fleeing | Runs at `FleeSpeed` 400 (twice its walk) straight away, or as close to that as walls and the map allow | Past `FleeToDistance` 1400 cm, or after 4 s with the player not on top of it: digs again |

It only starts a shot while buried. Reaching it gives a 0.9 s window while it comes out.

**The shot** lands right on the player: the lead is now 0 by default (`SpitLeadStrength`), so standing still gets you hit. The circle is put on top of whatever the player stands on (a rock, a wall top), found by a trace that starts 50 cm above their feet, so it is never hidden inside the prop and it still hits them. A ledge over their head does not count. Without anything under them, it is on the ground as before.

**Shared code:** `ARangedEnemyBase` gained `CanStartAim` and `GetFacingTurnRate`. They default to the old behaviour, so the wizard is unchanged.

Files: `SpitterEnemy.h`/`.cpp`, `SpitterEnemyTests.cpp`, `RangedEnemyBase.h`/`.cpp`, `EnemySpawner.cpp`, `EnemySpawnerTests.cpp`, `EnemyDebugCommands.cpp`. Tests: `Enemies` 46, `Run` 45, `Levels` 9, `Combat` 56: 156 of 156.
- New: `Enemies.SpitterEnemy.MoleDigsInFiresAndRunsWhenReached` covers every state change and the sinking.
- New: `MoleFiresOnlyFromTheGroundAndRunsTwiceAsFast` checks the clips, the stepped player, no shots above ground, the limited turn, coming out and the run away.
- New: `CircleSitsOnWhatThePlayerStandsOn` checks a 150 cm rock with a ledge above it: the circle goes on the rock, under a moving player, and hits them.
- `FindEnemyClassByName` now also checks "Mole".

**Not seen in play.**

## 14. Update: the bat Flyer

The Flyer is now a bat. **Assets** (`/Game/Characters/Bat/`): `SK_Bat` (594 triangles, 60 cm tall, 138 cm across the wings), `MI_Bat`, `T_Bat`, `Animations/A_Bat_Fly`. The source is `C:\Dev\Models\Flyer\Meshy_AI_Rigged_Low_Poly_Bat_20261223_animate.glb`. The imported files and `bat.py` are in `C:\Dev\Models\Flyer\Prepared`. A stray sphere in the file was left out.

**The flap is made by hand:** the file has a rig but no clips. `bat.py` writes one looping wing beat of 16 frames (0.53 s at 30 fps):
- the wings swing from 55° up to 25° below level, with the middle and tip joints following a little later, so the tips trail;
- the body leans 15° forward and rises 3 cm on each down stroke;
- the legs are tucked back, and the tail sways.

It plays on a loop through the stepped player (§9). `Flap Rate` on the Flyer changes its speed. The old bob still runs on top of it. Nothing about how it flies has changed.

Files: `FlyerEnemy.h`/`.cpp`, `FlyerEnemyTests.cpp`. Tests: `Enemies` 47, `Run` 45, `Combat` 56: 148 of 148. New: `Enemies.FlyerEnemy.IsABatThatFlapsInSteps`.

**Not seen in play.**

## 15. Update: every enemy tweakable in the Editor

Almost every enemy number was already an editable property, but the game spawned the C++ enemies directly, so there was no asset to change them on (only the slime and the boss had Blueprints).

- **New Blueprints**, with no logic of their own: `BP_Brute` (`/Game/Characters/Ogre`), `BP_Flyer` (`/Game/Characters/Bat`), `BP_Mole` (`/Game/Characters/Mole`) and `BP_Wizard` (`/Game/Characters/DarkWizard`). Open one and use **Class Defaults** to change, for example, the Mole's `Attack Range` under Ranged > Attack. Health, contact damage and hit rate are under Stats > Base Stats.
- **Project Settings > Game > Enemy Tuning** (`UEnemyTuningSettings`) says which Blueprint spawns for each C++ enemy. These four are the defaults. Clear a field to spawn the plain C++ enemy again.
- The spawner swaps the class wherever it spawns: roster entries, level mixes, `GrantMoney.SpawnEnemy`, and the flyer packs of the level twist. Its per-type caps count the Blueprint.
- A value changed in a Blueprint wins over the C++ default. Values left alone keep following the code.

Files: `EnemyTuningSettings.h`/`.cpp`, `EnemyTuningSettingsTests.cpp`, `EnemySpawner.cpp`, `EnemySpawnerTests.cpp` (its tests now accept a Blueprint child where they checked for the exact C++ class). Tests: `Enemies` 48, `Run` 45, `Levels` 9, `Boss` 57, `Combat` 56: 215 of 215. New: `Enemies.EnemyTuningSettings.SpawnsTheBlueprintSetForEachEnemy`.

**Not seen in play.**

## 16. Update: a bigger Mole

The Mole is shown at twice its imported size: 148 cm tall and 192 cm long. Its collision is doubled too (84 cm radius; Unreal keeps a capsule at least as tall as it is wide). Its burrow depth, barrel position and feet offset are doubled as well.
- The walk and run clips play at half speed for the same ground speed (`Walk Animation Speed` 400, `Run Animation Speed` 800), so its longer strides do not slide.
- Its distances, speeds and the circle are unchanged.
- The size is a constant in `SpitterEnemy.cpp` (`MoleScale`). To try other sizes in `BP_Mole`, change the Mesh's scale and the Capsule size there.

Tests: `Enemies` 48, `Run` 45, `Combat` 56: 149 of 149. `MoleFiresOnlyFromTheGroundAndRunsTwiceAsFast` now checks the size. **Not seen in play.**

## 17. Update: the Mole leans back in the ground

While it digs in, the Mole now leans back as it sinks: nose up, tail down, so the barrel on its back points up into the air. The lean is `Burrow Tilt Pitch` (Spitter > Mole), 30° by default. It straightens as it comes out, and the firing recoil tips it a little further.

- The lean lifts the front, so `Burrow Depth` is now 85 cm (was 60). That depth was picked from Blender renders of the buried pose: with the lean, only the barrel and the top of the back are above the ground, and the head stays under it. At 60 cm about half the body showed.
- The shell now leaves from where the barrel's mouth sits when dug in, about half a metre above the ground.

Test: `MoleFiresOnlyFromTheGroundAndRunsTwiceAsFast` now checks that the model's nose points 30° up while buried, still toward the player, and is level again once it is out. `Enemies` 48 of 48. **Not seen in play.**

## 18. Update: the charge shrine and its crystal

The reward totem (the shrine you charge by standing at it) is now a stone shrine with a crystal in its front slot.

**Assets** (`/Game/Environment/Shrine/`):
- `SM_Shrine` (3,000 triangles, 100 × 100 × 190 cm, pivot on its base, 3 convex collision hulls) with `MI_Shrine` from `M_EnvironmentProp`, using its color, normal and roughness textures.
- `SM_ShrineCrystal` (148 triangles, shown at half its file size, 47 cm tall, no collision) with `MI_ShrineCrystal`.
- `M_Gemstone`: a new material for the crystal. Its parameters are `BaseColor` (texture), `Tint`, `RoughnessValue` 0.08 and `SpecularValue` 1, for a polished, glassy shine. It also has `RimGlow`, a fresnel glow on the edges, and `Glow` and `GlowColor`, the light from inside.

Source: `C:\Dev\Models\Shrine\*.zip`. The prepared files and `shrine.py` are in `C:\Dev\Models\Shrine\Prepared`.

**Placing the crystal:** the slot was measured on the model with ray casts in Blender. It is 45 cm tall, 24 cm wide and 14 cm deep, centred 148 cm up the front. The crystal sits at `(0, 18.8, 148.1)` from the shrine's base, half in the slot. In `BP_RewardTotem`, select the **Crystal** component and move it to fine-tune.

**The glow** (`ARewardTotem`, Totem > Crystal):
- While charging, the crystal's `Glow` goes from `Crystal Min Glow` 0.05 to `Crystal Max Glow` 4 with the bar. It dims again if the bar drains.
- A soft point light (`Crystal Light Intensity` 40 cd, `Crystal Light Radius` 450 cm, no shadows) brightens with it.
- Once used, it stays fully lit for the rest of the run.
- `Crystal Glow Color` sets the colour of both the glow and the light.

The shrine is now the totem's default `Custom Mesh`, set in code so the Blueprint's viewport shows it too. Clear it for the old glowing pillar; the crystal is hidden then.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`. Tests: `Rewards` 32, `Run` 45, `Levels` 9, `Campaign` 18: 104 of 104.
- New: `Rewards.Totem.ShrineCrystalBrightensAsItChargesAndStaysLit`.
- `CustomMeshAndMaterial` now asks for the pillar explicitly.

**Not seen in play.**

## 19. Update: the ogre's landing puff

When the ogre lands his body slam, a low-poly puff of dust and a few stones burst out from where he hit.

**Assets** (`/Game/Effects/`):
- `SM_FxPuff`: an 80-facet blob, slightly out of round.
- `SM_FxDebris`: a 20-facet stone chunk.

  Both are flat-shaded, with no collision. They are made by `C:\Dev\Models\Effects\fx_meshes.py`.
- `M_FxFlat`: the particle's own colour, fully rough, with a little `SelfLight` so the dust is not black in shadow.
- `NS_OgreSlam`: two emitters made from the engine's Upward Mesh Burst template.

| Emitter | What it does |
|---|---|
| Puff | 16 dust-coloured blobs (0.62, 0.58, 0.52) spread out low along the ground (65–85° from straight up, 300–520 cm/s). Strong drag slows them fast, and they drift up a little. Each grows, swells and then pops away to nothing over 0.55–0.85 s. |
| Debris | 9 small dark stones (7–13 cm) flicked up within 35° of vertical at 500–800 cm/s. They tumble and fall under heavy gravity and are gone within about a second. |

- **Stepped like the animations:** the system ticks at a fixed 1/12 s (`Fixed Tick Delta`), so the particles move in the same held steps as the characters.
- **Blocky fade:** the puffs vanish by shrinking rather than fading, which suits the low-poly look.

**Code** (`ABruteEnemy`):
- At the moment of landing, `Slam Effect` is played on the ground at the landing point.
- `Slam Effect Scale` sets its size. Both are under Brute > Slam on `BP_Brute`.
- To tune the effect itself, open `NS_OgreSlam`: spawn counts, speeds, colours and lifetimes are in each emitter's modules.

Files: `BruteEnemy.h`/`.cpp`, `BruteEnemyTests.cpp`. Tests: `Enemies` 48, `Run` 45, `Combat` 56: 149 of 149.
- `LeapsToAFixedSpotAndSlamsWithoutDamage` now checks that one landing effect is asked for, on the ground where he hit.
- The headless test runs have no graphics, and Unreal spawns no particles without them, so the particles themselves can only be checked in the Editor.

**Not seen in play.**

**Made a bit bigger** (a later request): the puffs are now 33–52 % of the mesh's size (were 25–40 %), at 340–600 cm/s. The stones are 9–17 % (were 7–13 %), at 550–880 cm/s. The puffs are about 30 % larger and the whole burst spreads about 15 % wider. Then bigger again (the next request): puffs 45–70 % at 400–700 cm/s, stones 12–22 % at 620–980 cm/s, so the puffs are now about 75 % larger than at first. To go further, raise those values in `NS_OgreSlam`: Puff and Debris > Initialize Particle > Mesh Uniform Scale Min/Max, and Add Velocity > Velocity Speed.

**A ring of air rushing out** (a later request): the Puff emitter now throws its puffs flat instead of in a loose cloud, like air rushing out from under him.
- 26 puffs (were 16), all launched between 84° and 90° from straight up, so they stay level with the ground.
- They start 20 cm above the ground and leave at 1150–1400 cm/s.
- Drag of 4 brakes them hard, so the ring shoots out and stalls about 3 m away, near the edge of the slam circle.
- Each puff grows as it goes and pops at the end (0.6–0.8 s). The stones are unchanged.
- The directions are random, so the ring is even but not perfectly spaced.

**Flatter and wider** (the next request: "spread out more horizontally and not just straight up"):
- **Why the puffs rose:** the velocity module's *Use Velocity Distribution* was on, which pulled directions toward its axis (straight up). It is now off, and every puff leaves within 4° of level (`Inner Cone Angle` 86).
- **Flattened puffs:** the puff mesh is drawn 1.5 × 1.5 × 0.6 (Puff > Mesh Renderer > Meshes > Scale), so each puff is a wide, low pancake.
- **No spinning:** the puffs' random starting angle and spin are switched off (*Initial Mesh Orientation*, *Update Mesh Orientation*), so the flattened blobs never tip on their sides.
- **Lower and further:** the upward drift is gone, the puffs start 10 cm up, and they leave at 1300–1600 cm/s. The ring now reaches about 3.5 m.

## 20. Update: shrine size

`ARewardTotem` gained **Shrine Size** (Totem > Visual, 1 by default). It grows or shrinks the whole shrine together: the stone, the crystal (now attached to the stone, so it stays in its slot), the crystal's light reach and the bar's height. The activation range (`Activation Radius`) is left as it is.

- The size and look are applied in `OnConstruction` as well as `BeginPlay`, so they show in the `BP_RewardTotem` viewport and in the level before play.
- The totem spawner uses `BP_RewardTotem`, so setting **Shrine Size** in its Class Defaults changes every shrine in the run.
- A placed shrine can override it on its own.
- The spawner keeps its own `Footprint Radius` for where shrines fit, so a much bigger shrine may need that raised too.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`. Tests: `Rewards` 33, `Run` 45, `Levels` 9, `Campaign` 18: 105 of 105. New: `Rewards.Totem.ShrineSizeScalesStoneCrystalAndBar`. **Not seen in play.**

## 21. Update: the crystal's deep glow

The first crystal light (40 cd, 450 cm) read like a flashlight. I gave the developer seven options to choose from, and they picked four:

1. **Inner core glow** (`M_Gemstone`). The glow is now strongest on the facets that face the camera and fades toward the edges: `Glow × Lerp(EdgeGlow 0.15, CoreBoost 1.6, 1 − Fresnel(CoreFocus 1.5))`. The rim glow was cut from 0.4 to 0.12. All three new values are material parameters.
2. **Slow breathing** (`CrystalPulseSeconds` 2.5, `CrystalPulseDepth` 0.35). The glow and light dim by up to 35% and come back on a cosine. The pulse scales with the charge: none on an empty bar, full once used. A spent shrine now keeps ticking only so the crystal can keep breathing.
3. **Soft, wide, dim light**: 15 cd, 900 cm reach, a 40 cm source radius (`CrystalLightSoftness`, with double that for the soft source radius) and shine 0.25 (`CrystalLightShine`, the specular scale). The light size grows with Shrine Size.
4. **Colour shift**: from `CrystalStartColor` (cool blue) to `CrystalGlowColor` (gold), blended through the hues between them (`LerpUsingHSV`, via violet and rose) rather than through grey. The crystal and its light share the colour.

All of these are in Totem > Crystal on `BP_RewardTotem`, which picked up the new defaults.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`; asset `M_Gemstone` (Editor, through unreal-mcp). Tests: `Rewards` 34, `Run` 45, `Campaign` 18: 97 of 97. New: `Rewards.Totem.ShrineCrystalBreathesAndWarmsAsItCharges`. The old brightness test now turns the pulse off so it can check exact values. **Not seen in play.**

## 22. Update: a clear glass crystal that fills with light

The developer asked for the crystal to look like clear glass, with no colour or shine, until it charges and the coloured light shows through it.

- **`M_Gemstone` is now glass**: Translucent, Two Sided, lit per pixel (Surface Forward Shading), with refraction (IOR 1.4). The base colour is a near-black `GlassColor`, roughness is 0.03 and specular 0.5, so only clean reflections show. The texture no longer tints it; it adds a little facet detail to the glow (`TextureDetail` 0.35, desaturated).
- **Opacity follows the glow**: from `ClearOpacity` 0.08 to `FullOpacity` 0.8 at `Glow` = `FullColourGlow` (4, the shrine's Max Glow). An empty crystal is almost invisible glass, and a charged one is full of coloured light.
- **The rim glow now scales with Glow too**, so an empty crystal has no coloured outline.
- **`CrystalMinGlow` defaults to 0** (was 0.05), so an empty crystal has no colour at all.
- **Failure:** doing all the material edits in one script crashed the Editor (nothing had been saved). Redone in small steps, saving after each: graph nodes, blend mode, lighting mode, two-sided, refraction. None of them crashed, so the likely cause was the unused-node cleanup or auto-layout that came last. Both were skipped, so the old `Tint` node is still in the graph, unconnected.

Files: `RewardTotem.h`, `RewardTotemTests.cpp`; asset `M_Gemstone` (Editor, through unreal-mcp). Tests: `Rewards` 34, `Run` 45: 79 of 79. **Not seen in play.**

## 23. Update: a soft bubble around the shrine, and a slightly dimmer world

**The bubble.** The hard glowing disc is gone. In its place:

- **A low dome** (`Bubble`, the engine sphere, as wide as `ActivationRadius` and `BubbleHeight` 0.55 of that tall). It uses the new `M_ShrineBubble`: additive and unlit. It glows mostly at its edge (Fresnel, `EdgeSharpness` 3, `EdgeGlow` 1) with a faint fill (`Fill` 0.08), and a depth fade (`GroundFade` 60 cm) softens the line where it meets the ground.
- **A soft light on the ground** (`RangeDisc`, now the engine plane). It uses the new `M_ShrineGroundGlow`: additive and unlit, brightest at the centre and fading to nothing at the edge (`Softness` 1.6).
- **Both follow the crystal.** They take its colour (blue to gold), go from `BubbleIdleGlow` 0.3 to `BubbleChargedGlow` 1.2 as it charges, and breathe with it. The ground light is 0.6 of the bubble (`GroundGlowStrength`). Both are hidden once the shrine is used. They are set up in `OnConstruction` too, so they show in the Blueprint viewport.

**The world.** Every level's sun and sky light come from `ASkyLightingActor`. A new `SetMood` scales them on top of the level's own tint. The game mode calls it with **Sky Mood** settings, which can be edited on `BP_GrantMoneyGameMode`:

- `SunBrightness` 0.85
- `AmbientBrightness` 0.65, which deepens the shade so glows stand out
- `PictureBrightness` −0.3 stops, an exposure bias that leaves automatic exposure working

Setting the mood again does not stack. 1, 1, 0 puts the level back exactly. A sky placed in a level keeps whatever strengths were set on it by hand.

**Editor work** (unreal-mcp), done in small steps with a save after each, following the crash in §22:

- Created `M_ShrineBubble` and `M_ShrineGroundGlow`.
- The first recompile of the bubble failed with "Only transparent or postprocess materials can read from scene depth". The depth fade needs the blend mode, so I set additive first and then it compiled.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`, `SkyLightingActor.h`/`.cpp`, `GrantMoneyGameMode.h`/`.cpp`, `GrantMoneyCampaignTests.cpp`. Tests: `Rewards` 35, `Campaign` 19, `Boss` 57, `Run` 45: 156 of 156. New tests:

- `Rewards.Totem.SoftBubbleShowsTheRangeAndGlowsWithTheCrystal`
- `Campaign.Sky.MoodDimsTheWorldOnTopOfTheLevelSky`

**Not seen in play.**

## 24. Update: BP_ChargeShrine and BP_SkyLighting

**The shrine.** `BP_RewardTotem` was renamed **`BP_ChargeShrine`** (`/Game/Blueprints`) in the Editor, so it is easy to find. Unreal updated `BP_RewardTotemSpawner` to point at it, and both are saved. A redirector may be left under the old name. The shrine also gained **Bubble Size** (Totem > Bubble, 1 = exactly the charging range), so the glowing circle can be resized without changing where the player charges. It shows in the Blueprint viewport.

**The sky.** The new **`BP_SkyLighting`** (`/Game/Blueprints`, child of `ASkyLightingActor`) holds all of the lighting:

- the **Sun** component (strength, colour, angle) and the **SkyLight** component (ambient strength, colour);
- the **Sky Mood** settings, which moved here from the game mode (§23).

The actor reads its lights as the Blueprint sets them and applies the mood in `BeginPlay`. The game mode defaults to `BP_SkyLighting` (a `ConstructorHelpers` class finder, falling back to the C++ class). `BP_GrantMoneyGameMode` was set to it explicitly in the Editor and saved, because that Editor session had started before the Blueprint existed. A level tint (Hell, Highlands) still replaces the sun and ambient strength and colour for that level, with the mood on top. A sky placed by hand in a level keeps its own settings.

Files: `SkyLightingActor.h`/`.cpp`, `GrantMoneyGameMode.h`/`.cpp`, `RewardTotem.h`/`.cpp`, `GrantMoneyCampaignTests.cpp`, `RewardTotemTests.cpp`. Assets: `BP_SkyLighting` (new), `BP_ChargeShrine` (renamed), `BP_RewardTotemSpawner`, `BP_GrantMoneyGameMode`. Tests: `Rewards` 35, `Campaign` 19, `Boss` 57, `Run` 45, `Levels` 9: 165 of 165. **Not seen in play.**

## 25. Fix: the bubble can be scaled and moved in the viewport

**Failure (mine):** the developer scaled and moved the `Bubble` component in the Blueprint viewport, but it did not change. `OnConstruction`, which runs on every edit, reset the bubble's scale and place from `ActivationRadius × BubbleSize`.

**Fix:**
- The `Bubble` component's own transform is now its size. Its default scale (5, 5, 2.75, matching the default 250 cm range) is set once in the constructor, and code no longer changes it.
- The ground light (`RangeDisc`) is now attached to the bubble, so it matches its width and follows it. Construction only keeps it 3 cm above the ground, whatever the bubble's height.
- `BubbleSize` and `BubbleHeight` were removed. The bubble and the charging range (`ActivationRadius`) are now set separately.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`. The test now scales and moves the bubble the way the viewport does, reruns construction, and checks that both are kept and the ground light follows.

The first build failed because the developer's Editor had the DLL open. After they closed it, it built. Tests: `Rewards` 35, `Run` 45, `Campaign` 19, `Levels` 9: 108 of 108. **Not seen in play.**

## 26. Update: the bubble is the charging area

After the developer made the bubble bigger, the shrine only charged once they were well inside it, because charging still used the old `ActivationRadius` (250 cm from the shrine's centre).

- **`ActivationRadius` is removed.** `FindActivator` now asks `IsTouchingBubble`: the player's position is put into the `Bubble` component's own space, so the check follows its scale, any stretch (an ellipse on the ground) and any move.
- **The player's body width counts** (`GetSimpleCollisionRadius`), so charging starts as soon as any part of the player touches the bubble.
- **Height is ignored**, as before.
- If more than one player is inside, the one deepest in charges it.

Files: `RewardTotem.h`/`.cpp`, `RewardTotemTests.cpp`. New test: `Rewards.Totem.ChargesWhenThePlayerTouchesTheBubble` (the rule for round, stretched and moved bubbles, plus a 400 cm bubble in the world that charges from its edge).

The build waited until the developer closed their Editor. Tests: `Rewards` 36, `Run` 45, `Campaign` 19, `Levels` 9: 109 of 109. **Not seen in play.**

---

# Part C – Prompt used

"He is the archer enemy replacement to fit a more fantasy perspective can you add him into the archer enemy spot and change the archer enemy attack to a fireball based off the low poly flame that is in the dark wizard enemy area. Can you do this for me and also add the new main character model under the MainCharacter folder I added who has a separate slide animation I would like to add to sliding on top of some changes after you have everything set up"

"Would you be able to create a sort of stepping animation based off these instructions? … Can you do this for all the animations we currently have and all future animations? Don't go overboard. Also can you interpolate the slide to standing animations at all? The slide looks really good but sliding off the side of a cliff snaps back to the standing pose and looks a bit jarring"

"Alright I found a falling and a falling to landing animations. Can you add them and do the same thing with the animation stepping and also interpolate them between each other … I just added a jump as well so add that to the list"

"This might be impossible but can you make it so the slimes and slime boss has a stepping animation? They are being bounced by something other than an actual animation so I figure it might not be possible"

"I just added the ogre model for the brute that slams down, with it I have animations for jumping, and plummeting and standing up from a belly flop. … Can you mix those three together into one body slam animation for the slam attack. Also I want the slam to knock back the surrounding monsters when it lands like the slime boss slams. Also extend the range of the ogre slam and make them jump higher."

"The next I want to set up is the artillery model and animations. I want the artillery unit to start firing from far away, instead of just a hard lead I want the artillery to fire directly on top of the player when it shoots to discourage them sitting still and not moving. If at all possible have the indicator for them shooting appear on top of models or things they are standing on … the mole model will dig into the ground and start firing turning to face the player while in the ground and aiming the barrel on its back towards them. When the player runs towards them they will actively undig out of the ground and run away. Use the Dog Eat animation to dig into the ground and wolf alert when it digs out … they will move twice as fast as the other mobs when running away … Do the same stepping animation you did for everything else"

"Can you help me with getting a simple flying animation for the new flying model? I have it in Models/Flyer"

"Can you go through and make sure properties of the different enemies are editable within the engine for quick tweaking? Like the spitter range for attack"

"I want the mole to be like twice as big"

"The mole when it burrows can you make it tilt slight back so the barrel is aimed up at the air while still appearing burrowed underground?"

"So I just added meshes for the charge shrine under Dev/Models/Shrine. There is a stone shrine and a crystal that will go into the slot of the stone shrine … as the shrine charges the crystal grows brighter until you finally fully charge and it would be glowing from then on. I guess the crystal would have a shader on it that makes it look like a gemstone which I hope you can apply for me."

"I was thinking if you can do a low poly kind of pixel art puff of smoke out from the ogre when he lands and along with light debris kind of explosion nothing too noisy visually but I think it might look cool."

"Is there a way I can grow the effect or you can? just a bit"

"Make it bigger"

"Is there any chance we can make it like a circular plume that spreads out in a cartoony way from the ogre when it lands? like air rushing from the sudden vacuum"

"It looks pretty good but could it spread out more horizontally and not just straight up. Also could you blueprint the shrines so I can adjust their sizes"

"Can you make the shrine into a blueprint so I can edit the size, also can you give me options of ways we can change up the lighting with the crystal? I want to give it a deep glow that is apparent to the person but doesn't just look like a bright flash light"

"Build 1, 2, 3 and 5"

"Can you put a shader material on them to make them look like clear gems and then when they glow into a color the light can shine through them? Like they are basically glass or gem that has no luster or color when you approach"

"Can you instead of the hard light circle can you have a soft light circle like a slightly opaque light around the shrine almost like a magical bubble around it that softly lights the area. I was also thinking maybe a slightly darker environment to make the colors pop not like actually dark but a slightly dimmer skybox light"

"Can you make the shrine into a blueprint for me and also the environment like skybox into a blueprint so I can affect the values of lighting on the skybox and the values of the size of the glowing circle around the shrine directly"

"I cannot edit the bubbles size directly for some reason, like it lets me change scale but the physical bubble doesn't change when I move it or grow it on the screen"

"So now the bubble is in a good size but I would like it to be when the player is inside the bubble at all it starts to charge but it currently only charges when the player is a bit closer than the bubble extends which seems bad"
