# SCRUM-X4 – Combat Variety: New Attacks Through Upgrades

## Module 4 Sprint 2 – Development and Recording Guide

`SCRUM-X4` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the fourth Module 4 feature. Until now the player had one weapon, the magic orb, and every upgrade made that orb a little better. Now a level-up can hand the player a **whole new attack**, and several attacks run at once:

| Attack | In one line |
|---|---|
| Magic orb (unchanged) | Fires at the nearest enemy. |
| **Orbiting Blades** | Blades circle the player and cut what they touch. More levels: more blades, faster, harder. |
| **Shockwave** | Every few seconds a ring bursts out, hurting enemies and throwing them back. More levels: wider, harder, sooner. |
| **Chain Lightning** | Strikes the nearest enemy, then jumps to others nearby, never the same one twice. More levels: more jumps, harder, sooner. |
| **Dash Strike** | The dash from SCRUM-X1 now hurts enemies on its path and knocks them aside. |

Around them: **critical hits** (a chance for any hit, from any attack, to do double damage, raised by the new *Keen Edge* upgrade) and **floating damage numbers** (white for a hit, bigger and yellow for a crit).

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18). This feature changes the player character, the upgrade component, the orb's hit component and `AEnemyBase`, so the whole `GrantMoney` suite was run at the end: **326 of 326** (278 before this feature, 48 new). **Nothing has been played in the Editor.** How the attacks look, read and feel, whether the numbers are readable, and whether a run is now too easy, is the developer's check (§10).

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
| SCRUM-X4 | Expand combat mechanics and attack variety: new automatic attacks unlocked and levelled through the existing level-up choice, a dash that fights, critical hits, and hit feedback. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| More than one automatic attack can run at once | `UAutoAttackComponent` (abstract) and four components on the player, next to `UStarterWeaponComponent` | Tests `Weapons.AutoAttack.*` (7) |
| The orb behaves as before | `UStarterWeaponComponent` and `AMagicOrbProjectile` untouched; `UAttackHitComponent` sends the same damage through the shared path | The 24 existing `Weapons.*` tests and 5 `Combat.AttackHit*` tests pass unchanged |
| Orbiting blades: touch damage with a per-enemy cooldown, hits Flyers | `UOrbitBladesComponent`, `FOrbitBladeMath`, `TAttackHitCooldowns` | Tests `Combat.PlayerAttackMath.OrbitPositions`, `OrbitSweepTouches`, `HitCooldowns`; `Weapons.OrbitBlades.*` (4) |
| Shockwave: an expanding ring, one hit per enemy, knockback, the boss resists | `UShockwaveComponent`, `FShockwaveMath`, `AEnemyBase::ApplyKnockback` | Tests `Combat.PlayerAttackMath.ShockwaveRadiusOverTime`, `ShockwaveRingSegments`; `Weapons.Shockwave.*` (5) |
| Chain lightning: nearest first, limited jumps, no repeats | `UChainLightningComponent`, `FChainLightningMath::SelectChain` | Tests `Combat.PlayerAttackMath.ChainSelection`; `Weapons.ChainLightning.*` (4) |
| Dash strike: the dash damages and knocks aside what it passes | `UDashStrikeComponent`, `FDashStrikeMath`, bound to `UDashComponent::OnDashStarted / OnDashEnded` | Tests `Combat.PlayerAttackMath.DashSweepSelection`, `DashSideKnock`; `Weapons.DashStrike.*` (3) |
| First pick unlocks, later picks strengthen, stacks are capped | Attack upgrades add +1 to an attack level stat; the component reads it | Tests `Weapons.AutoAttack.LevelComesFromTheLevelStat`, `PlayerUnlocksAttacksThroughUpgrades`; `Progression.UpgradeComponent.Defaults` |
| Critical hits, one shared roll for every player attack including the orb, repeatable under test | `FCombatDamageMath::Roll`, `UCombatDamageSubsystem::DealDamage`, stats `CritChance` / `CritMultiplier`, upgrade *Keen Edge* | Tests `Combat.CombatDamage.*` (6) |
| All attack damage takes the engine damage path into `UHealthComponent` | `DealDamage` calls `UGameplayStatics::ApplyDamage` | Every world test reads the enemy's health after a real hit |
| Emerging and dead enemies are never hit | `UAutoAttackComponent::GatherTargets` uses `AEnemyBase::CanBeTargeted` | Tests `Weapons.AutoAttack.GathersOnlyEnemiesThatCanBeHit`, `Weapons.ChainLightning.StrikesFlyersAndTheBossAndCanCrit` |
| Works against the boss | Same path; `KnockbackScale` 0 on the boss | Tests `Weapons.OrbitBlades.CutsFlyersOverheadAndTheBoss`, `Weapons.Shockwave.KnocksEnemiesAwayButNotTheBoss`, `Weapons.DashStrike.HitsEnemiesOnThePathOnceAndKnocksThemAside` |
| Respects the Damage stat and Might | `UAutoAttackComponent::ComputeDamage` (formula in §4) | Tests `Combat.CombatDamage.AttackDamageFormula`, `DamageBonusesFromStats`; `Weapons.AutoAttack.DamageAndIntervalUseTheOwnersStats` |
| Stops when paused, when the run is over, when the player is dead; cleans up | `UAutoAttackComponent::IsAttackBlocked`, `OnAttackDeactivated`, `EndPlay` | Tests `Weapons.AutoAttack.StopsWhenPausedDisabledDeadOrRunOver`, `StopsWhenTheOwnerDies`, `PlaceholderVisualsAreSafeAndCleanedUp`; `Weapons.Shockwave.StopsWhenTheRunEndsOrThePlayerDies` |
| A bigger pool still offers up to three distinct, non-maxed choices | `UUpgradeComponent::RollOptions` (unchanged) | Test `Progression.UpgradeComponent.LargerPoolStillOffersThreeDistinctAndSkipsMaxed` |
| Unlocks read clearly on the level-up screen | `FRunHudFormat::FormatUpgradeOfferTitle`, `UUpgradeComponent::GetOfferTitle / GetOfferDescription` | Tests `Progression.UpgradeComponent.AttacksReadAsNewThenByLevel`, `UI.RunHudFormat.AttackUpgradesReadByLevel` |
| The HUD lists the new attacks | `FRunHudFormat::FormatUpgradeLine` (by level for an attack) | Test `UI.GameplayHud.ListsBuffsWithTimeAndUpgradesTaken` (extended) |
| Floating damage numbers with a toggle | `UDamageNumberComponent`, `ADamageNumber`, `FDamageNumberMath` | Tests `Combat.DamageNumbers.*` (3) |
| Console commands for recording | `GrantMoney.GiveUpgrade`, `DamageNumbers`, `CritChance`, `StarterWeapon`, and `PlayerWeapon` extended | Compiled; the calls behind them are tested (`Progression.UpgradeComponent.GrantUpgradeAppliesPicksWithoutAChoice`, `Weapons.AutoAttack.PlayerUnlocksAttacksThroughUpgrades`). Typing them: §10 Pending |

