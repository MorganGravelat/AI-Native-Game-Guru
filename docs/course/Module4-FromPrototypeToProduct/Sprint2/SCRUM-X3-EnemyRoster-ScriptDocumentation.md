# SCRUM-X3 – Enemy Roster: Brute, Flyer, Spitter, Archer

> **Update:** the Brute is now an ogre with a belly-flop slam that reaches further, jumps higher and throws other enemies (SCRUM-X13 §12). The Spitter is now a Mole that digs in to fire, aims right at the player, puts its circle on top of whatever they stand on and runs when reached (SCRUM-X13 §13). The Archer now looks like a dark wizard and throws fireballs. Its numbers are unchanged. See `Sprint3/SCRUM-X13-Characters-ScriptDocumentation.md`.

## Module 4 Sprint 2 – Development and Recording Guide

`SCRUM-X3` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the third Module 4 feature: the slime is no longer alone. Four new enemy types join it, each with one clear idea, and the spawner now works from a **roster** that brings them in over the run.

| Enemy | In one line |
|---|---|
| Slime (unchanged) | Walks at you; hurts on contact. |
| **Brute** | Slow and tough. Crouches, leaps to where you stood, and the landing throws you. The slam does no damage. |
| **Flyer** | Fast, in the air, dies to one orb. Comes in packs. |
| **Spitter** | Keeps its distance and lobs a shot at where you are going. A red circle on the ground fills up, then the area is hit. |
| **Archer** | Keeps its distance, aims, and fires a straight arrow you sidestep. |

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18): the new `GrantMoney.Enemies` area 29 of 29, and because this feature changes `AEnemyBase`, the boss and the spawner, the whole `GrantMoney` suite was run once at the end: **278 of 278**. **Nothing has been played in the Editor.** How the enemies look, read and feel, and whether a default run is still beatable, is the developer's check (§10).

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no player controller and no screen. |
| Developer reported | The developer played it in the Editor and said what they saw. |

At the time of writing the first three apply. Nothing is "Developer reported" yet.

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X3 | Expand the enemy roster with distinct behaviours (Brute, Flyer, Spitter, Archer next to the Slime) and have the spawner mix them in over a run. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| The slime behaves as before | `ASlimeEnemy` untouched; `AEnemyBase` only gained optional hooks | Existing `Combat.*`, `Boss.*`, `Pickups.*` tests pass unchanged |
| Brute: telegraphed leap to a fixed spot | `FBruteLeapState`, `ABruteEnemy::AdvanceLeap` | Tests `Enemies.BruteLeap.StateMachine`, `Enemies.BruteEnemy.LeapsToAFixedSpotAndSlamsWithoutDamage` |
| Brute: the slam throws the player and does no damage; a dash dodges it | `AGroundTelegraphAttack` with `Damage` 0 and a knockback, through `AGrantMoneyPlayerCharacter::ApplyKnockback` | Tests `Enemies.BruteEnemy.SlamThrowsThePlayerAndStaysOnTheMap`, `Enemies.GroundTelegraphAttack.KnockbackThrowsThePlayerWithoutDamage` |
| Brute: optional shove for other enemies | `bSlamKnocksBackEnemies` (off) | Test `Enemies.BruteEnemy.OptionalShoveForOtherEnemies` |
| Flyer: fast, airborne, one hit | `AFlyerEnemy` (Flying mode, 8 health) | Tests `Enemies.FlyerEnemy.FastAndFragile`, `HoversThenSwoops` |
| Flyer: follows the ground height, hurts only at the player's height | `FHoverMath`, `CanDealContactDamage` | Tests `Enemies.HoverMath.HeightAndVerticalSpeed`, `Enemies.FlyerEnemy.HoversThenSwoops` |
| Flyer: drops land on the ground on a flat level | `AEnemyBase::bDropPickupsOnGround` | Test `Enemies.FlyerEnemy.DropsLandOnTheGroundOnAFlatLevel` |
| Spitter: aims ahead of a moving player, never off the map, on the ground | `FLeadAimMath`, `ASpitterEnemy::ComputeSpitTarget` | Tests `Enemies.LeadAim.PredictPosition`, `Enemies.LeadAim.ClampToArena`, `Enemies.SpitterEnemy.LeadsAMovingTargetAndStaysOnTheMap` |
| Spitter: a circle that fills, then hits once, only inside | `FGroundTelegraphState`, `AGroundTelegraphAttack` | Tests `Enemies.GroundTelegraph.FillAndSingleDetonation`, `Enemies.GroundTelegraphAttack.DamagesOnlyInsideAndOnlyOnce`, `MovingOutAvoidsIt`, `Enemies.SpitterEnemy.SpitLandsOnceWhereItWasAimed` |
| Archer: keeps a range, aims, fires a straight arrow | `ARangedEnemyBase`, `AArcherEnemy`, `AEnemyProjectile` | Tests `Enemies.KeepRange.DecideWithHysteresis`, `Enemies.RangedShot.AimThenFire`, `Enemies.RangedEnemyBase.*` (2), `Enemies.ArcherEnemy.*` (2) |
| Arrows hurt the player, stop at walls, expire | `AEnemyProjectile::Advance` | Tests `Enemies.EnemyProjectile.HitsTheFirstTargetOnce`, `BlockedByWallsNotByEnemies` |
| Enemy attacks never hurt enemies | One rule, `AEnemyBase::CanEnemyAttackHurt` | Asserted in the telegraph, projectile, spitter and brute tests |
| Attacks are cleaned up when the owner dies or the run ends | `bCancelIfOwnerDies`, `AEnemyBase::IsRunOver` | Tests `Enemies.GroundTelegraphAttack.CancelledWhenOwnerDiesOrRunEnds`, `Enemies.EnemyProjectile.BlockedByWallsNotByEnemies`, `Enemies.SpitterEnemy.SpitLandsOnceWhereItWasAimed`, `Enemies.BruteEnemy.SlamThrowsThePlayerAndStaysOnTheMap` |
| The spawner mixes types from data, phased in over the run | `FEnemyRosterEntry`, `FEnemyRoster`, `AEnemySpawner::Roster` | Tests `Enemies.Roster.*` (2), `Run.EnemySpawner.DefaultRosterPhasesIn`, `SetRosterAndPacks` |
| The Module 3 single-class spawner still works | An empty roster spawns only `EnemyClass`; a roster entry with no class means `EnemyClass` | All ten existing `Run.EnemySpawner.*` tests pass with an empty roster; `SetRosterAndPacks` |
| Console commands for a clean demo of each enemy | `GrantMoney.SpawnEnemy`, `SpawnerEnabled`, `ClearEnemies`, `SpawnerTime`, `Swarm`, `PlayerWeapon` | Compiled; the calls behind them are tested (`Run.EnemySpawner.SwarmModeAndOnOffSwitch`, `FindEnemyClassByName`). Typing them: §10 Pending |

