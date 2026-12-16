# SCRUM-32 – Starter Weapon: Auto-Targeting Magic Orb

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 1. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-32 | [SCRUM-11](https://sneakymorgan.atlassian.net/browse/SCRUM-11) | Create the modular automatic weapon system and magic-orb weapon |

**Source:** SCRUM-32-StartingDocument.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Module 3 Sprint 1 – Starting Document (for a future AI recording this task)

This is the hand-off for whoever records and writes up SCRUM-32 later. It says what was built, in what order, what was **actually** verified, and exactly what to record. Same idea as `GMS-127-128-StartingDocument.md` and `SCRUM-33-ScriptDocumentation.md` in this folder, but shorter.

**Status: implemented, compiled, unit-tested and exercised in the real game headless. NOT yet played by a person in the Editor window.** No media has been captured. Nothing is committed or pushed.

| Evidence kind | Meaning |
|---|---|
| Compiled | `GrantMoneyEditor Win64 Development` built with `Result: Succeeded`. |
| Automation test | `python scripts/run_tests.py` ran the `GrantMoney.*` tests in a synthetic world. |
| Headless real-game run | The real `PlayGame1` level, real game mode and real player, run with `-game -nullrhi` and a temporary script. No window, no person. The script was **deleted**, so it cannot be rerun and left no file. Only the AI's chat transcript records its output. |
| Person in the Editor | Someone pressed Play and watched. **Not done yet.** Every "Expected" in the capture list below is a prediction until this is done. |

---

## Jira ticket (verbatim prompt)

```text
Implement SCRUM-32 in Grant Money Survivor. Give the player a starter weapon that automatically targets the nearest living slime within range and fires a magic orb at it. Targeting should work in any direction, regardless of where the player or camera is facing.

Inspect the repository first. Find the active player class, the slime class, the existing enemy health and damage APIs, and any death or despawn handling. Reuse those systems and follow the project’s Unreal C++ conventions.

1. Give the player the starter weapon when a run begins. On each firing interval, select the nearest living slime within a configurable range. If none is in range, skip the shot and check again on the next interval. The player should never need to press an attack button or turn toward the slime.
2. Use Unreal’s basic sphere mesh for the orb. Aim toward the selected slime’s collision center at the moment of firing, then let the orb travel in a straight line. Expose damage, fire interval, targeting range, and projectile speed as editable defaults. Give each projectile a finite lifetime and have it ignore the player who fired it.
3. Apply damage through the existing enemy health system when the orb hits a living slime, then remove the orb. Apply damage at most once per projectile. The slime actually hit takes the damage, even if it was a different slime from the one originally targeted.
4. Keep death handling in the enemy’s existing death flow. When health reaches zero, run death handling once and despawn the slime. Capture its world transform before removal so a later drop system can spawn items where it died. Leave item drops for a future ticket.
5. Keep firing and target selection in the weapon so future weapons can use different targeting rules. Clean up the firing timer when the weapon or player is removed.

Verify in Play In Editor that the weapon targets a slime behind the player, picks the closer of two living slimes, skips firing when both are out of range, and picks a new target after the first dies. Confirm that a nonlethal hit reduces health, a lethal hit despawns the slime once, and a missed orb expires.

Summarize the files changed, any editor setup required, the default weapon settings, where drops can hook into the death flow, and which checks you actually ran.
```

Not done on purpose: item drops, weapon upgrades, a second weapon, UI, player death.

---

## What already existed (reused, not rebuilt)

All from SCRUM-33 (`80cd97d`), read from source:

| System | Used for |
|---|---|
| `AEnemyBase` / `ASlimeEnemy` | The things shot. The weapon targets `AEnemyBase`, so slimes qualify and future enemies come free. |
| `UHealthComponent` | Health, `IsDead()`, and the `OnDeath` event. Takes damage from Unreal's `ApplyDamage`. |
| `UAttackHitComponent` | The orb's hit rules: once per target, never the shooter, only living things with health. Its header comment (`AttackHitComponent.h` 44–51) literally describes how to hook a projectile to it. |
| `AEnemyBase::HandleDeath` + `UCombatEventsSubsystem::OnEnemyKilled` | The one death flow. Not duplicated. |
| `AGrantMoneyPlayerCharacter` | Active player class. Spawned by `AGrantMoneyGameMode`, possessed by `AMapCameraPlayerController`. Spawn point in `PlayGame1`: **X=3200 Y=3100**, facing +X (from the game mode's log line and the headless run). |
| `scripts/run_tests.py`, `CLAUDE.md` Testing Rules | Every new logic `.cpp` needs a `<ClassName>Tests.cpp`. A Stop hook enforces it. |

---

## Design decisions

| Decision | Why |
|---|---|
| Weapon is a component (`UStarterWeaponComponent`) on the player, driven by a **timer**, not Tick | Nothing needs a per-frame update. Timer is cleared in `EndPlay`, which runs when the weapon or the player is removed. |
| `SelectTarget` and `FireAt` are `virtual` | Brief item 5: a future weapon overrides targeting or firing without touching the rest. |
| Range = **ground-plane** distance, owner centre to enemy centre | A raised slime is not "farther". Camera and player facing are never read, so direction never matters. |
| "Living" = health component exists, not dead, not being destroyed | A slime that is dead but waiting out `DeathCleanupDelay` must not be chosen. |
| Aim point = `GetActorBounds(true, …)` centre | The collision centre of the capsule, not the feet or origin. Computed once, at firing. |
| Orb = new actor `AMagicOrbProjectile` with `UProjectileMovementComponent` (no gravity, no bounce, no homing) | Straight line from the aim point. |
| Orb overlaps **Pawn only** and ignores everything else | Walls and ground do not stop it. It only needs to meet slimes. |
| Hit rules come from `UAttackHitComponent` with penetration 0 | Reuse. One hit per target, never the shooter (via Owner/Instigator), then `OnHitsExhausted` destroys the orb. |
| Orb damage is applied by `UGameplayStatics::ApplyDamage` (inside `UAttackHitComponent`) | "Through the existing enemy health system." The orb never touches `UHealthComponent` directly. |
| Orb lifetime via `SetLifeSpan` | A missed orb removes itself. |
| Death transform: `AEnemyBase::DeathTransform`, set as the first line of `HandleDeath`, read with `GetDeathTransform()` | Captured before the enemy stops or is destroyed, and readable inside `OnEnemyKilled`. |
| Damage comes from the weapon's `Damage` property, **not** the player's `Damage` stat | Brief says "editable defaults". Wiring it to `UStatsComponent` is a later upgrade ticket. |

### Default weapon settings

On the player's **StarterWeapon** component. All read when a shot fires, so they can be changed during Play.

| Setting | Default |
|---|---|
| Damage | 10 (a slime has 30 health: 3 hits) |
| Fire Interval | 1.0 s |
| Target Range | 800 cm |
| Projectile Speed | 1000 cm/s |
| Projectile Lifetime | 2.0 s (so an unblocked orb reaches 2000 cm) |

---

## Files

| File | Change |
|---|---|
| `Game/Source/GrantMoney/Public/StarterWeaponComponent.h` + `Private/StarterWeaponComponent.cpp` | **New.** The weapon. |
| `Game/Source/GrantMoney/Public/MagicOrbProjectile.h` + `Private/MagicOrbProjectile.cpp` | **New.** The orb. |
| `Game/Source/GrantMoney/Public/GrantMoneyPlayerCharacter.h` / `Private/…Character.cpp` | Adds the `StarterWeapon` subobject and `GetStarterWeapon()`. |
| `Game/Source/GrantMoney/Public/EnemyBase.h` / `Private/EnemyBase.cpp` | Adds `DeathTransform` and `GetDeathTransform()`. Death behaviour unchanged otherwise. |
| `Private/StarterWeaponComponentTests.cpp`, `Private/MagicOrbProjectileTests.cpp`, `Private/Tests/WeaponTestScene.h` | **New.** 15 tests plus a shared test scene (a header, so no extra `.cpp`). |
| `Private/EnemyBaseTests.cpp`, `Private/Tests/CombatTestListener.h` | One new test (`DeathTransform`), one new helper field. |

No Editor setup, no new assets, no config, no `Build.cs` change. The weapon is native, so it exists on the player and on any Blueprint subclass of it.

### Where drops hook in later

```text
UCombatEventsSubsystem::OnEnemyKilled(Enemy, Killer)   // fires before the enemy is destroyed
    └─ Enemy->GetDeathTransform()                       // spawn items here
```

---

## What was done, in order (for a future AI)

1. Created branch `SCRUM-32-starter-weapon` from `main`. Two uncommitted files came along: `PlayGame1.umap` and `GMS-127-128-StartingDocument.md` (see "Source control state").
2. Read `CLAUDE.md` (the Testing Rules are mandatory), the player, slime, health, hit-rule, stats and combat-event code, `EnemyBaseTests.cpp`, `AttackHitComponentTests.cpp` and `CombatTestListener.h`.
3. Checked engine source for one fact the tests depend on: `APawn::ShouldTakeDamage` refuses damage in a world with no game mode (`Pawn.cpp` ~567), and `FTestWorldWrapper::BeginPlayInTestWorld` creates one when the world has a game instance. This is why the weapon tests can damage slimes through `ApplyDamage` and the SCRUM-33 enemy tests damage the health component directly.
4. Wrote the orb, then the weapon, then the player and `EnemyBase` edits, then the tests.
5. Ran `python scripts/run_tests.py`. First run: one compile error (a test used `UAttackHitComponent` without including its header). Fixed. Second run: **40/40 passed** (24 existing + 16 new).
6. **Mutation check.** Broke three behaviours on purpose (orb ignores overlaps; dead enemies count as living; range ignored). 10 of 15 weapon tests failed, as they should. All three were reverted and a search for the markers found nothing.
7. **Headless real-game run.** Built a temporary console command that waited for the real player in `PlayGame1`, froze staged slimes, and checked each scenario from the ticket. First run: 8 pass / 3 fail. All three fails were the test script, not the game: the level already had 5 placed slimes firing at once, and orbs left over from the previous stage were counted in the next. After fixing the script: **11/11**. Script and log deleted.
8. Final run of the full suite on the final code: 40/40. Reviewed the diff.

### Mistakes and surprises worth showing in the video

- A missing `#include` in a test was the only build failure.
- The first real-game run "failed" three checks. The cause was the level's five pre-placed slimes and leftover orbs, not the weapon. Lesson: a failing check can be the checker.
- The mutation check proves the tests can fail. Without it, "40/40" says little.
- `PlayGame1.umap` was rewritten at 12:33 AM during the session. The AI did not save it (no Unreal process was running afterwards, and the AI's runs used different log files), but could not prove who did. Treat the map as unreviewed.

### Evidence from the headless real-game run (chat transcript only)

| Check | Result |
|---|---|
| Player possessed, owns weapon, settings 10 / 1.0 / 800 / 1000 / 2.0 | pass |
| No slimes in the level: nothing fires | pass |
| Slime directly behind the player (player facing +X) is hit: health 20 | pass |
| Closer of two is hit (20), farther untouched (30) | pass |
| Both beyond 800 cm for 3.5 s: no orb, no damage | pass |
| Near slime (10 health) dies and despawns; far slime becomes the target and is hit | pass |
| Missed orb did no damage and expired after 2.00 s | pass |

---

## Verification still owed (a person in the Editor)

Do these while recording. They are the capture list below. Write down what you actually see; do not copy "Expected".

| # | Action | Expected |
|---|---|---|
| V1 | Play, press nothing, slime within 8 m | Orbs fire by themselves, about one per second. |
| V2 | Slime behind the player | Orb flies backward and hits it. Player never turns. |
| V3 | Two slimes, one near, one far | Near one is shot until it dies, then the far one. |
| V4 | Both beyond 8 m | No orbs, no `StarterWeapon:` log lines. |
| V5 | First slime dies | Next shot goes to a new target. |
| V6 | Non-lethal hit | Slime's CurrentHealth drops by 10 (30 → 20). |
| V7 | Lethal hit | Slime disappears once. One `died` log line. |
| V8 | Missed orb | Orb vanishes mid-air after its lifetime. Nothing is hurt. |

---

## Staging for recordings (read first)

1. **The level currently has 5 slimes** placed in the working-tree `PlayGame1.umap`, and they chase and hurt the player (SCRUM-33). For controlled shots, delete or move them in the Editor and **do not save the map**. Plan to `git restore Game/Content/Maps/PlayGame1.umap` afterwards, after closing the Editor.
2. **Hold staged slimes still:** select each placed slime, Details → set **Move Speed = 0**. Then they should stay where you put them and cannot hurt you. *(Not tried: the headless run froze slimes in code instead. If a slime still creeps, set its Details → Character Movement → Max Walk Speed to 0 as well, or just keep the player moving away.)*
3. **Where to place them.** The player spawns at X=3200 Y=3100 and faces +X. Ground-level slime Z is about 32. Confirm the spawn from the Output Log line `GrantMoneyGameMode: safe start on level 1 at cell … X=… Y=…` before relying on these numbers. Set them in Details → Transform → Location:

| Scene | Slime A | Slime B |
|---|---|---|
| Behind the player | 2800, 3100, 32 | – |
| Nearest of two | 3200, 3400, 32 (300 cm right) | 3200, 2500, 32 (600 cm left) |
| Out of range | 4200, 3100, 32 (1000 cm ahead) | 3200, 1600, 32 (1500 cm left) |

4. **Make the orb easier to see.** It is a 20 cm grey sphere moving at 1000 cm/s. Use the console command `slomo 0.3` (and `slomo 1` to restore), and zoom the camera in with the mouse wheel.
5. **Console and logs.** `show collision` toggles capsules. In **Window → Output Log**, filter on `StarterWeapon` to see `fired an orb at SlimeEnemy_N`, and on `HealthComponent` to see `SlimeEnemy_N died (damage causer: MagicOrbProjectile_N)`.
6. **Reading health live.** In Play press **F8** to eject, click the slime in the **World Outliner**, then in Details open its **Health** component and read **Current Health** (a read-only field).
7. **Editing weapon values live.** Same way, select `GrantMoneyPlayerCharacter_0` in the Outliner, find the **StarterWeapon** component, category **Weapon**.

---

## Media to record

Folder: `Media/SCRUM32/` in the shared media folder, outside Git. Keep file names exactly as below so captured media still match. Keep failures. Nothing below has been captured yet. Record what you actually see; the "Viewer should see" lines are predictions until you watch them.

**Clean arena for the Play shots (use this instead of the older staging steps above; today's build has a spawner, Game Over and level-ups that the original document predates):**
1. Press **Play** in `PlayGame1`. Press **`** (backtick) and run `GrantMoney.PlayerHealth 100000` so slimes cannot end the run.
2. Press **F8** to eject. In the **Outliner** search box type `Spawner`, select the enemy spawner and in **Details → Difficulty** set **Max Active Enemies At Start = 0** and **Max Active Enemies At End = 0**. No more slimes will spawn.
3. In the console run `GrantMoney.DamageEnemies 1000` to clear the slimes already out.
4. To stage a slime: while ejected, drag **BP_SlimeEnemy** (`Content/Characters/Slime`) from the Content Browser into the viewport. In its **Details → Enemy|Movement** set **Move Speed = 0** so it stays put and cannot touch you. To place it at an exact distance, select the player and read **Transform → Location**, then type the slime's Location as an offset from it (400 = 4 m).
5. Press **F8** to return to the player. Everything resets when you stop Play; nothing needs saving.
6. Make the 20 cm orb easier to see: `slomo 0.3` (`slomo 1` to restore) and zoom in with the mouse wheel. Keep **Window → Output Log** open beside the viewport.
7. Killed slimes drop XP; if a level-up screen appears, pick any upgrade and carry on, or retake. Some upgrades change the weapon, so restart Play before a shot that depends on the default numbers.

### A. What we asked for and what was reused

### `01-branch-created.png` — Screenshot (replaced)
**Say:** "Here's the ticket I gave the AI, word for word."
**Show:** The AI chat with the **Jira ticket (verbatim prompt)** from the top of this document pasted in. Zoom so the five numbered items and the "Verify in Play In Editor" paragraph are readable. Highlight "regardless of where the player or camera is facing".
**Note:** this file name used to be a terminal screenshot of the branch name; it now holds the prompt.

### `02-existing-systems-reused.png` — Screenshot
**Say:** "SCRUM-33 already gave us health, damage and a death event, and a hit-rule component written with this projectile in mind."
**Show:** In the IDE open `Game/Source/GrantMoney/Public/AttackHitComponent.h` and frame the class comment that explains how a projectile hooks up to it (create the component, call `TryHit` on overlap, destroy on `OnHitsExhausted`).
**Viewer should see:** the instructions the earlier ticket left for exactly this weapon.

### `03-weapon-header.png` — Screenshot
**Say:** "One question and one action: who is nearest, and fire at them. Each is its own function, so another weapon can change either."
**Show:** `Public/StarterWeaponComponent.h`. Frame the two `virtual` functions **SelectTarget** and **FireAt**, and the **Weapon** settings below them: **Damage 10**, **Fire Interval 1.0**, **Target Range 800**, **Projectile Speed 1000**, **Projectile Lifetime 2.0**.
**Note:** today's header also has Penetration, Projectile Count, Explosion Radius and others from later tickets; mention they came later, or frame only the five above.

### `04-select-target.png` — Screenshot
**Say:** "It finds the nearest living slime in range, measured flat on the ground, so direction never matters."
**Show:** `Private/StarterWeaponComponent.cpp`, function **SelectTarget**. Point at three things: it skips enemies that can't be targeted (dead or still rising), it measures distance on the ground plane only, and the closest one wins. Camera and player facing are never read.

### `05-fire-at.png` — Screenshot
**Say:** "It aims at the middle of the slime's collision at the moment it fires, then lets the orb fly straight."
**Show:** Same file, function **FireAt**. Point at the aim point (the centre of the target's collision bounds) and the orb being spawned and launched toward it.

### `06-timer-and-cleanup.png` — Screenshot
**Say:** "It fires on a timer, not every frame, and the timer is cleared when the player goes away."
**Show:** Same file: **BeginPlay** / **ScheduleNextShot** (the timer that fires every Fire Interval) and **EndPlay** (where the timer is cleared).

### `07-orb-collision-and-flight.png` — Screenshot
**Say:** "The orb is a sphere, a straight line and a lifetime."
**Show:** `Private/MagicOrbProjectile.cpp`, the constructor. Point at the collision that overlaps **Pawns only**, and the projectile movement with **no gravity** and **no bounce**.

### `08-orb-hit-and-removal.png` — Screenshot
**Say:** "It never decides who gets hurt; the hit rules do."
**Show:** Same file: the overlap handler that calls `AttackHit->TryHit(OtherActor)`, the handler that destroys the orb when its hits are used up, and **SetLifeSpan** so a missed orb removes itself.

### `09-death-transform.png` — Screenshot
**Say:** "We save where it died before it's gone, so drops can spawn there later."
**Show:** `Private/EnemyBase.cpp`, function **HandleDeath**: the first line saves **DeathTransform**, and later the kill is reported to `UCombatEventsSubsystem`. Optional: `GetDeathTransform` in `Public/EnemyBase.h`.

### `10-player-owns-weapon.png` — Screenshot
**Say:** "One line gives every player the weapon."
**Show:** `Private/GrantMoneyPlayerCharacter.cpp`, the constructor line `StarterWeapon = CreateDefaultSubobject<UStarterWeaponComponent>(TEXT("StarterWeapon"));`.

### B. The AI's report and the tests

### `11-compile-success.png` — Screenshot (replaced)
**Say:** "At the end the AI reports what it changed and what it actually checked."
**Show:** The AI's final reply in the chat: the files it changed, the default weapon settings, where drops hook in, and which checks it ran (the ticket asked for exactly that summary). Highlight that it says it was **not** played by a person yet.
**Note:** this file name used to be a build-log screenshot; it now holds the AI's summary. If you no longer have the reply, skip this shot rather than recreating it.

### `12-all-tests-pass.png` — Optional — skip
One test shot (`13`) is enough; a whole-suite count adds nothing for the viewer.

### `13-weapon-tests-pass.png` — Screenshot
**Say:** "The AI wrote tests for every rule in the ticket, and they run green."
**Show:** In the Editor open **Tools → Session Frontend → Automation**, type `GrantMoney.Weapons` in the filter, tick it, click **Start Tests**, and screenshot the green list with the test names visible (behind the player, nearest of two, out of range, and so on).

### `14-mutation-check.png` — Video, ~40 s (optional)
**Say:** "Tests catch deliberate bugs. We broke one on purpose to prove they can fail."
**Show:**
1. Ask the AI: "Temporarily break the starter weapon so it ignores Target Range, and tell me which tests should fail." Show its one-line change in **SelectTarget**.
2. Press **Ctrl+Alt+F11** in the Editor to Live Coding compile, then run `GrantMoney.Weapons` in Session Frontend: the range tests turn red.
3. Ask the AI to undo it, Live Coding again, rerun: all green.
**Note:** the original check broke three behaviours (see step 6 of "What was done"); one is enough on camera. Skip the shot if Live Coding is unreliable on your machine, and always make sure the change is undone.

### C. In the Editor (Play in `PlayGame1`)

### `15-details-weapon-settings.png` — Screenshot
**Say:** "Every number is an editable default on the player's StarterWeapon component."
**Show:** Press **Play**, then **F8**. In the Outliner select `GrantMoneyPlayerCharacter…`, click **StarterWeapon** in the component list, and frame **Details → Weapon**: Damage 10, Fire Interval 1.0, Target Range 800, Projectile Speed 1000, Projectile Lifetime 2.0.

### `16-staged-slimes.png` — Screenshot
**Say:** "For the tests I stage slimes that stand still."
**Show:** After the clean-arena steps, a staged slime selected while ejected, with **Details → Enemy|Movement → Move Speed = 0** visible and the player in view.

### `17-auto-fire-no-input.mp4` — Video, ~20 s
**Say:** "I'm not pressing anything. The weapon fires by itself."
**Show:** Clean arena, one staged slime 5–7 m from the player. Return to the player with **F8**, take your hands off the keyboard and mouse (say so), and film orbs leaving the player about once a second and hitting the slime until it dies.
**Viewer should see:** automatic fire, no input.

### `18-target-behind-player.mp4` — Video, ~20 s
**Say:** "It even shoots behind us. The player never turns."
**Show:** Walk forward a step so the character faces one way, stop, then stage one slime about 4 m directly **behind** the character. Return to the player, `slomo 0.3`, and film the orb leaving backwards and hitting it.
**Viewer should see:** the orb flies the opposite way to where the player faces.

### `19-nearest-of-two.mp4` — Video, ~30 s
**Say:** "With two in range it picks the closer one, and moves on when it dies."
**Show:** Stage slime A 3 m to one side and slime B 6 m to the other side. Return to the player and film: A is shot until it disappears, then the orbs switch to B. Keep the Output Log filtered on `StarterWeapon` in view: the `fired an orb at SlimeEnemy_…` lines name A, then B.

### `20-out-of-range-skip.mp4` — Video, ~25 s
**Say:** "Out of range means no shot, and it checks again next time."
**Show:** Stage one slime 10 m ahead and another 15 m to the side. Film ~5 s of no orbs and no new `fired` lines. Then walk toward the near one: orbs start as soon as it is under 8 m.

### `21-nonlethal-then-lethal.mp4` — Video, ~30 s
**Say:** "Each hit goes through the enemy's health; at zero it dies exactly once."
**Show:** Stage one slime 5 m away. Press **F8**, select it, open its **Health** component and keep **Current Health** visible in Details. Film it drop 30 → 20 → 10, then the slime disappears. Switch the Output Log filter to `HealthComponent` and show the single line `SlimeEnemy_… died (damage causer: MagicOrbProjectile_…)`.

### `22-missed-orb-expires.mp4` — Video, ~20 s
**Say:** "Shorten the lifetime and the orb simply disappears."
**Show:** Stage one slime 7 m away. Select the player's **StarterWeapon** and set **Projectile Lifetime = 0.3**. With `slomo 0.3`, film the orbs vanishing in mid-air after about 3 m; the slime's **Current Health** stays 30. Set it back to 2.0.

### `23-live-tuning.mp4` — Video, ~25 s
**Say:** "The defaults really are editable, even while playing."
**Show:** Stage two or three slimes 5 m away. With the **StarterWeapon** selected, set **Fire Interval = 0.3** (orbs pour out), then **Damage = 30** (each slime dies in one hit). Stop Play to reset.

### `24-output-log-evidence.png` — Screenshot
**Say:** "The log tells the same story."
**Show:** Output Log filtered on `StarterWeapon` (`fired an orb at SlimeEnemy_…`), then on `HealthComponent` (`died (damage causer: MagicOrbProjectile_…)`). Two screenshots side by side are fine.

### `25-full-demo.mp4` — Video, 20–30 s
**Say:** "And here it is in a real fight."
**Show:** Stop and restart Play. Run `GrantMoney.PlayerHealth 100000` only; leave the spawner and slimes alone. Run around and let the orbs clear the slimes that chase you. Record this last.

### D. Closing

### `26-no-unrelated-files.png` — Optional — skip
Source-control status is process, not part of the game; nothing to show the viewer.

### `27-final-verification.png` — Screenshot (optional)
**Say:** "Here's what I checked by hand, and what I saw."
**Show:** The V1–V8 table above filled in with your real results, next to the game window.

### Suggested order

1. `01`–`11` (no Play needed).
2. `13`, then optional `14`.
3. Open `PlayGame1`: `15`, `16`, then clips `17`–`23` (each uses the clean arena).
4. `24`, then `25` last.
5. Optional `27`.

---

## Source control state (read before committing)

- Branch: `SCRUM-32-starter-weapon`. `CLAUDE.md` says branch names follow `SCRUM-XXX-description`. This one does.
- **Uncommitted and unrelated to SCRUM-32:** `Game/Content/Maps/PlayGame1.umap` (an Editor save; do not commit unless you want the placed slimes) and `docs/…/GMS-127-128-StartingDocument.md` (a capture-checklist edit from an earlier task that rode along when the branch was cut). Commit the latter separately or move it.
- Never commit or push unless told to.

Suggested commit message:

```text
SCRUM-32: Add auto-targeting starter weapon and magic orb

- UStarterWeaponComponent fires a magic orb at the nearest living enemy
  within range on a timer, in any direction; targeting and firing are
  virtual so other weapons can change them
- AMagicOrbProjectile flies straight, ignores its shooter, damages
  through UAttackHitComponent / ApplyDamage once, and expires on a lifetime
- Player starts every run with the weapon
- AEnemyBase records its death transform before removal for future drops
- 16 new automation tests

No drops, upgrades, UI or stat-driven damage yet.

Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>
```

---

## Known limitations

- **Not played by a person yet.** See the table at the top.
- Orbs pass through walls and props (pawn-only overlap).
- Weapon damage is a plain property, not the player's `Damage` stat.
- Two orbs arriving on the same slime in the same frame kill it once (tested). Whether a slime can take more than one orb in flight beyond that was not examined separately.
- Slimes hurt the player, and nothing handles player death (SCRUM-33).
- Slimes bump into each other when crowded (GMS-127/128 finding).
- Weapon fires only while the player exists; it does nothing at 0 enemies, by design.

## Voice-over outline

> **The goal.** "A survivor-game player doesn't aim. The weapon finds a target by itself, in any direction."
> **Reuse.** "SCRUM-33 already gave us health, damage and a death event, and a hit-rule component that was written with this projectile in mind." (`02`)
> **The weapon.** "One question and one action: who is nearest, and fire at them. Each is its own function, so another weapon can change either." (`03`–`05`)
> **The orb.** "A sphere, a straight line, a lifetime. It never decides who is hurt; the hit rules do." (`07`, `08`)
> **Proof.** "No input, behind us, nearest of two, out of range, a new target after a kill." (`17`–`21`)
> **The miss.** "Shorten the lifetime and the orb simply disappears." (`22`)
> **Where drops will go.** "We save where it died before it is gone." (`09`)
> **Honesty.** "Tests catch deliberate bugs (`14`). We also say what we have not watched."