**Related tickets:** SCRUM-32/36 (the orb, `UAttackHitComponent`, upgrades and the level-up choice), SCRUM-53 (stat modifiers, which upgrades and buffs share), SCRUM-X1 (the dash this strike rides on), SCRUM-X3 (Flyers overhead, Brutes mid-leap, emerging enemies), SCRUM-X5 (carrying upgrades across levels: §4 "What a level change has to carry").

---

# Part A – Change Report

## Milestone Summary

One abstract attack component, four attacks built on it, one world subsystem that every player hit goes through, a damage-number component, a file of pure attack math, five new upgrades and six new stats. Every look is an engine cube with a glowing tint, made in C++; no asset was created or changed, and `WBP_LevelUp` was not touched.

## Files Created

| File | Purpose |
|---|---|
| `Public/PlayerAttackMath.h`, `Private/PlayerAttackMath.cpp` | Pure logic, no world access: `FAttackLevelMath`, `FAttackIntervalTimer`, `TAttackHitCooldowns`, `FAttackGeometry`, `FOrbitBladeMath`, `FShockwaveMath`, `FChainLightningMath`, `FDashStrikeMath`. |
| `Public/CombatDamageSubsystem.h`, `.cpp` | `FCombatDamageMath` (crit roll, expected value, the damage formula) and `UCombatDamageSubsystem` (world subsystem: `DealDamage`, the seeded crit stream, `OnDamageDealt`). |
| `Public/AutoAttackComponent.h`, `.cpp` | `UAutoAttackComponent` (abstract): level from a stat, when an attack may run, damage and interval formulas, target gathering, placeholder visuals. |
| `Public/OrbitBladesComponent.h`, `.cpp` | `UOrbitBladesComponent`. |
| `Public/ShockwaveComponent.h`, `.cpp` | `UShockwaveComponent`. |
| `Public/ChainLightningComponent.h`, `.cpp` | `UChainLightningComponent`. |
| `Public/DashStrikeComponent.h`, `.cpp` | `UDashStrikeComponent`. |
| `Public/DamageNumberComponent.h`, `.cpp` | `FDamageNumberMath`, `ADamageNumber` (one floating number) and `UDamageNumberComponent` (the pool, the colours, the switch). |
| `Private/CombatDebugCommands.cpp` | `GrantMoney.GiveUpgrade`, `DamageNumbers`, `CritChance`, `StarterWeapon` (not in shipping builds). |
| `Private/Tests/AttackTestScene.h`, `AttackTestTypes.h` | Test helpers: a test world with a stand-in player and frozen real enemies; a do-nothing concrete attack for testing the abstract base. |
| `Private/PlayerAttackMathTests.cpp`, `CombatDamageSubsystemTests.cpp`, `DamageNumberComponentTests.cpp`, `AutoAttackComponentTests.cpp`, `OrbitBladesComponentTests.cpp`, `ShockwaveComponentTests.cpp`, `ChainLightningComponentTests.cpp`, `DashStrikeComponentTests.cpp` | 43 new tests in `GrantMoney.Combat` and `GrantMoney.Weapons`. |

## Files Modified

| File | Change |
|---|---|
| `Public/GrantMoneyStatTypes.h` | Six stats appended to `EGrantMoneyStat`: `CritChance`, `CritMultiplier`, `OrbitBladesLevel`, `ShockwaveLevel`, `ChainLightningLevel`, `DashStrikeLevel`. |
| `Public/UpgradeTypes.h` | `FGrantMoneyUpgradeDefinition` gained `bIsAttack`, `StackDescription` and `GetDescriptionForStacks`. |
| `Public/UpgradeComponent.h`, `Private/UpgradeComponent.cpp` | Five new upgrades in the default pool (11 in total). New `FindUpgrade`, `GrantUpgrade`, `GetOfferTitle`, `GetOfferDescription`. `FGrantMoneyPickedUpgrade` gained `bIsAttack`. The offer roll itself is unchanged. |
| `Public/AttackHitComponent.h`, `Private/AttackHitComponent.cpp` | `TryHit` / `TryAreaHit` send damage through `UCombatDamageSubsystem::DealDamage` instead of calling `ApplyDamage` themselves. Same damage, same causer, same controller; a crit only if the shooter has crit chance. |
| `Public/EnemyBase.h`, `Private/EnemyBase.cpp` | `KnockbackScale` and `virtual ApplyKnockback`. |
| `Private/BossSlimeEnemy.cpp` | `KnockbackScale = 0`. |
| `Public/BruteEnemy.h`, `Private/BruteEnemy.cpp` | `KnockbackScale = 0.4`; `ApplyKnockback` refuses while the leap is in progress. |
| `Public/GrantMoneyPlayerCharacter.h`, `.cpp` | The four attack components and the damage-number component; base stats `CritChance` 0 and `CritMultiplier` 2; `SetAutoAttacksEnabled`. |
| `Public/RunHudFormat.h`, `Private/RunHudFormat.cpp` | `FormatUpgradeOfferTitle`, `FormatRoman`; `FormatUpgradeLine` lists an attack by level; names for the new stats; flat crit chance shown as percent. |
| `Private/LevelUpWidget.cpp` | Shows `GetOfferTitle` / `GetOfferDescription` instead of the raw name and description. |
| `Private/GameplayHudWidget.cpp` | Passes `bIsAttack` to `FormatUpgradeLine`. |
| `Private/EnemyDebugCommands.cpp` | `GrantMoney.PlayerWeapon` now switches every automatic attack, not only the orb. |
| `Private/UpgradeComponentTests.cpp`, `RunHudFormatTests.cpp`, `GameplayHudWidgetTests.cpp`, `BruteEnemyTests.cpp` | Pool count 6 → 11 and five new tests. |

## Files Not Changed

`StarterWeaponComponent`, `MagicOrbProjectile`, `HealthComponent`, `StatsComponent`, `DashComponent`, `LevelComponent`, the enemy spawner, the run controller, the game mode, the widget Blueprints and everything under `Game/Content`.

---

# Part B – Developer Implementation Guide

## 1. Objective

Make a run's build matter. Two players who level up five times should be able to end up fighting in visibly different ways, and movement (the dash) should be part of fighting rather than only a way out of it.

## 2. Why This System Exists

Every Module 3 upgrade changed a number on the one orb. That is progression, but it is not variety: the screen looks the same at level 10 as at level 1, only faster. Megabonk-style games get their variety from stacking attacks with different shapes: something around you, something in a ring, something that picks targets, something tied to how you move. This feature adds one of each, and the plumbing that makes a fifth a small job.

## 3. Prerequisites

- SCRUM-36: `UUpgradeComponent`, `FGrantMoneyUpgradeDefinition`, the level-up choice.
- SCRUM-53: `UStatsComponent` modifiers (an upgrade is one modifier).
- SCRUM-X1: `UDashComponent` and its `OnDashStarted` / `OnDashEnded` events.
- SCRUM-X3: `AEnemyBase::CanBeTargeted`, Flyers at 170 cm, the console commands for a clean arena.

## 4. Architecture Overview