**Related tickets:** SCRUM-28/29 (enemy base and climbing), SCRUM-42 (the boss lunge, whose pure-logic split this copies), SCRUM-X1 (`ApplyKnockback`, the dash that dodges the slam), SCRUM-X2 (ground height under the Flyer, the Spitter's circle and the Brute's landing), SCRUM-X4 (new player attacks will meet airborne targets), SCRUM-X5 (per-level rosters through `SetRoster`, the portal's swarm through `SetSwarmMode`).

---

# Part A – Change Report

## Milestone Summary

Four enemy classes, two shared attack actors, one shared "ranged enemy" base, a file of pure combat math, and a data-driven roster on the spawner. Every placeholder look is built from engine basic shapes in C++; no asset was created or changed.

## Files Created

| File | Purpose |
|---|---|
| `Public/EnemyAttackMath.h`, `Private/EnemyAttackMath.cpp` | Pure logic, no world access: `FBruteLeapState`, `FLeapMath`, `FHoverMath`, `FLeadAimMath`, `FGroundTelegraphState`, `FKeepRangeMath`, `FRangedShotState`. |
| `Public/EnemyRoster.h`, `Private/EnemyRoster.cpp` | `FEnemyRosterEntry` (the editable roster line) and `FEnemyRoster` (pure eligibility, weighted pick, pack size). |
| `Public/GroundTelegraphAttack.h`, `.cpp` | `AGroundTelegraphAttack`: the red circle that fills, then damages and/or throws what is inside. Used by the Spitter and the Brute. |
| `Public/EnemyProjectile.h`, `.cpp` | `AEnemyProjectile`: a straight swept shot. The Archer's arrow. |
| `Public/RangedEnemyBase.h`, `.cpp` | `ARangedEnemyBase` (abstract): keep a preferred range, aim, fire. Parent of Spitter and Archer. |
| `Public/BruteEnemy.h`, `.cpp` | `ABruteEnemy`. |
| `Public/FlyerEnemy.h`, `.cpp` | `AFlyerEnemy`. |
| `Public/SpitterEnemy.h`, `.cpp` | `ASpitterEnemy`. |
| `Public/ArcherEnemy.h`, `.cpp` | `AArcherEnemy`. |
| `Private/EnemyPlaceholderShapes.h` | Small helpers that build and tint the engine-shape placeholders. |
| `Private/EnemyDebugCommands.cpp` | The six console commands (not in shipping builds). |
| `Private/Tests/EnemyRosterTestScene.h` | Test helper: a test world with a flat synthetic map, a floor and damageable stand-in victims. |
| `Private/EnemyAttackMathTests.cpp`, `EnemyRosterTests.cpp`, `GroundTelegraphAttackTests.cpp`, `EnemyProjectileTests.cpp`, `RangedEnemyBaseTests.cpp`, `BruteEnemyTests.cpp`, `FlyerEnemyTests.cpp`, `SpitterEnemyTests.cpp`, `ArcherEnemyTests.cpp` | 29 tests in the new `GrantMoney.Enemies` area. |
| `Public/EnemyRouting.h`, `Private/EnemyRouting.cpp`, `Private/EnemyRoutingTests.cpp` | Added later: `FEnemyRouting`, the way around a tree or prop (see "Going around obstacles" in §4), and its 5 tests. |

## Files Modified

| File | Change |
|---|---|
| `Public/EnemyBase.h`, `Private/EnemyBase.cpp` | New, all optional: `SetTargetOverride`, `SetArenaOverride` / `ResolveArena` / `GetArena` / `FindGroundZ` (moved up from the boss so every enemy can ask about the map), `GetTargetVelocity` (moved up from the boss), `CanDealContactDamage` hook, `XpOrbValue`, `bDropPickupsOnGround`, and the two static rules `CanEnemyAttackHurt` and `IsRunOver`. |
| `Public/BossSlimeEnemy.h`, `Private/BossSlimeEnemy.cpp` | Lost its private copy of the arena lookup and `GetTargetVelocity`; it uses the base class's. No behaviour change. |
| `Public/EnemySpawner.h`, `Private/EnemySpawner.cpp` | `Roster`, `PackSpreadRadius`, `bSpawningEnabled`, `SwarmIntervalScale`; `MakeDefaultRoster`, `SetRoster`, `ResolveEntryClass`, `SetSwarmMode`, `SetSpawningEnabled`, `SpawnEnemyOfClass`, `FindEnemyClassByName`, `GetActiveEnemyCountOfClass`. `SpawnBatch` rolls the roster per slot and spawns packs. |
| `Private/EnemySpawnerTests.cpp` | The shared scene sets an empty roster (the existing tests are about one enemy type); four new tests. |

## Files Not Changed

`SlimeEnemy`, `ContactDamageComponent`, `AttackHitComponent`, `HealthComponent`, `MagicOrbProjectile`, `StarterWeaponComponent`, the HUD, the boss encounter, the game mode, and everything under `Game/Content`.

---

# Part B – Developer Implementation Guide

## 1. Objective

Give the run variety: threats the player has to read and answer differently (move out of a circle, sidestep an arrow, dash a slam, shoot down a swarm), arriving one at a time as the run goes on.

## 2. Why This System Exists

With one enemy type the only question a run asks is "can you out-damage the crowd". Each new type asks a different one, and all four attacks are **telegraphed**: the player always sees it coming and always has an answer.

## 3. Prerequisites

- SCRUM-X1: `AGrantMoneyPlayerCharacter::ApplyKnockback` and the dash's immunity.
- SCRUM-X2: `FSpawnArena::GetGroundZAt`.
- The existing `AEnemyBase` (targeting, walking, climbing, health, contact damage, drops, emergence) and `AEnemySpawner`.

## 4. Architecture Overview

```
AEnemyBase (walk at target, climb, contact damage, death, drops, emergence)
 ├─ ASlimeEnemy ── ABossSlimeEnemy                    (unchanged)
 ├─ ABruteEnemy        leap:  FBruteLeapState + FLeapMath ──► AGroundTelegraphAttack (knockback, 0 damage)
 ├─ AFlyerEnemy        hover: FHoverMath
 └─ ARangedEnemyBase   range: FKeepRangeMath, aim/fire: FRangedShotState
     ├─ ASpitterEnemy  aim:   FLeadAimMath ──► AGroundTelegraphAttack (damage)
     └─ AArcherEnemy   ──► AEnemyProjectile

AEnemySpawner ── Roster: TArray<FEnemyRosterEntry> ── FEnemyRoster::SelectIndex (pure)
```

**The house pattern (from the boss lunge):** every behaviour is a small plain struct or static function with no world access (`EnemyAttackMath.h`), and a thin actor that feeds it positions and game time and reacts to what comes back. The structs are tested with numbers; the actors are tested in a test world.

**Brute.** `Idle → Windup → Airborne → Recover → Idle`. A leap may start when the target is `LeapMinRange`..`LeapMaxRange` away and the cooldown is over. At the start of the windup the landing spot is fixed: on the line to the player, short of them by both body radii plus `LeapStandOff`, pulled back onto the playable map, on the ground there. A landing circle appears at once and fills over the windup plus the flight. The brute then flies a parabola to that spot (its position is set from `FLeapMath::ComputeArcPosition` each frame; no physics). On landing it sets the circle off itself, so a slam can never happen without the brute arriving. A brute killed in the windup or in the air takes its circle with it.

**Flyer.** Always in the movement component's Flying mode. The base class still steers it at the player; `AFlyerEnemy` only adds height: `HoverHeight` above the higher of the ground under it and the ground `TerrainLookAhead` in front (so it rises before a hill), dipping to the player's height inside `SwoopRange`. Its capsule overlaps other pawns instead of blocking them, so a pack does not jam on itself or on the ground crowd. Contact damage needs it to be within `ContactVerticalReach` of the player's height.

**Ranged base.** Each tick `FKeepRangeMath::Decide` says Approach, Hold or Retreat (with hysteresis so it does not shuffle on a boundary). Whenever the target is within `AttackRange` and the cooldown is over it stops, turns red over `AimSeconds`, and `FireShot` runs. Once it starts aiming it always fires. It does not aim while climbing, and does not retreat off the map or backwards up a wall.

**Spitter.** With `SpitLeadStrength` above 0 (it is 0 now, see the last section) `FireShot` predicts where the player will be when the shot lands (`velocity × SpitFuseSeconds × SpitLeadStrength`, capped by `SpitMaxLeadDistance`), pulls that onto the map, puts it on the ground, and spawns the circle there. The damage timing is the circle's; the arcing blob is only a visual carried by the same actor.

**Archer.** `FireShot` spawns an `AEnemyProjectile` aimed at the player's centre (in 3D, so it works across height). The arrow moves itself with a swept sphere each tick: it damages the first thing `CanEnemyAttackHurt` accepts, flies through enemies, stops at anything static that blocks pawns, and expires.

**Who can be hurt.** One rule for every enemy attack: `AEnemyBase::CanEnemyAttackHurt` (a living `UHealthComponent`, and not an `AEnemyBase`). Damage goes through `UGameplayStatics::ApplyDamage`, so the dash's immunity (SCRUM-X1) blocks spit and arrows like any damage.

**Spawner.** Each slot of a batch rolls the roster: among entries whose `StartSeconds` has passed and whose `MaxAlive` is not used up, pick one by `Weight`. An entry with `PackSize` above 1 brings that many, placed within `PackSpreadRadius` of the first. The default roster's first entry has **no class**, which means "the spawner's `EnemyClass`". That is how `BP_EnemySpawner` keeps spawning `BP_SlimeEnemy` as its basic enemy without the Blueprint being touched.

**How the player's weapon meets them.** `UStarterWeaponComponent` picks the nearest enemy by ground-plane distance and fires at the middle of its bounds in 3D, so orbs travel up to a hovering Flyer or a Brute in mid-leap. Nothing in the weapon was changed.

**Going around obstacles (added later).** Enemies used to climb everything in their way, whole trees included. Now, when a wall or prop blocks an enemy, `FEnemyRouting::Plan` compares two times: climbing (height / `ClimbSpeed`) and the extra walking around it. It looks to both sides, nearest spots first, for one with an open way to the player and floor under it. If walking is quicker the enemy goes to that corner, then chases as usual; otherwise it climbs as before. Enemies still climb over each other.

It stays cheap because nothing is planned until an enemy is actually blocked, the result is kept until the corner is reached, and at most 8 enemies plan in one frame (the rest wait a frame). Three detours in quick succession and the enemy climbs instead, so a dead end cannot hold it. The boss's split pieces do not use it: they climb at 900 cm/s.

| Setting (any enemy Blueprint, Enemy > Traversal) | Default | Effect |
|---|---|---|
| `Max Detour Distance` | 600 cm | How far to the side it may go. Higher = walks around bigger things. 0 = always climbs. |
| `Climb Speed` | 80 cm/s | Also decides the choice: the slower the climb, the more often it walks around. |

## 5. Design decisions

| Decision | Why |
|---|---|
| "Knocks back without damaging" = the Brute's slam throws **the player** and deals 0 damage | The developer's wording was read this way and it is in the Module 4 README. `SlamDamage` is a property (default 0), and `bSlamKnocksBackEnemies` (default off) covers the other reading with a simple radial shove. |
| A dash dodges the slam (`bSlamDodgeableByDash` on) | Rewards the dash. Turn it off to make the slam unavoidable inside the circle. |
| The landing spot is fixed when the windup starts | Same rule as the boss lunge: the telegraph is honest, and walking out of the circle always works. |
| The brute lands short of the player | So the two capsules never end up inside each other. |
| The leap is a set path, not physics | It goes over the crowd and props and always arrives where the circle says. |
| The Flyer hovers 170 cm up and follows terrain height | Low enough to read as "at the player", high enough to clear the ground crowd. It asks the terrain for the height instead of colliding with it. |
| The Flyer hatches from the ground like every enemy | The spawner already does this for all enemies; it then lifts off. No special case. |
| Flyer contact damage needs the same height | The existing contact check is ground-plane only; without this a Flyer passing overhead would hurt. |
| Spit aims at where the player stands (`SpitLeadStrength` 0; it was 0.9) | The developer asked for it after playing: keep moving and you are safe. The lead aim is still there to turn up. |
| A jump does not clear the spit circle (`MaxHeightAbove` 220 cm, jump is 160 cm) | "The player has to move out of the way." Lower it to let a jump dodge. |
| Arrows have no lead by default | "A simple ranged projectile user." `ArrowLeadStrength` is there to raise. |
| Telegraphs and arrows disappear if their owner dies | Kills are rewarded. `bCancelIfOwnerDies` on each actor turns it off. |
| Roster entries unlock by survival **seconds** | Easy to read in the Details panel and to line up with a recording ("flyers from 0:30"). |
| A pack uses one batch slot | Flyers arrive as a group even while batches are still one enemy. Each member still counts toward the cap. |
| Ranged enemies keep (small) contact damage | Standing on a Spitter should not be free. |
| Ways around are found with a few collision checks, not a navigation mesh | The maps are generated when the level starts, so a navigation mesh would have to be rebuilt each time and kept in step with climbing. The need is only short detours. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
`EnemyBase`, `SlimeEnemy`, `BossSlimeEnemy` and `BossLunge`, `ContactDamageComponent`, `AttackHitComponent`, `MagicOrbProjectile`, `StarterWeaponComponent`, `EnemySpawner`, and the API notes from SCRUM-X1 and X2. Two findings shaped the work: contact damage ignores height, and the weapon already aims in 3D.

### Step 2 – Pure logic first
`EnemyAttackMath` and `EnemyRoster`: state machines and math with no actors.

### Step 3 – Small hooks on `AEnemyBase`
The arena lookup and `GetTargetVelocity` moved up from the boss. Added `SetTargetOverride` (tests, decoys), `CanDealContactDamage`, `XpOrbValue`, `bDropPickupsOnGround` and the two shared rules.

### Step 4 – The two attack actors
`AGroundTelegraphAttack` and `AEnemyProjectile`, each driven by an `Advance(DeltaSeconds)` that Tick calls and tests call directly.

### Step 5 – The enemies
`ARangedEnemyBase`, then Spitter and Archer on top of it; Brute and Flyer directly on `AEnemyBase`.

### Step 6 – The spawner
The roster, packs, the on/off switch, swarm mode, `SpawnEnemyOfClass`.

### Step 7 – Console commands and tests
`EnemyDebugCommands.cpp`; 33 tests.

## 6A. Designer / Developer Setup

**Nothing is required.** `BP_EnemySpawner` inherits the default roster and keeps `BP_SlimeEnemy` as the basic enemy. (This is how Blueprint defaults work, but it has not been seen in the Editor: §10.)

**To give an enemy a real model or sounds (when the assets exist):**
1. Content Browser → right-click → **Blueprint Class** → **All Classes** → pick `BruteEnemy` (or `FlyerEnemy`, `SpitterEnemy`, `ArcherEnemy`) → name it `BP_BruteEnemy`.
2. Open it. In **Components**, select **BodyMesh** (and **HeadMesh** etc.) and either swap **Static Mesh** and the material, or untick **Visible** and add your own mesh under **VisualRoot** (anything under VisualRoot rises with the emergence and squashes with the windup).
3. In **Class Defaults**, the **Audio** categories hold the sound slots (`Hit Sound`, `Death Sound`, and per type: `Leap Windup Sound`, `Leap Sound`, `Slam Sound`; `Aim Sound`, `Shot Sound`). Empty = silent.
4. Open `BP_EnemySpawner` → **Class Defaults** → **Spawning → Roster** → set that entry's **Enemy Class** to the Blueprint.

**To restyle the circle or the arrow:** Blueprint children of `GroundTelegraphAttack` / `EnemyProjectile`, then set **Telegraph Class** on the Brute/Spitter Blueprint or **Projectile Class** on the Archer Blueprint. The circle has `Warning Sound` and `Impact Sound` slots; the arrow has `Hit Sound`.

**To change the mix:** `BP_EnemySpawner` → **Spawning → Roster**. Delete every entry to go back to slimes only.

## 7. Tunable values

**Stats** (`Stats` component base values and class defaults):

| | Slime | Brute | Flyer | Spitter | Archer |
|---|---|---|---|---|---|
| Max health | 30 | 150 | 8 | 25 | 20 |
| Move speed (cm/s) | 250 | 130 | 520 | 180 | 200 |
| Contact damage | 10 | 15 | 6 | 5 | 5 |
| XP orb value | 5 | 25 | 3 | 10 | 8 |
| Capsule radius / half-height (cm) | 30 / 30 | 60 / 70 | 28 / 28 | 40 / 45 | 28 / 75 |
| Placeholder | sphere | dark-red squat cylinder + block head | purple cone + wing bar | yellow-green ball + cone mouth | tall blue cylinder + head + bow bar |

For reference: the player runs at 600 cm/s and the starter orb does 10 damage.

**`ABruteEnemy`** – *Brute → Leap:* `LeapMinRange` 350 cm, `LeapMaxRange` 1100 cm, `LeapWindupSeconds` 0.7, `LeapHorizontalSpeed` 900 cm/s, `LeapMinAirSeconds` 0.6, `LeapMaxAirSeconds` 1.2, `LeapApexHeight` 350 cm, `LeapRecoverSeconds` 0.8, `LeapCooldownSeconds` 5, `FirstLeapDelaySeconds` 1.5, `LeapStandOff` 20 cm. *Brute → Slam:* `SlamRadius` 320 cm, `SlamDamage` 0, `SlamKnockbackSpeed` 1100 cm/s, `SlamKnockbackUpSpeed` 550 cm/s, `bSlamDodgeableByDash` true, `bSlamKnocksBackEnemies` false, `TelegraphClass`. *Brute → Visual:* `BodyColor`, `WindupSquash` 0.4.

**`AFlyerEnemy`** – *Flyer → Hover:* `HoverHeight` 170 cm, `SwoopRange` 500 cm, `VerticalSpeed` 450 cm/s, `VerticalGain` 5, `TerrainLookAhead` 150 cm, `MinGroundClearance` 40 cm. *Flyer → Combat:* `ContactVerticalReach` 90 cm. *Flyer → Visual:* `BodyColor`, `BobAmplitude` 12 cm, `BobFrequency` 1.5 Hz.

**`ARangedEnemyBase`** (Spitter / Archer values) – *Ranged → Movement:* `PreferredRangeMin` 550 / 650 cm, `PreferredRangeMax` 950 / 1050 cm, `RangeHysteresis` 80 cm, `RetreatSpeedScale` 0.6. *Ranged → Attack:* `AttackRange` 1200 / 1250 cm, `AimSeconds` 0.4 / 0.6, `ShotCooldownSeconds` 3.5 / 2.2, `FirstShotDelaySeconds` 1.0 / 0.8. *Ranged → Visual:* `BodyColor`, `AimColor`.

**`ASpitterEnemy`** – *Spitter → Spit:* `SpitFuseSeconds` 1.4, `SpitRadius` 170 cm, `SpitDamage` 15, `SpitLeadStrength` 0, `SpitMaxLeadDistance` 900 cm (only used with a lead), `TelegraphClass`.

**`AArcherEnemy`** – *Archer → Arrow:* `ArrowSpeed` 800 cm/s, `ArrowDamage` 10, `ArrowLifetimeSeconds` 3, `ArrowLeadStrength` 0, `ProjectileClass`.

**`AGroundTelegraphAttack`** (the enemy sets Radius, FuseSeconds, Damage and knockback when it spawns one; the rest are class defaults): `MaxHeightAbove` 220 cm, `MaxDepthBelow` 120 cm, `bCancelIfOwnerDies` true, `ImpactFlashSeconds` 0.2, `LobApexHeight` 400 cm, `RingColor`, `FillColor`, `ImpactColor`.

**`AEnemyProjectile`:** `HitRadius` 14 cm, `bCancelIfOwnerDies` true, `Color`.

**`AEnemyBase`** (new): `XpOrbValue` 0 (= the orb's own 5), `bDropPickupsOnGround` false.

**`AEnemySpawner`** (new) – *Spawning:* `bSpawningEnabled` true. *Spawning → Roster:* `PackSpreadRadius` 250 cm and `Roster`:

| # | Enemy Class | Weight | Start Seconds | Max Alive | Pack Size |
|---|---|---|---|---|---|
| 0 | (none = `EnemyClass`, the slime) | 10 | 0 | 0 (no limit) | 1 |
| 1 | `FlyerEnemy` | 2 | 30 | 6 | 3 |
| 2 | `ArcherEnemy` | 2 | 70 | 3 | 1 |
| 3 | `SpitterEnemy` | 1.5 | 100 | 2 | 1 |
| 4 | `BruteEnemy` | 1 | 130 | 2 | 1 |

*Difficulty:* `SwarmIntervalScale` 0.7. The Module 3 interval, batch and cap values were unchanged at this point (raised later, see the last section); the roster changes what spawns, and a flyer pack adds up to two extra enemies to its batch (still under the cap).

**Console commands (not in shipping builds):**

| Command | Effect |
|---|---|
| `GrantMoney.SpawnEnemy <Slime\|Brute\|Flyer\|Spitter\|Archer> [count=1] [distance=700]` | Spawns that enemy around the player with the spawner's placement rules. Not counted toward the cap. |
| `GrantMoney.SpawnerEnabled <0\|1>` | Stops or resumes normal spawning. |
| `GrantMoney.ClearEnemies` | Removes every enemy except the boss; no drops. |
| `GrantMoney.SpawnerTime <seconds>` | The spawner acts as if the run were that far in (roster and difficulty). `-1` = follow the run again. |
| `GrantMoney.Swarm <0\|1>` | Swarm mode: fastest spawning, whole roster, any run state. |
| `GrantMoney.PlayerWeapon <0\|1>` | Turns the automatic weapon off or on, so an enemy lives long enough to film its attack. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read EnemyBase, SlimeEnemy, BossSlimeEnemy and BossLunge, ContactDamageComponent, AttackHitComponent, MagicOrbProjectile, StarterWeaponComponent and EnemySpawner. Tell me how an enemy finds, chases and hurts the player, how the player's weapon picks and hits a target, and what would go wrong for an enemy that is in the air." |
| Plan | "I want four new enemies next to the slime. A brute that leaps and slams down, knocking the player back without damaging them. Flyers that come at the player fast through the air but die quickly. A spitter whose shot shows as a red circle on the ground that fills with red, and the player has to move out; it leads the player's movement to catch them out. An archer that shoots arrows the player has to avoid. Follow the boss lunge's pattern: pure logic structs with thin actors. Tell me what is shared and which files you will add." |
| Pure logic | "Write the leap state machine and arc, the hover height, the lead aim with a clamp to the playable map, the telegraph timing, the keep-your-distance decision and the aim-then-fire loop as plain structs and static functions with no world access. Test them with numbers." |
| Shared attacks | "Make one ground telegraph actor (ring, a fill that grows over the fuse time, then one hit for everything inside, with optional knockback) and one straight enemy projectile (swept, hurts the player, flies through enemies, stops at walls, expires). Enemies must never hurt each other. Both go away if their owner dies or the run ends." |
| Enemies | "Build Brute, Flyer, Spitter and Archer from engine shapes, each a different shape and colour so I can tell them apart, with mesh and sound slots and every number editable with units. The brute's slam goes through the player's ApplyKnockback and does zero damage by default. Make sure the player's orbs can hit a flyer, and that a flyer's XP orb lands on the ground." |
| Spawner | "Give the spawner a roster: class, weight, the time it starts appearing, a max alive, a pack size. Slimes from the start, then flyers, archers, spitters and brutes phasing in, tuned gently. BP_EnemySpawner has BP_SlimeEnemy saved as its enemy class and must keep working without me opening it. I also need a way to swap the roster per level later and to force maximum spawning." |
| Recording tools | "Add console commands so I can film each enemy alone: spawn one by name near me, stop the normal spawner, clear the arena, and switch my weapon off." |
| Verification | "Write tests for every behaviour in a ticking test world where it matters: the arrow hits, is blocked and expires; the circle hurts only inside and only once; the slam throws a real player character and does no damage; the flyer's drop lands on the floor. Run every area you touched and then the whole suite once. List what only I can check by playing." |
| Going around obstacles (later) | "Enemies pursue in a straight line, but is there a simple system we can set up for them to move around objects when it makes more sense, like if a tree is in their way? I don't want them to climb over the entire tree. Would it be costly performance wise to have them quickly route around things that can be navigated in a second rather than ten seconds over?" |

## 9. Common Mistakes

All of these happened during this work.

### 9.1 Contact damage ignores height
Read in `UContactDamageComponent::IsInReach`: "touching" is measured on the ground plane only. A Flyer cruising 170 cm above the player would have hurt them. Found while reading, before any Flyer code: the base class got a `CanDealContactDamage` hook, the Flyer answers it with a height check, and the Brute uses the same hook to switch its touch off in mid-leap.

### 9.2 Forward-declared components in subclass constructors
The first build failed on `Emergence->Duration` (Flyer) and the second on `ContactDamage->Reach` (Brute): `EnemyBase.h` only forward-declares those component classes, so each subclass that touches one needs its header.

### 9.3 A loop variable named `Mesh`
`for (UStaticMeshComponent* Mesh : ...)` inside a character class is a compile error in this project (it hides `ACharacter::Mesh`, warning C4458 treated as an error). Renamed.

### 9.4 Tests that assumed a spawned character stays exactly where it was put
First test run: 27 of 29. Both failures were test expectations, not game bugs. A character spawned on a floor is nudged by the movement component to sit about 2 cm above it, so "the archer's arrow direction from the spawn point" was off by just over the tolerance and "the brute is at Z 70" read 72.4. The tests now measure from where the actor really is.

### 9.5 Aiming while climbing, and retreating up a wall
Caught on review before playing: a ranged enemy that started to aim half-way up a wall would stop moving, and a climber that stops moving falls off; and one backing away into a prop would have climbed it backwards. It now does not aim while climbing and treats a wall behind it like the map edge.

### 9.6 An orb left in the sky
Also on review: a Brute killed at the top of its arc would have dropped its XP orb 3.5 m up on a flat level (the Module 3 rule is "drop where it died"). `bDropPickupsOnGround`, added for the Flyer, is on for the Brute too.

### 9.7 A roster test that could have passed or failed by luck
The first draft of the default-roster test rolled the roster about 35 times and expected a Brute, which has roughly a 1 in 16 share: about a 13% chance of none. The test now rolls 120 times with a fixed seed.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Enemies` (first run) | 27 of 29 (§9.4) |
| Same, after fixing the two test expectations | 29 of 29 |
| `python scripts/run_tests.py` (whole suite, once, after the last source change) | **278 of 278**: Audio 4, Boss 25, Combat 33, Effects 12, Enemies 29, Environment 3, Levels 2, Map 4, Movement 17, Pickups 29, Progression 13, Rewards 22, Run 32, Terrain 17, UI 12, Weapons 24 |
| Going around obstacles, later: `--filter GrantMoney.Enemies+GrantMoney.Combat+GrantMoney.Boss+GrantMoney.Terrain` | **167 of 167** |

Going around obstacles: `Enemies.Routing` has `TakesTheQuickerWay`, `NeverWalksOffALedge`, `WalksAroundATree`, `ClimbsOutOfADeadEnd` and `CrowdGetsPastTreesCheaply`. Measured in the last one, on the development computer in an Editor build: one plan around a tree took 5.8 microseconds (7 checks). 80 enemies reaching a row of trees made 25 detours, at most 2 starting in one frame, and 78 were past the trees after 10 seconds. That is the cost of planning only, not the game's frame rate.

New tests (33):

| Area | Tests |
|---|---|
| `Enemies.BruteLeap` / `LeapMath` | `StateMachine`, `AirTimeLandingAndArc`, `KnockbackVector` |
| `Enemies.HoverMath` | `HeightAndVerticalSpeed` |
| `Enemies.LeadAim` | `PredictPosition`, `ClampToArena` |
| `Enemies.GroundTelegraph` | `FillAndSingleDetonation` |
| `Enemies.KeepRange` / `RangedShot` | `DecideWithHysteresis`, `AimThenFire` |
| `Enemies.Roster` | `EligibilityByTimeAndCap`, `WeightedSelection` |
| `Enemies.GroundTelegraphAttack` | `DamagesOnlyInsideAndOnlyOnce`, `MovingOutAvoidsIt`, `CancelledWhenOwnerDiesOrRunEnds`, `KnockbackThrowsThePlayerWithoutDamage` |
| `Enemies.EnemyProjectile` | `HitsTheFirstTargetOnce`, `BlockedByWallsNotByEnemies` |
| `Enemies.RangedEnemyBase` | `ApproachHoldRetreat`, `AimsThenFiresOnACooldown` |
| `Enemies.BruteEnemy` | `LeapsToAFixedSpotAndSlamsWithoutDamage`, `SlamThrowsThePlayerAndStaysOnTheMap`, `OptionalShoveForOtherEnemies` |
| `Enemies.FlyerEnemy` | `FastAndFragile`, `HoversThenSwoops`, `DropsLandOnTheGroundOnAFlatLevel` |
| `Enemies.SpitterEnemy` | `LeadsAMovingTargetAndStaysOnTheMap`, `SpitLandsOnceWhereItWasAimed` |
| `Enemies.ArcherEnemy` | `FiresAStraightArrowThatHits`, `OptionalLeadAim` |
| `Run.EnemySpawner` | `DefaultRosterPhasesIn`, `SetRosterAndPacks`, `SwarmModeAndOnOffSwitch`, `FindEnemyClassByName` |

What the world tests use: the slam tests throw a real `AGrantMoneyPlayerCharacter`. Damage tests use plain stand-in actors with a `UHealthComponent`, because a character refuses engine damage in a test world that has no game mode (the same limit `EnemyBaseTests` notes). So **no test has seen spit or an arrow take health off the real player**; the path is the same `ApplyDamage` the slime's contact damage uses.

### Pending: not verified in the Editor

None of the following has been observed:

- What any of the four enemies looks like: size, colour, whether the silhouettes read from the game camera, the Flyer's bob, the Brute's crouch, the aim tint.
- What the circle looks like: whether two flat discs read as "a ring filling with red", whether it flickers against the ground or hangs over a cliff edge on Highlands, and the arcing blob.
- The Brute's leap in motion: the arc, landing next to the player, whether it ever lands inside a prop, how the throw feels, and that a dash through it really dodges.
- The Flyer in a real level: climbing over hills on Highlands, behaviour at the boundary wall, passing through the crowd, and whether orbs hit it reliably.
- Whether a Flyer hatching from the ground looks acceptable.
- Arrows and spit hurting the real player, and the dash's immunity blocking them.
- Whether the arrow is easy enough to see and to sidestep.
- The default roster in a full 3-minute run: whether it is still beatable, and whether the mix feels right. The numbers were chosen on paper.
- `BP_EnemySpawner` showing the five default roster entries and still spawning `BP_SlimeEnemy`.
- Going around the real trees and props: the tests use a plain trunk and boxes, not the game's meshes and their collision shapes.
- Every console command as typed.
- Enemy types on the boss phase (those alive stay alive, as slimes do) and on Highlands.
- Frame rate with telegraphs and arrows in a full crowd.
- Sounds: every new sound slot is empty.

**Developer check (yes/no):**

1. In a normal run, do only slimes spawn for the first 30 seconds, with flyers, archers, spitters and brutes appearing later?
2. Can you tell the five enemy types apart at a glance?
3. Does `GrantMoney.SpawnEnemy Brute` spawn a Brute that crouches, shows a circle, leaps into it and throws you without taking health?
4. Does dashing as it lands avoid the throw?
5. Do Flyers come at you through the air, die to one orb, and leave their XP orb on the ground?
6. Does a Flyer only hurt you when it comes down to you?
7. Does the Spitter's circle appear ahead of you when you run in a straight line, and miss when you change direction?
8. Does standing in the circle when it fills take health, and stepping out avoid it?
9. Does the Archer stop at a distance, turn red, and fire an arrow you can sidestep?
10. Does an arrow stop at a wall or prop?
11. Do `GrantMoney.SpawnerEnabled 0` and `GrantMoney.ClearEnemies` leave an empty arena?
12. Is a default run still beatable?
13. Do enemies walk around trees and small props instead of climbing them?
14. Do they still climb a long cliff?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- Going around is for short detours. An enemy does not plan a way through a maze or look for a distant ramp, and an obstacle tagged `GrantMoney.NoEnemyClimb` is still only slid along.
- A prop is seen by its collision shape. If a tree's shape is much wider than its trunk, enemies walk around the whole shape.
- No line of sight: an Archer fires at a player behind a wall (the arrow hits the wall), and a Spitter lobs over anything.
- The Brute's leap ignores what is between it and the landing spot, and lands on the map even if a prop stands there (the movement component pushes it out).
- The Flyer still collides with walls and props; it clears hills by asking the terrain for its height, not by ignoring collision. A prop taller than its hover height stops it until the player moves.
- Flyers do not block the spawner's clearance check, so another enemy can spawn underneath one.
- The circle is a flat disc: on Highlands it can stick out over a cliff edge or cut into a ramp.
- A circle hits by the target's centre point, not its body.
- Ranged enemies have no sound and no animation, only the colour change.
- Roster times are in seconds, so a level with a much shorter run needs its own roster.
- Enemies spawned with `GrantMoney.SpawnEnemy` do not count toward the spawner's cap.

## 12. Extension Ideas

- Per-level rosters and a swarm during the portal charge (SCRUM-X5, through `SetRoster` and `SetSwarmMode`).
- Elite variants as Blueprint children with other numbers.
- A decal or Niagara effect for the circle; a trail on the arrow.
- Line-of-sight checks for the Archer; the Spitter choosing a second shot where the player dodged to.
- Boss attacks built from `AGroundTelegraphAttack`.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the enemy, weapon and spawner code. Noted that contact damage ignores height and that orbs already aim in 3D. | The developer described the five enemies in their own words; "knocks back without damaging" was read as the player being thrown. |
| 2 | Wrote the pure logic (`EnemyAttackMath`, `EnemyRoster`). | None needed. |
| 3 | Moved the arena lookup and target velocity from the boss to `AEnemyBase`; added the optional hooks. | None needed. |
| 4 | Wrote the telegraph and projectile actors, then the four enemies. | Design choices recorded in §5. |
| 5 | Added the roster to the spawner, keeping an empty roster and a classless entry as the Module 3 behaviour. | None needed. |
| 6 | Wrote 33 tests. Two failed builds (§9.2, §9.3), then 27 of 29; fixed two test expectations (§9.4). | None needed. |
| 7 | Reviewed the behaviour on paper and fixed three things no test had asked about (§9.5, §9.6). | None needed. |
| 8 | Ran the whole suite once: 278 of 278. | Play checks left to the developer (§10 Pending). |
| 9 | Later: added `FEnemyRouting` so enemies walk around what is quicker to walk around. | The developer saw enemies climbing whole trees, and asked what a fix would cost in performance. |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint2\SCRUM-X3\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- Clean arena: `GrantMoney.SpawnerEnabled 0`, then `GrantMoney.ClearEnemies`.
- `GrantMoney.PlayerHealth 100000` so nothing ends the take. For clips 08 and 09 use `GrantMoney.PlayerHealth 300` instead, so the health bar visibly drops when a hit lands.
- `GrantMoney.PlayerWeapon 0` when the shot is about an enemy's attack (it would be shot dead otherwise); `GrantMoney.PlayerWeapon 1` when the shot is about killing it.
- `GrantMoney.SpawnEnemy <Name> [count] [distance]` puts the enemy in. `GrantMoney.ClearEnemies` between takes.
- `slomo 0.5` helps for the leap and the circle; `slomo 1` afterwards.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- To see an enemy's Details during Play: **F8**, click it in the viewport or the Outliner. **F8** again to return.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | The **Plan** prompt from §8 in the AI chat. |
| `01b-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | The AI's reply listing what is shared (ranged base, ground telegraph, enemy projectile) and the files it will add, if you have it. |
| `02a-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Public/EnemyAttackMath.h`: `EBruteLeapPhase` and `FBruteLeapState`. |
| `02b-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/EnemyBase.cpp`: `PlanLeapLanding` (the landing spot: stand-off, then the clamp to the map). |
| `02c-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/EnemyAttackMath.cpp`: `FLeadAimMath::PredictPosition` and `ClampToArena`. |
| `02d-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/GroundTelegraphAttack.cpp`, `Detonate`: the loop over targets, from the `IsInside` check to the damage call. |
| `02e-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/EnemyProjectile.cpp`, `Advance`: the loop over hits (enemies skipped, target hit, wall blocked). |
| `02f-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/FlyerEnemy.cpp`: `ComputeDesiredZ` and `CanDealContactDamage`. |
| `02g-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | `Private/EnemyRoster.cpp`: `FEnemyRoster::SelectIndex`. |
| `03-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Not playing. Content Browser → open `BP_EnemySpawner` → **Class Defaults** → **Spawning → Roster** with all five entries expanded (Enemy Class, Weight, Start Seconds, Max Alive, Pack Size). |
| `04a-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Playing, clean arena. `GrantMoney.SpawnEnemy Brute`, **F8**, select the Brute: Details panel, **Brute → Leap** and **Brute → Slam** categories. |
| `04b-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Same for `GrantMoney.SpawnEnemy Flyer`: **Flyer → Hover** and **Flyer → Combat**. |
| `04c-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Same for `GrantMoney.SpawnEnemy Spitter`: **Spitter → Spit** and **Ranged → Movement / Attack**. |
| `04d-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Same for `GrantMoney.SpawnEnemy Archer`: **Archer → Arrow** and **Ranged → Movement / Attack**. |
| `05-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` | Line-up: clean arena, weapon off, `GrantMoney.SpawnEnemy Slime`, `Brute`, `Flyer`, `Spitter`, `Archer` (one each). **F8** as soon as they have risen and frame all five in one view. |
| `06-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Brute. Weapon off. `GrantMoney.SpawnEnemy Brute 1 800`. Stand still for the first leap: crouch, circle filling, the arc, the landing, being thrown, health bar unchanged. Then on its next leap walk out of the circle (nothing happens), and on a third dash as it lands (not thrown). |
| `07-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Flyer. Weapon off. `GrantMoney.SpawnEnemy Flyer 3 1200`: they rise, fly in, swoop down and hit. Then `GrantMoney.PlayerWeapon 1` and `GrantMoney.SpawnEnemy Flyer 5 1200`: each dies to one orb and its XP orb appears on the ground. |
| `08-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Spitter. Weapon off. `GrantMoney.SpawnEnemy Spitter 1 800`. First shot: stand still, the circle fills under you and takes health. Second: run in a straight line, the circle appears ahead of you; stop short of it. Third: run, then turn before it lands. |
| `09-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Archer. Weapon off. `GrantMoney.SpawnEnemy Archer 1 1400`: it walks in, stops, turns red, fires; take the first arrow, sidestep the second. Walk toward it so it backs away. Then stand behind a prop or hill so an arrow stops against it. |
| `10-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | The roster over a run, shortened: `GrantMoney.ClearEnemies`, `GrantMoney.SpawnerEnabled 1`, weapon on. `GrantMoney.SpawnerTime 10` and hold for a few batches (slimes only); `GrantMoney.SpawnerTime 60` (a flyer pack arrives); `GrantMoney.SpawnerTime 170` (all five types). `GrantMoney.SpawnerTime -1` afterwards. |
| `11-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Live tuning. Clean arena, weapon off, `GrantMoney.SpawnEnemy Spitter 1 800`. **F8**, select the Spitter, set **Spit Radius** to 400 and **Spit Fuse Seconds** to 3, **F8** back: the next circle is large and slow. Then the same on a Brute with **Slam Knockback Speed** 2500. |
| `12-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Highlands: `GrantMoney.Highlands`, then the setup commands again, `GrantMoney.SpawnEnemy Flyer 4 1500` from the far side of a hill (they come over it), and `GrantMoney.SpawnEnemy Spitter 1 800` while standing on a plateau (the circle sits on the plateau). |
| `13-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Going around. Clean arena, weapon off, stand with a tree between you and the spawn side, `GrantMoney.SpawnEnemy Slime 10 1200`: they walk around the trunk. Then **F8**, select one slime, set **Enemy > Traversal > Max Detour Distance** to 0, **F8** back: that one climbs the tree. |

---

## Update: Bigger crowds that keep up (December 2026)

**Prompt:** "So now the difficulty system needs a revamp in the sense that the game starts introducing slimes in the first 2 minutes, then the next 2 minutes picks another enemy type to start introducing and so on every 2 minute chunk adding an enemy type for the level, there needs to be way more enemies spawning and if the player gets far away from an enemy then they can shrink into the ground and reappear near the player at a distance and continue pursuing them, sometimes they can appear in front of the player at a certain distance, basically just not on top of them but at the normal spawn radius and there needs to be more enemies"

**One new type every two minutes.** Slimes from the start, then a new type at 2:00, 4:00, 6:00 and 8:00. Earlier types keep coming. `AEnemySpawner::RandomizeEnemyOrder` mixes up which type gets which time at the start of each level, so two runs differ. The times themselves are `StartSeconds` in each level's roster. The order chosen is in the Output Log.

**More enemies.** The last play session's log showed the old spawner allowing 7 enemies at two minutes.

| On the spawner | Before | Now |
|---|---|---|
| Most alive, start / end | 6 / 30 | 16 / 110 (Desert x1.2, Hell x1.4) |
| Spawned per batch, start / end | 1 / 4 | 2 / 8 |
| Seconds between batches, start / end | 3.5 / 0.75 | 1.5 / 0.6 |
| `DifficultyCurveExponent` | 1.6 | 1.25 (less of a slow start) |

**Left behind.** An enemy more than `LeftBehindDistance` (2200 cm) from the player shrinks into the ground. It comes up again in the normal spawn ring (900 to 1500 cm; 600 to 1500 in Hell), `ReappearAheadChance` (35%) of the time within 35 degrees of where the player is heading. It is the same enemy with the same health, and it cannot hurt or be hurt until it has risen. `LeftBehindDistance` 0 turns this off.

| File | Change |
|---|---|
| `EnemySpawner` | The numbers, `RandomizeEnemyOrder`, `AdvanceLeftBehind`, `FindReappearLocation`. |
| `EnemyRoster` | `ShuffleOrder`. |
| `EnemyEmergenceComponent` | The rising animation can also run backwards (`BeginSinking`). |
| `EnemyBase` | `BeginSinking`, `IsSunk`, `RiseAt`. A Brute never sinks in mid-leap; a slime leaves its squish first. |
| `GrantMoneyLevelSelection.cpp`, `GrantMoneyGameMode.cpp` | The level rosters, and the call that mixes up the order. |

**Why it is built this way**

- A sinking enemy counts as "emerging". Every enemy type already stands still, holds its fire and cannot be targeted while emerging, so no type needed its own rule.
- It moves instead of being deleted and spawned again: its health, its type and the enemy count stay right, and nobody gets XP for it.
- At most 6 come up every 0.2 seconds, so a whole crowd left behind never costs one long frame.
- It goes on through the boss fight and the portal, when nothing new spawns.

**Verification.** 300 of 300 tests passed for `GrantMoney.Run`, `Enemies`, `Levels`, `Campaign`, `Boss`, `Combat`, `Terrain`, `Map`, `Weapons` and `Portal`. New: `Enemies.Roster.OrderIsMixedUpButTheTimesStay`, `Run.Emergence.SinksAndRisesBackToTheSameShape`, and in `Run.EnemySpawner`: `BlueprintSpawnerHasTheBigCrowds`, `LeftBehindEnemiesReappearNearThePlayer`, `SomeReappearAheadOfThePlayer`, `FullCrowdKeepsUpWithARunningPlayer`. In that last one 110 enemies cost 3.1 ms a frame on average and 7.2 ms at worst, on flat ground, game code only: drawing is not included.

**Not verified in the Editor:** how the crowds feel, the frame rate, the sinking and rising. Yes/no:

1. Are there enough enemies from the first minute on, without being hopeless?
2. Does a new enemy type show up at 2:00, 4:00, 6:00 and 8:00?
3. When you outrun a crowd, do the ones behind shrink away and others rise near you, some in front?
4. Do they ever come up too close?
5. Does the game stay smooth near the end of a round?
6. Do level-ups come too often now that there is more to kill?

**Known limits.** Only enemies from the normal spawner do this: not the boss, its swarm, the Desert's extra flyer swarms or enemies from `GrantMoney.SpawnEnemy`.

**Media:**

| File | What to record |
|---|---|
| `14-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Big crowds: `GrantMoney.SkipMainMenu 1`, Play, `GrantMoney.PlayerHealth 100000`. Film the first 20 seconds, then `GrantMoney.SpawnerTime 300` and 20 more, then `GrantMoney.SpawnerTime 590` and 20 more. Keep the enemy count at the top in frame. |
| `15-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` | Left behind: with a crowd around you, run, dash and slide away in a straight line. Turn the camera back to show the ones behind shrinking into the ground, then forward to show others rising ahead. |

---

## Update: Breathing room, fairer shots and circles that chase (December 2026)

**Prompt:** "So things from playing I noticed, the spawn rate is a tad bit too fast refilling up the enemy amounts and they come back almost instantly the player should be able to somewhat escape the mobs or at least gain breathing room when they kill a ton of them, having them spawn in front of the player is cool but space that out more to only punish fast moving players. The spitter enemies should target where the player is standing. The archers should have a more readable projectile for the player like a red arrow that is slightly more noticable like larger. The brute slam circle and the boss slam circle plus the phase 2 half health slam circle should persue the player at lets say 60% the base player walking speed when they start the level"

**Spawning**

| On the spawner | Before | Now |
|---|---|---|
| Seconds between batches, start / end | 1.5 / 0.6 | 2.0 / 1.0 |
| Spawned per batch, start / end | 2 / 8 | 2 / 6 |
| `LeftBehindDistance` | 2200 cm | 2800 cm |
| Time a left-behind enemy is gone | about 1 s | `ReturnSecondsMin` to `ReturnSecondsMax`: 5 to 9 s |
| Coming up ahead | 35% of them, for everyone, 900 to 1500 cm away | Only for a player averaging more than `AheadMinSpeed` (850 cm/s; they start at 600), up to 35% at `AheadFullSpeed` (1500). 1500 to 2200 cm away, at most one every 1.5 s |

- **Breather.** Killing 35% of the enemies allowed right now (at least 10) within about five seconds stops all spawning and returning for `BreatherSeconds` (5). Not during the portal charge.
- **Long climbs.** An enemy that has climbed for `MaxClimbSeconds` (3) and is still well below the player counts as left behind. The taller cliffs (SCRUM-X2 guide) would otherwise collect a crowd hanging on the wall.
- The most enemies alive at once did not change.

**Shots.** The Spitter aims at where the player stands. The Archer's arrow is bright red and about twice as long and thick; what it hits (`HitRadius` 14 cm) did not grow with it.

**Circles that chase.** The Brute's circle follows the player at `SlamChaseSpeed` 0.6 of the speed the player starts a level with (360 cm/s), until it lands. Speed upgrades help the player and not the circle. The boss's two circles do the same (SCRUM-X9 guide). `AEnemyBase::ChaseLanding` is the one rule for all three.

**Found by a test.** `Enemies.AttackMath.ChasingCirclesCanBeOutrunButNotIgnored` runs a player without upgrades away from each circle, a third of a second after it appears. The boss's slam caught them every time, so its windup went from 0.9 to 1.3 seconds. A player who only strolls away is still caught by all three.

**A bug found along the way.** `Boss.Swarm.EachSlimeIsASliceOfTheHealthBar` failed about one time in three: a slime that stood on another was carried off the map when the test moved the lower one. The game did the same to anything standing on an enemy that sinks and comes up elsewhere, and a sunk enemy could still be bumped into. A sunk enemy now has no collision, and the return test puts a second enemy on its back. The two areas then passed 13 times in a row.

**Verification.** 367 of 367 tests passed for `GrantMoney.Run`, `Enemies`, `Levels`, `Campaign`, `Boss`, `Combat`, `Terrain`, `Map`, `Portal`, `Movement`, `Rewards` and `Weapons`. New or extended: that test, `Run.EnemySpawner.ManyQuickKillsEarnABreather`, `LeftBehindStaysAwayForAWhileAndLongClimbsCount`, `SomeReappearAheadOfThePlayer` and `Enemies.BruteEnemy.*`.

**Not verified in the Editor.** Yes/no:

1. After you wipe out a big group, do you get a few seconds of calm?
2. Can you shake off a crowd by running, at least for a while?
3. Do enemies come up ahead of you only when you are really moving fast?
4. Is the arrow easy to see coming?
5. Can you outrun the Brute's circle, and does it catch you if you hesitate?