```
AGrantMoneyPlayerCharacter
 ├─ UStatsComponent ── modifiers ◄── UUpgradeComponent (an upgrade = one AddModifier)
 ├─ UStarterWeaponComponent ──► AMagicOrbProjectile ──► UAttackHitComponent ─┐
 ├─ UOrbitBladesComponent     ┐                                              │
 ├─ UShockwaveComponent       ├─ UAutoAttackComponent::DealDamageTo ─────────┤
 ├─ UChainLightningComponent  │                                              ▼
 ├─ UDashStrikeComponent      ┘                       UCombatDamageSubsystem::DealDamage
 │      ▲ OnDashStarted / OnDashEnded                   1. crit roll (attacker's stats)
 ├─ UDashComponent                                      2. UGameplayStatics::ApplyDamage ──► UHealthComponent
 └─ UDamageNumberComponent ◄── OnDamageDealt ────────── 3. OnDamageDealt
```

**The house pattern again:** every rule is a plain struct or static function with no world access (`PlayerAttackMath.h`, `FCombatDamageMath`, `FDamageNumberMath`), and a thin component feeds it positions and time. The rules are tested with numbers; the components are tested against real enemies in a test world.

**An attack's level is a stat.** Each attack has its own level stat (`OrbitBladesLevel` and so on). `UAutoAttackComponent::GetLevel()` is `BaseLevel` + the owner's modifiers on that stat, rounded down, capped at `MaxLevel`. Level 0 is locked. So an attack upgrade is an ordinary upgrade definition, "+1 to `OrbitBladesLevel`", and `UUpgradeComponent` does not know attack components exist. The component listens to `UStatsComponent::OnStatChanged` and re-reads its level when its stat moves. A locked attack does not tick.

**When an attack runs.** `IsAttackActive()` = enabled, unlocked and not blocked. Blocked means the game is paused (components do not tick then anyway), the run has ended (`ARunController` in Won or Lost), or the owner's `UHealthComponent` is dead. The base class calls `OnAttackActivated` / `OnAttackDeactivated` when that changes, which is where each attack resets its timer and hides its visuals, and `TickAttack` every frame in between.

**One damage path.** `UCombatDamageSubsystem::DealDamage(Attacker, Target, BaseDamage, DamageCauser)`:
1. rolls a crit from the attacker's `CritChance` and `CritMultiplier` stats, using one seedable random stream per world;
2. calls `UGameplayStatics::ApplyDamage`, the same call enemies have always taken damage from;
3. if the target really lost health, broadcasts `OnDamageDealt`, which `UDamageNumberComponent` turns into a floating number.

The orb reaches it through `UAttackHitComponent` (the orb stays the damage causer, so kill credit is unchanged); the four new attacks reach it through `UAutoAttackComponent::DealDamageTo` (the player is the causer).

**Damage formulas.** For the four new attacks, per hit and before the crit roll:

```
damage = (AttackDamageAtLevel + FlatBonus × DamageBonusShare) × (1 + PercentBonus)
```

`FlatBonus` is the sum of the player's additive `Damage` modifiers (the *Damage* upgrade, +3 a pick). `PercentBonus` is the sum of the multiplicative ones (*Might* from the totem menu, SCRUM-X10). `DamageBonusShare` is per attack. A crit multiplies the result by `CritMultiplier` (2).

| Attack | `AttackDamageAtLevel` | `DamageBonusShare` | Then |
|---|---|---|---|
| Orbiting Blades | `BladeDamage` 6 + 1.5 × (Level − 1) | 0.5 | per cut |
| Shockwave | `Damage` 14 + 5 × (Level − 1) | 1 | per enemy, once per ring |
| Chain Lightning | `Damage` 12 + 3 × (Level − 1) | 1 | × 0.85 for every jump before this target |
| Dash Strike | `Damage` 18 + 8 × (Level − 1) | 1 | per enemy, once per dash |
| Magic orb (unchanged) | weapon `Damage` 10 with the full `Damage` stat formula | n/a | crit roll added |

The Shockwave and Chain Lightning intervals use the same rule as the orb's fire interval: the level's interval with the player's `AttackInterval` modifiers applied (*Attack Speed*, *Frenzy*), never below the attack's `MinIntervalSeconds`.

**Orbiting Blades.** Blades sit evenly on one ring around the player, turning at a steady rate. Each tick, each blade's move from where it was to where it is now is checked against each enemy on the ground plane (`FOrbitBladeMath::SweepTouches`), so a fast blade on a slow frame cannot step over a slime, and a Flyer overhead is cut like anything else. An enemy that has been cut cannot be cut again by any blade for `HitCooldownSeconds`. The ring is tight (160 cm) so that a slime pressed against the player is still in reach.

**Shockwave.** The timer runs start to start. When it is ready, and (by default) at least one enemy is inside the ring's full radius, a ring starts where the player stands and grows to full size in `ExpandSeconds`. Each enemy is hit once, at the moment the ring's edge reaches it, and is thrown straight away from the centre. The radius and damage are fixed when the ring starts. The ring stays where it started; it does not follow the player.

**Chain Lightning.** When ready it gathers the enemies it may hit and asks `FChainLightningMath::SelectChain` for the order: nearest to the player within `TargetRange`, then the nearest to the one just struck within `JumpRange` that has not been struck, up to the jump count. Positions are copied before any damage is dealt, so a bolt that kills its first target still jumps on from where it stood. With nothing in range the bolt is held and fires the moment something comes in.

**Dash Strike.** It does not change the dash. It listens to the dash's two events and, between them, checks the stretch the player moved each tick (plus the last stretch when the dash ends) for enemies within `StrikeHalfWidth` of the line. Each is hit once per dash and pushed sideways, to whichever side of the dash line it was on.

**Knockback.** `AEnemyBase::ApplyKnockback(LaunchVelocity)` is the one way a player attack pushes an enemy: `LaunchCharacter` with the velocity times `KnockbackScale` (1 for most, 0.4 for the Brute, 0 for the boss). It refuses dead and emerging enemies, and the Brute refuses while it is leaping. An enemy knocked off a wall it was climbing starts the climb again when it gets back.

**Reach in height.** Every distance in these attacks is on the ground plane. `UAutoAttackComponent::VerticalReach` (400 cm) is the separate limit on height difference: enough for a Flyer or a Brute at the top of its leap, not enough to reach up a cliff more than four steps high on Highlands.

**The level-up choice.** `UUpgradeComponent::RollOptions` is unchanged: up to three distinct upgrades that are not at their stack limit. What changed is the text. `ULevelUpWidget` asks `GetOfferTitle` and `GetOfferDescription`, which know how many of the upgrade the player holds: an attack reads "New: Orbiting Blades" with its description the first time and "Orbiting Blades II" with its level-up description after. The widget Blueprint still has only its three buttons and three text blocks.

**What a level change has to carry (for SCRUM-X5).** This feature keeps **no state of its own** that matters across a map reload. An attack's level, the crit chance and everything else it reads are stat modifiers on the player's `UStatsComponent`, and each of those modifiers was put there by `UUpgradeComponent`. So to restore a player on the next level: read `UUpgradeComponent::GetPickedUpgrades()` before leaving (Id and Stacks, in pick order), and on the new player call `UUpgradeComponent::GrantUpgrade(Id, Stacks)` for each. That puts back the stack counts, the pick order, every stat modifier, and through them every attack level and the crit chance; the HUD list refreshes from the same call. Do not also copy the stat modifiers themselves for upgrade stats, or they are applied twice. Timers, blade angle and hit cooldowns simply start again. The two switches (`bEnabled` on each attack, `bShowDamageNumbers`) are recording aids and reset to on.

## 5. Design decisions

| Decision | Why |
|---|---|
| An attack's level is a stat, not a field on the component | An upgrade stays "one stat modifier", `UUpgradeComponent` needs no knowledge of attacks, totems or timed buffs could grant a level later, and SCRUM-X5 restores everything by replaying upgrades. |
| `UStarterWeaponComponent` was left alone, not moved onto the new base | It is timer driven and has 24 tests. The base class gives the new attacks what they share; the orb shares only the damage path. |
| No base crit chance (0%), crits double | With any base chance, every existing test that counts orb damage would fail some of the time. The player's `CritChance` and `CritMultiplier` are ordinary base stats on the `Stats` component, so the developer can give a starting chance in the Blueprint. |
| Blades take half of the flat Damage bonus | A blade cuts several times a second per enemy; +3 on a 6-damage cut would make the *Damage* upgrade worth far more for blades than for the orb. Percent bonuses apply in full everywhere. |
| Chain Lightning, not a piercing lance | A lance is close to the orb with *Penetration*. Chain lightning picks its own targets, which no other attack does. |
| A held shockwave or bolt waits for a target | It is never wasted on an empty field, and the first enemies to arrive get the full hit. `bWaitForTarget` turns it off for the shockwave. |
| The shockwave ring stays where it started | It reads as something the player emitted, and the hit test has one fixed centre. |
| Knockback goes through one `AEnemyBase` function with a per-enemy scale | "Bosses resist" becomes one number on the boss, and the Brute's "not mid-leap" one override. |
| The dash strike listens to the dash instead of living inside it | `UDashComponent` and its tests are untouched; the strike is a separate, lockable attack like the others. |
| Damage numbers are pooled actors with a text component, owned by a component on the player | No new asset, and the colours, sizes and switch sit in the player's Details panel. |
| No hit flash on enemies | Each enemy builds its own placeholder material; a shared flash was not "trivial and safe". The numbers and the knockback carry the feedback. |
| Four attacks, one crit upgrade | Scope: each attack has its pure rule, its component and its world tests. A crit-damage upgrade is one more pool entry when wanted. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
`StarterWeaponComponent`, `MagicOrbProjectile`, `AttackHitComponent`, `UpgradeTypes`, `UpgradeComponent`, `StatsComponent`, `GrantMoneyStatTypes`, `LevelUpWidget`, `GameplayHudWidget`, `DashComponent`, `EnemyBase`, and the API notes from SCRUM-X1 to X3. Findings that shaped the work: an upgrade is exactly one stat modifier; the orb's damage is applied in one place (`UAttackHitComponent`); the level-up widget prints the definition's name and description as they are.

### Step 2 – Pure logic first
`PlayerAttackMath` (orbit, shockwave, chain, dash sweep, cooldowns, timer, level scaling) and `FCombatDamageMath` (crit roll with the stream passed in, expected value, the damage formula).

### Step 3 – The shared damage path
`UCombatDamageSubsystem`, then `UAttackHitComponent` switched over to it so the orb crits too.

### Step 4 – The attack base and the knockback hook
`UAutoAttackComponent`; `AEnemyBase::ApplyKnockback` with the boss and Brute rules.

### Step 5 – The four attacks
Blades, shockwave, chain lightning, dash strike, each a short rule on top of the base.

### Step 6 – Upgrades, text, HUD
Six stats, five pool entries, `GrantUpgrade`, the offer title and description, the HUD line.

### Step 7 – Damage numbers, console commands, tests
`UDamageNumberComponent`; `CombatDebugCommands.cpp`; 48 tests.

## 6A. Designer / Developer Setup

**Nothing is required.** The player Blueprint inherits the five new components from the C++ class, and `WBP_LevelUp` is unchanged. (This is how Blueprint defaults work, but it has not been seen in the Editor: §10.)

**To tune an attack:** open the player Blueprint → **Components** → select **OrbitBlades**, **Shockwave**, **ChainLightning** or **DashStrike** → Details. The shared settings are under **Attack**; each attack has its own category.

**To start the run with an attack:** on that component, **Attack → Base Level** = 1.

**To give the player a starting crit chance:** player Blueprint → **Stats** component → **Stats → Base Stats** → `Crit Chance` (0.05 = 5%).

**To give an attack real art or sound (when the assets exist):** each attack component has a **Visual** sub-category with a mesh, a material and a colour, and where it makes sense an empty Niagara slot (`Pulse Effect`, `Strike Effect`), and an **Audio** sub-category with an empty sound slot (`Hit Sound`, `Pulse Sound`, `Strike Sound`). Every sound slot is empty, so the new attacks are silent until one is assigned.

**If the damage numbers look dark or shaded:** they use the engine's default text material. Make a simple unlit material for text and assign it to **DamageNumbers → Damage Numbers → Text Material**.

**If a long description is cut off on the level-up screen:** open `WBP_LevelUp`, select `Option1Text` … `Option3Text` and turn on **Auto Wrap Text**. The longest new description is "Every few seconds a ring bursts out from you, hurting enemies and shoving them back."

**To change what is offered:** player Blueprint → **UpgradeComponent** → **Upgrades → Available Upgrades**. Remove an entry to stop offering it; `Max Stacks` is the level cap for an attack.

## 7. Tunable values

**Shared – `UAutoAttackComponent`** (*Attack*): `bEnabled` true, `BaseLevel` 0, `LevelStat` (set per attack), `MaxLevel` 5 (Dash Strike 3), `DamageBonusShare` 1 (Blades 0.5), `VerticalReach` 400 cm.

**What each level gives** (defaults, before the player's Damage and Attack Speed bonuses):

| Level | Orbiting Blades | Shockwave | Chain Lightning | Dash Strike |
|---|---|---|---|---|
| 1 | 2 blades, 170°/s, 6 a cut | 420 cm, 14, every 4.0 s | 3 enemies, 12, every 2.5 s | 18 |
| 2 | 3 blades, 190°/s, 7.5 | 470 cm, 19, 3.6 s | 4 enemies, 15, 2.3 s | 26 |
| 3 | 4 blades, 210°/s, 9 | 520 cm, 24, 3.2 s | 5 enemies, 18, 2.1 s | 34 |
| 4 | 5 blades, 230°/s, 10.5 | 570 cm, 29, 2.8 s | 6 enemies, 21, 1.9 s | n/a |
| 5 | 6 blades, 250°/s, 12 | 620 cm, 34, 2.4 s | 7 enemies, 24, 1.7 s | n/a |

For reference: the orb does 10 a second, a slime has 30 health, a Flyer 8, a Brute 150.

**`UOrbitBladesComponent`** – *Orbit Blades:* `BaseBladeCount` 2, `BladesPerLevel` 1, `MaxBlades` 8, `OrbitRadius` 160 cm, `RotationSpeed` 170 °/s, `RotationSpeedPerLevel` 20, `BladeDamage` 6, `DamagePerLevel` 1.5, `BladeHitRadius` 60 cm, `HitCooldownSeconds` 0.5. *Visual:* `BladeMesh` (engine cube), `BladeMaterial` (engine emissive), `BladeColor` cyan (0.35, 1.6, 2.4), `BladeScale` (0.9, 0.12, 0.3), `BladeHeightOffset` −20 cm. *Audio:* `HitSound`.

**`UShockwaveComponent`** – *Shockwave:* `IntervalSeconds` 4, `IntervalPerLevel` −0.4, `MinIntervalSeconds` 1, `FirstPulseDelaySeconds` 0.5, `MaxRadius` 420 cm, `RadiusPerLevel` 50 cm, `ExpandSeconds` 0.35, `Damage` 14, `DamagePerLevel` 5, `KnockbackSpeed` 650 cm/s, `KnockbackUpSpeed` 250 cm/s, `bWaitForTarget` true. *Visual:* `RingMesh`, `RingMaterial`, `RingColor` orange (3.0, 1.4, 0.2), `RingSegments` 28, `RingThickness` 22 cm, `RingHeight` 14 cm, `RingDropBelowOwner` 75 cm, `PulseEffect`. *Audio:* `PulseSound`.

**`UChainLightningComponent`** – *Chain Lightning:* `IntervalSeconds` 2.5, `IntervalPerLevel` −0.2, `MinIntervalSeconds` 0.6, `FirstStrikeDelaySeconds` 0.5, `Damage` 12, `DamagePerLevel` 3, `DamageFalloffPerJump` 0.85, `TargetRange` 700 cm, `JumpRange` 380 cm, `BaseJumps` 2, `JumpsPerLevel` 1, `MaxJumps` 8. *Visual:* `BeamMesh`, `BeamMaterial`, `BeamColor` blue-white (2.5, 3.5, 6.0), `BeamThickness` 12 cm, `BeamSeconds` 0.2, `StrikeEffect`. *Audio:* `StrikeSound`.

**`UDashStrikeComponent`** – *Dash Strike:* `Damage` 18, `DamagePerLevel` 8, `StrikeHalfWidth` 110 cm, `KnockSideSpeed` 500 cm/s, `KnockUpSpeed` 220 cm/s. *Visual:* `StreakMesh`, `StreakMaterial`, `StreakColor` magenta (4.0, 0.4, 2.5), `StreakWidth` 60 cm, `StreakFadeSeconds` 0.2, `StreakDropBelowOwner` 70 cm, `StrikeEffect`. *Audio:* `StrikeSound`.

**`UDamageNumberComponent`** – *Damage Numbers:* `bShowDamageNumbers` true, `NormalColor` white, `CriticalColor` yellow (255, 210, 40), `NormalSize` 42 cm, `CriticalSize` 68 cm, `LifetimeSeconds` 0.7, `RiseDistance` 90 cm, `HorizontalJitter` 30 cm, `StartHeightOffset` 20 cm, `MaxActiveNumbers` 40, `MinDamageToShow` 0.5, `TextMaterial`, `TextFont`.

**Player stats** (`Stats` component, *Base Stats*): `Crit Chance` 0, `Crit Multiplier` 2.

**`AEnemyBase`** (new) – *Enemy → Combat:* `KnockbackScale` 1 (Brute 0.4, boss 0).

**Upgrades added to the pool** (`UUpgradeComponent::AvailableUpgrades`, 11 entries in total):

| Id | Name on screen | Effect per pick | Max |
|---|---|---|---|
| `OrbitBlades` | Orbiting Blades | +1 `OrbitBladesLevel` | 5 |
| `Shockwave` | Shockwave | +1 `ShockwaveLevel` | 5 |
| `ChainLightning` | Chain Lightning | +1 `ChainLightningLevel` | 5 |
| `DashStrike` | Dash Strike | +1 `DashStrikeLevel` | 3 |
| `CritChance` | Keen Edge | +0.1 `CritChance` (ten points) | 5 |

The six from before: `Damage`, `AttackSpeed`, `Penetration`, `ProjectileCount`, `MoveSpeed`, `QuickStep`.

**Console commands (not in shipping builds):**

| Command | Effect |
|---|---|
| `GrantMoney.GiveUpgrade <Id> [count=1]` | Gives the upgrade directly, with no level-up. With no arguments it lists every id with how many the player has. Ids are not case sensitive. |
| `GrantMoney.DamageNumbers <0\|1>` | Floating damage numbers off or on. |
| `GrantMoney.CritChance <0..1> [multiplier]` | Sets the player's base crit chance (and the multiplier). `1` makes every hit a crit. |
| `GrantMoney.StarterWeapon <0\|1>` | Only the orb off or on, so another attack can be filmed alone. |
| `GrantMoney.PlayerWeapon <0\|1>` | (SCRUM-X3, extended) every automatic attack off or on; levels and upgrades are kept. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read StarterWeaponComponent, MagicOrbProjectile, AttackHitComponent, UpgradeTypes, UpgradeComponent, StatsComponent, LevelUpWidget, the HUD's upgrade list, DashComponent and EnemyBase. Tell me exactly what an upgrade does when I pick it, where the orb's damage is actually applied, and what the level-up screen prints." |
| Plan | "I want more attacks than the one orb, offered through the level-up choice: the first pick unlocks an attack, later picks make it stronger. Orbiting blades, a shockwave ring that knocks enemies back, chain lightning that jumps between enemies, and a dash that damages what I dash through. Plus critical hits and floating damage numbers. No new assets, engine shapes only. Tell me what the attacks share, how an upgrade unlocks one without the upgrade component knowing about attacks, and which files you will add. Don't rewrite the starter weapon unless it is low risk." |
| Pure logic | "Write the rules as plain structs and static functions with no world access, like BossLunge and EnemyAttackMath: blade positions on a ring and a swept touch test, a per-enemy hit cooldown, the shockwave radius over time, chain target selection (nearest first, each jump to the nearest unstruck enemy in range, no repeats), the dash sweep and the sideways knock, and a crit roll that takes the random stream as a parameter. Test them with numbers." |
| Damage path | "Every player attack, the orb included, must go through one function that rolls the crit from the player's CritChance and CritMultiplier stats and then calls UGameplayStatics::ApplyDamage. The orb must do exactly the damage it does today when there is no crit chance. Make the roll repeatable in tests." |
| Attacks | "Build the four attacks on one abstract component that owns the level, the pause / run-over / dead checks, the damage formula and target gathering. They must never hit an emerging enemy, must hit Flyers overhead, must hurt the boss without knocking it back, and must hide their visuals when the run ends. Every number editable with units, with mesh, material, effect and sound slots." |
| Upgrades and text | "Add the attacks and a crit chance upgrade to the pool. The level-up screen should say 'New: Orbiting Blades' the first time and 'Orbiting Blades II' after, with a different description for a level-up, without touching WBP_LevelUp. The HUD list should show an attack by level. Check the offer still gives three distinct choices with eleven in the pool." |
| Feedback | "Floating damage numbers over the enemy for my hits only: white for a hit, bigger and yellow for a crit, pooled so a crowd does not spawn an actor per hit, with a switch." |
| Recording tools | "Console commands: give me an upgrade by id without levelling up (and list the ids), switch the damage numbers off, force every hit to crit, switch only the orb off so I can film one attack alone, and make GrantMoney.PlayerWeapon switch everything." |
| Verification | "Test each attack against real enemies in a ticking test world: slimes, a Flyer overhead, the boss. Test unlock, stack and cap through the real player character. Run every area you touched, then the whole suite. List what only I can check by playing, and tell me what a level change will have to carry." |

## 9. Common Mistakes

All of these happened during this work. No build failed and no test failed on its first run. That says the tests agree with the code, not that the feature is right: none of it has been played.

### 9.1 A base crit chance would have made existing tests fail at random
First idea: the player starts with 5% crit so the yellow numbers show from the start. Every Module 3 test that counts orb damage ("the hit took 10 off the slime") would then fail one run in twenty. The base is 0, the roll never touches the random stream at 0% or 100%, and the stream is seeded in every new test.

### 9.2 The Damage upgrade was worth too much on blades
Applying the orb's rule as it stands (base + flat bonus) would have turned a 6-damage cut into 9 with one *Damage* pick, on an attack that cuts several times a second. `DamageBonusShare` (0.5 for blades) is the fix; percent bonuses are untouched.

### 9.3 A frozen enemy refuses to be launched
The weapon tests freeze slimes with `DisableMovement()`. Reading the engine's `UCharacterMovementComponent::Launch`: a character with no movement mode ignores `LaunchCharacter`, so every knockback test would have reported "not knocked back" for the wrong reason. The new test scene freezes enemies by not ticking their movement component instead, which also leaves the pending launch readable.

### 9.4 Reading an enemy the test just killed
A killed enemy is destroyed at once, and the test world can collect it during a later tick. Tests that need to read a dead enemy (a Flyer killed by one shockwave) give it a `DeathCleanupDelay` first, so the body stays in the level.

### 9.5 The ring as one instanced mesh
The first shockwave ring was one `UInstancedStaticMeshComponent`. On review: the engine's emissive material is not necessarily flagged for instanced meshes, and outside the Editor a material used on a mesh type it is not flagged for falls back to the default grey. Not observed, reasoned from the engine rule. The ring is now 28 ordinary mesh components sharing one material instance, made once and reused.

### 9.6 Blades that circled outside the fight
The first default was a 230 cm ring. Worked out on paper: a slime stops 80 cm from the player, so the whole crowd pressed against the player would have stood inside the ring, never touched. A first fix (180 cm) assumed slimes stop 100 cm away and was still too wide; checking `SlimeEnemy.cpp` gave the real 80. The ring is now 160 cm with a 60 cm blade reach, and a test checks that a slime at its stop distance is in reach, reading the slime's real numbers.

### 9.7 Resizing text every frame
The first damage number changed the text's world size every tick for its pop-and-shrink, which rebuilds the text mesh each time. It now sets the size once and scales the actor.

### 9.8 A bulk edit that swapped two test macros
`TestEqual` does not compare arrays, so the chain tests were switched to `TestTrue(A == B)` with a find-and-replace. The pattern matched across statements and swapped the macro on four unrelated lines. Caught by reading the result before building.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Weapons` (after the code, before the new tests) | 24 of 24: the orb is unaffected |
| `--filter GrantMoney.Combat` (with the new tests) | 53 of 53 |
| `--filter GrantMoney.Weapons` | 47 of 47 |
| `--filter GrantMoney.Progression` | 16 of 16 |
| `--filter GrantMoney.UI` | 13 of 13 |
| `--filter GrantMoney.Enemies` | 30 of 30 |
| `python scripts/run_tests.py` (whole suite, again after the last source change) | **326 of 326**: Audio 4, Boss 25, Combat 53, Effects 12, Enemies 30, Environment 3, Levels 2, Map 4, Movement 17, Pickups 29, Progression 16, Rewards 22, Run 32, Terrain 17, UI 13, Weapons 47 |

New tests (48):

| Area | Tests |
|---|---|
| `Combat.PlayerAttackMath` | `LevelScaling`, `IntervalTimer`, `HitCooldowns`, `Geometry`, `OrbitPositions`, `OrbitSweepTouches`, `ShockwaveRadiusOverTime`, `ShockwaveRingSegments`, `ChainSelection`, `DashSweepSelection`, `DashSideKnock` |
| `Combat.CombatDamage` | `CritRollSeeded`, `ExpectedValue`, `AttackDamageFormula`, `DealDamageRollsAppliesAndReports`, `DamageBonusesFromStats`, `OrbHitsUseTheSharedCritRoll` |
| `Combat.DamageNumbers` | `TextAndMotionRules`, `ShowsTheOwnersHitsAndMarksCrits`, `ToggleAndPoolLimit` |
| `Weapons.AutoAttack` | `LevelComesFromTheLevelStat`, `StopsWhenPausedDisabledDeadOrRunOver`, `StopsWhenTheOwnerDies`, `DamageAndIntervalUseTheOwnersStats`, `GathersOnlyEnemiesThatCanBeHit`, `PlaceholderVisualsAreSafeAndCleanedUp`, `PlayerUnlocksAttacksThroughUpgrades` |
| `Weapons.OrbitBlades` | `DefaultsAndLevelScaling`, `CutsEnemiesItTouchesOncePerCooldown`, `CutsFlyersOverheadAndTheBoss`, `LockedDoesNothingAndDisablingHidesTheBlades` |
| `Weapons.Shockwave` | `DefaultsAndLevelScaling`, `HitsEachEnemyOnceAsTheRingArrives`, `KnocksEnemiesAwayButNotTheBoss`, `FiresOnItsTimerAndWaitsForATarget`, `StopsWhenTheRunEndsOrThePlayerDies` |
| `Weapons.ChainLightning` | `DefaultsAndLevelScaling`, `StrikesNearestThenJumpsWithoutRepeats`, `FiresOnItsTimerAndHoldsWithNothingInRange`, `StrikesFlyersAndTheBossAndCanCrit` |
| `Weapons.DashStrike` | `DefaultsAndLevelScaling`, `HitsEnemiesOnThePathOnceAndKnocksThemAside`, `DoesNothingUntilUnlockedAndListensToTheDash` |
| `Progression.UpgradeComponent` | `GrantUpgradeAppliesPicksWithoutAChoice`, `AttacksReadAsNewThenByLevel`, `LargerPoolStillOffersThreeDistinctAndSkipsMaxed` |
| `UI.RunHudFormat` | `AttackUpgradesReadByLevel` |
| `Enemies.BruteEnemy` | `PlayerKnockbackIsReducedAndRefusedMidLeap` |

What the world tests use: real `ASlimeEnemy`, `AFlyerEnemy` and `ABossSlimeEnemy`, frozen in place, damaged through the real `ApplyDamage` path and read back from their `UHealthComponent`. The attacker is a plain character with a `UStatsComponent` standing in for the player, moved by hand. The dash strike is driven by firing `UDashComponent`'s events by hand, not by a real dash. One test (`PlayerUnlocksAttacksThroughUpgrades`) uses the real `AGrantMoneyPlayerCharacter`. Knockback is checked as the launch the enemy was handed, not as distance travelled: **no test has watched an enemy fly**.

### Pending: not verified in the Editor

None of the following has been observed:

- What any attack looks like: whether the blades read as blades, the ring as a ring, the beams as lightning, the streak as a strike; the glow of the emissive tints; sizes and heights against the real player model and on Highlands' slopes.
- Whether the visuals draw at all in a packaged build (they are made at runtime from engine meshes and an engine material).
- Damage numbers: readable size and colour from the game camera, facing the camera, whether the default text material looks lit or dark, clutter in a crowd.
- Knockback in motion: how far enemies really fly, whether a shoved slime ever leaves the map over the boundary wall or sticks on a prop, how a Flyer recovers, enemies knocked off a cliff on Highlands.
- A real dash through a real crowd: whether the dash is stopped by enemies before it passes them, and whether the strike reads.
- The level-up screen with the new text: "New: …", the roman numerals, and whether the longer descriptions fit the three text blocks in `WBP_LevelUp`.
- The HUD upgrade list with attacks in it.
- Balance: whether a default run is now too easy, how often an attack is offered with 11 in the pool, how the attacks do against the boss.
- Frame rate with every attack at level 5 in a full crowd.
- Enemy hit sounds when blades cut a whole crowd at once.
- Every console command as typed.
- The player Blueprint showing the five new components.
- Restart: that the attacks and their visuals are gone after pressing Restart.

**Developer check (yes/no):**

1. With no upgrades, is combat exactly as before (orb only, nothing circling)?
2. Does `GrantMoney.GiveUpgrade OrbitBlades` put two blades circling you that damage slimes they touch?
3. Do the blades cut a Flyer passing overhead, and slimes pressed right against you?
4. Does `GrantMoney.GiveUpgrade Shockwave` give a ring that bursts out when enemies are near, damages them and throws them back?
5. Does `GrantMoney.GiveUpgrade ChainLightning` strike the nearest enemy and jump to others, with visible beams?
6. After `GrantMoney.GiveUpgrade DashStrike`, does dashing through slimes damage them and knock them aside, with a streak along the path?
7. Does the boss take damage from the new attacks without being pushed around?
8. Do white damage numbers appear over enemies you hit, and do they face the camera?
9. After `GrantMoney.CritChance 1`, are the numbers bigger, yellow and doubled?
10. Does `GrantMoney.DamageNumbers 0` remove them?
11. Does a level-up offer a new attack as "New: …", and offer it again later as "… II"?
12. Does the HUD upgrade list show the attack, with its level once it is above 1?
13. Do all attacks stop on the pause menu, on the level-up screen and on Game Over?
14. After Restart, are the attacks gone until you unlock them again?
15. Is a default run still a challenge?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- All four attacks are silent: every sound slot is empty.
- The visuals are engine cubes. There is no hit flash on enemies and no impact effect.
- Hits are tested on the ground plane with a height limit, not against the enemy's body: a blade "touches" a Flyer 170 cm above it.
- The blades, the ring and the bolt ignore walls and props. Lightning jumps through a wall.
- The shockwave ring is flat: on Highlands it can cut into a slope or hang over an edge.
- `VerticalReach` is measured from the player, including for lightning jumps.
- An attack's hit cooldowns, timers and blade angle are not carried across a level change (they restart).
- The pool has no prerequisites: *Keen Edge* and attack level-ups are offered on the same footing as everything else, and with 11 entries any one upgrade is in about 27% of choices.
- Crit chance has no base value, so there are no yellow numbers until *Keen Edge* is picked.
- A knocked-back enemy uses ordinary character physics: it can be pushed off a ledge or into the boundary wall.
- Upgrades cannot be taken away once given; the recording steps restart Play instead.
- The starter weapon is not a `UAutoAttackComponent`; `GrantMoney.PlayerWeapon` and `GrantMoney.StarterWeapon` switch it off through its target range, as before.

## 12. Extension Ideas

- More attacks on the same base: a ground hazard trail, a boomerang, a turret.
- A crit damage upgrade (`CritMultiplier` already exists as a stat).
- Attack evolutions at max level (blades that also knock back, lightning that forks).
- Niagara and sound for each attack through the existing slots; a hit flash once enemies have real materials.
- Totem buffs that grant a temporary attack level (a level is just a stat modifier).
- Per-attack rows in the HUD with a cooldown bar.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the weapon, orb, hit component, upgrade, stats, level-up widget, HUD, dash and enemy code. Noted that an upgrade is exactly one stat modifier and that the orb's damage is applied in one place. | The developer asked for more attacks and more satisfying combat, offered through upgrades. |
| 2 | Chose "an attack's level is a stat" so upgrades stay plain data, and left the starter weapon off the new base. | Design choices recorded in §5. |
| 3 | Wrote the pure rules and the shared damage path; switched the orb's hit component to it. Built and ran the 24 existing weapon tests before writing anything else: 24 of 24. | None needed. |
| 4 | Wrote the attack base, the knockback hook on `AEnemyBase`, and the four attacks. | None needed. |
| 5 | Added the stats, the five upgrades, `GrantUpgrade`, the offer text and the HUD line. | None needed. |
| 6 | Wrote the damage numbers and the console commands. | None needed. |
| 7 | Wrote 48 tests; changed how test enemies are frozen (§9.3) and kept (§9.4) before the first run. First run of each area passed. | None needed. |
| 8 | Reviewed the behaviour on paper and changed three things no test had asked about: the instanced ring (§9.5), the blade ring's size, twice (§9.6), the text resize (§9.7). | None needed. |
| 9 | Ran the whole suite after each of those changes; the last run: 326 of 326. | Play checks left to the developer (§10 Pending). |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint2\SCRUM-X4\` (outside the repository). Record what actually happens.

**Setup for the gameplay shots (off camera):**
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- Clean arena: `GrantMoney.SpawnerEnabled 0`, then `GrantMoney.ClearEnemies`.
- `GrantMoney.PlayerHealth 100000` so nothing ends the take.
- `GrantMoney.StarterWeapon 0` for clips 04 to 07, so only the attack being shown does damage. `GrantMoney.StarterWeapon 1` afterwards.
- `GrantMoney.GiveUpgrade <Id> [count]` gives an attack: `OrbitBlades`, `Shockwave`, `ChainLightning`, `DashStrike`, `CritChance`. `GrantMoney.GiveUpgrade` alone lists them in the Output Log.
- Upgrades cannot be taken away: **stop and press Play again** before each of clips 04 to 10 so it starts with no attacks, then repeat the setup lines.
- `GrantMoney.SpawnEnemy <Slime|Brute|Flyer|Spitter|Archer> [count] [distance]` puts enemies in. `GrantMoney.ClearEnemies` between takes.
- `slomo 0.4` helps for the lightning beams and the dash; `slomo 1` afterwards.
- Don't use `GrantMoney.GiveXp` except in shots 10a to 10 (level-ups pause the game and cover the screen).
- To select the player during Play: **F8**, click the player in the Outliner; **F8** again to return.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | The **Plan** prompt from §8 in the AI chat. |
| `01b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | The AI's reply saying what the attacks share (the abstract component, the level stat, the one damage path) and the files it will add, if you have it. |
| `02a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/CombatDamageSubsystem.cpp`, `UCombatDamageSubsystem::DealDamage`: from the crit roll through `UGameplayStatics::ApplyDamage` to the `OnDamageDealt` broadcast. |
| `02b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/AutoAttackComponent.cpp`: `RefreshLevel` (the level read from the stat) and `IsAttackBlocked`. |
| `02c-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/OrbitBladesComponent.cpp`, `TickAttack`: the loop over targets and blades, from the cooldown check to `DealDamageTo`. |
| `02d-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/ShockwaveComponent.cpp`, `HitEnemiesInside`: `HasReached`, the knockback, then the damage. |
| `02e-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/PlayerAttackMath.cpp`, `FChainLightningMath::SelectChain`. |
| `02f-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/DashStrikeComponent.cpp`, `SweepToCurrentLocation`. |
| `02g-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `Private/UpgradeComponent.cpp`: `MakeAttackUpgrade` and `MakeOrbitBladesUpgrade` (an attack upgrade is "+1 to a level stat"). |
| `03a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | During Play, **F8**, select the player, click **OrbitBlades** in the component list: Details, **Attack** and **Orbit Blades** categories (Base Level 0, Max Level 5, Damage Bonus Share 0.5, Orbit Radius 160, Rotation Speed 170, Blade Damage 6, Blade Hit Radius 60, Hit Cooldown 0.5). |
| `03b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **Shockwave** component: **Shockwave** category (Interval 4, Max Radius 420, Expand Seconds 0.35, Damage 14, Knockback Speed 650, Wait For Target). |
| `03c-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **ChainLightning** component: **Chain Lightning** category (Interval 2.5, Damage 12, Falloff 0.85, Target Range 700, Jump Range 380, Base Jumps 2). |
| `03d-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **DashStrike** component: **Dash Strike** category (Damage 18, Strike Half Width 110, Knock Side Speed 500). |
| `03e-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **DamageNumbers** component: **Damage Numbers** category (Show Damage Numbers, the two colours, the two sizes, Lifetime, Max Active Numbers). |
| `03f-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **UpgradeComponent**: **Upgrades → Available Upgrades** with the `OrbitBlades` entry expanded (Stat = Orbiting Blades Level, Magnitude 1, Max Stacks 5, Is Attack ticked, Stack Description). |
| `03g-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | Same selection, **Stats** component: **Base Stats** showing `Crit Chance` 0 and `Crit Multiplier` 2. |
| `04-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Orbiting Blades. Orb off. `GrantMoney.GiveUpgrade OrbitBlades`: two blades circle. `GrantMoney.SpawnEnemy Slime 8 700`: slimes are cut as they come in and while they press against you, numbers pop. Then `GrantMoney.GiveUpgrade OrbitBlades 2` (four blades, faster) and `GrantMoney.SpawnEnemy Flyer 4 1200`: the flyers are cut overhead. |
| `05-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Shockwave. Orb off. `GrantMoney.GiveUpgrade Shockwave`, stand in the open for a few seconds (no ring: nothing in reach). `GrantMoney.SpawnEnemy Slime 8 700`: the ring bursts as they arrive and throws them back, twice. Then `GrantMoney.SpawnEnemy Brute 1 500` (thrown much less), then `GrantMoney.GiveUpgrade Shockwave 4` (wider, more often). |
| `06-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Chain Lightning. Orb off, `slomo 0.4`. `GrantMoney.GiveUpgrade ChainLightning`, `GrantMoney.SpawnEnemy Slime 6 500`: the bolt strikes the nearest and jumps to two more, the numbers get smaller down the chain. Then `GrantMoney.GiveUpgrade ChainLightning 4` and `GrantMoney.SpawnEnemy Slime 10 500`: up to seven struck per bolt. |
| `07-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Dash Strike. Orb off. `GrantMoney.SpawnEnemy Slime 8 500`, dash through the group (nothing happens to them). `GrantMoney.GiveUpgrade DashStrike`, dash through again: the streak, the numbers, slimes knocked to both sides. Then `GrantMoney.GiveUpgrade DashStrike 2` and one more dash (the survivors die). `slomo 0.4` for one of the dashes. |
| `08-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Crits and numbers. Orb on. `GrantMoney.SpawnEnemy Brute 2 700`: white 10s from the orb. `GrantMoney.CritChance 1`: every number is yellow, bigger and reads 20!. `GrantMoney.CritChance 0`, then `GrantMoney.GiveUpgrade CritChance 3`: a mix of white and yellow. `GrantMoney.DamageNumbers 0` (none), `GrantMoney.DamageNumbers 1` (back). |
| `09-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | The boss. Leave the spawner on for this one. Give `OrbitBlades 3`, `Shockwave 3`, `ChainLightning 3`, `DashStrike`. `GrantMoney.BossHealth 3000`, then `GrantMoney.SkipToBoss`. Fight it: the boss bar drops from blades, rings, bolts and a dash through it, and the boss is never thrown, while `GrantMoney.SpawnEnemy Slime 6 500` beside it are. |
| `10a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | `GrantMoney.GiveXp 50` (repeat until one appears): the level-up choice with an option reading **New: …** (any of the four attacks) and its description. |
| `10b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` | After picking it, `GrantMoney.GiveXp 50` until the same attack is offered again: the option now reads **… II** with the level-up description. |
| `10-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | In the same session as 10a and 10b: from the first choice, click the **New:** option, the game resumes and the attack starts at once; hold on the HUD upgrade list showing it. Level up until its **II** is offered and pick it: the HUD row gains the **II** and the attack is visibly stronger. |
| `11-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Live tuning. Clean arena, give `OrbitBlades` and `Shockwave`, `GrantMoney.SpawnEnemy Slime 6 700`. **F8**, select the player, **OrbitBlades**: set **Orbit Radius** 320 and **Rotation Speed** 500; **Shockwave**: set **Max Radius** 900 and **Interval Seconds** 1.2. **F8** back: a wide fast ring of blades and a huge frequent shockwave. |
| `12-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` | Everything at once. `GrantMoney.PlayerHealth 100000`, give all four attacks at max (`OrbitBlades 5`, `Shockwave 5`, `ChainLightning 5`, `DashStrike 3`) and `CritChance 3`, then `GrantMoney.SpawnerTime 170` with the spawner on. Fight the full roster for 20 to 30 seconds. Then `GrantMoney.PlayerWeapon 0` (every attack stops, blades vanish, the crowd closes in) and `GrantMoney.PlayerWeapon 1` (everything resumes). |
