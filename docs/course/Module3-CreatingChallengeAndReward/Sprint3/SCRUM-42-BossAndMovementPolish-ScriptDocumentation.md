# Movement feedback and boss dash polish

## Module 3 Sprint 3 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 3. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-42 | [SCRUM-21](https://sneakymorgan.atlassian.net/browse/SCRUM-21) | Complete the timed survivor run and boss win condition |
| SCRUM-43 | [SCRUM-22](https://sneakymorgan.atlassian.net/browse/SCRUM-22) | Create a reusable boss enemy foundation and simple prototype boss |
| SCRUM-46 | [SCRUM-25](https://sneakymorgan.atlassian.net/browse/SCRUM-25) | Module 3 final QA and packaged vertical slice |

**Source:** SCRUM-46-42-34-41-47-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Keep walking squish, boss windup squash/dash stretch, and first-dash aiming in final gameplay polish. The separately moved entrance animation, model imports, and body material setup are Module 2 Sprint 3 prerequisites.

## Implementation and actual workflow

### Step 4 – Squish
`ASlimeEnemy` changes the mesh scale each frame while walking: height ±10% and width the opposite way, so
the volume roughly holds, with the bottom kept on the floor. It starts at a random phase so a crowd doesn't
pulse together, and eases in and out as the slime starts and stops. It doesn't interfere with emergence.

### Boss attack squash/stretch
The boss reuses GetSquishOverride: flatten during windup and stretch during the dash. Use the existing configured BP_BossSlime. Model fitting/material configuration is already covered by Module 2; encounter class wiring is in the Sprint 3 boss foundation guide.

### Step 7 – First dash
The developer saw the first dash miss and the rest land. Cause (AI): the aim is locked when the windup
starts. The first windup is 1 s against 0.25 s for later dashes, so its lead predicted a full second
ahead. Fix: `FirstDashLeadStrength` (default 0) aims the first dash straight at the player.

### 6.3 A long windup makes lead aim a guess
Leading a target one second ahead is unreliable, so make the lead strength depend on how far ahead it
predicts.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect SlimeEnemy squish and boss dash aiming. Reuse existing visual transforms without fighting emergence ownership. Explain FirstDashLeadStrength separately from later dash prediction. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. File names stay fixed so media you already captured still match. Record what actually happens.

**Setup for all three shots (off camera):**
- Open `PlayGame1`, press **Play**, open the console (backtick) and type `GrantMoney.PlayerHealth 100000` (slimes otherwise kill you in about 10 s).
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- Don't record the slimes' or boss's rise from the ground close up; that's Module 2. Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.png` | During Play, F8, select one slime and screenshot its **Slime\|Squish** Details (Amount 0.1, Frequency 1.5, Blend Speed 4). |
| `01-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` | F8, select the player, set **StarterWeapon → Weapon → Damage** to `0`, F8; walk in a circle ~10 s so a crowd follows, then F8 and frame the crowd at ground level: each slime squishes taller/thinner then shorter/wider, out of step with its neighbours. Select one slime, raise **Slime\|Squish → Amount** to `0.3` briefly, then set its **Character Movement → Max Walk Speed** to `0` so it stops and the squish eases out. |
| `02a-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.png` | During Play after `GrantMoney.SkipToBoss`, F8, select the boss and screenshot **Boss\|Visual → Windup Squash (0.3)** and **Lunge Stretch (0.25)** in the Details panel. |
| `02-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` | `GrantMoney.SkipToBoss`, `slomo 0.3`, walk within about 7 m: the boss flattens during each windup and stretches during each dash. Then `slomo 1`; optionally F8, select the boss, raise **Windup Squash** and **Lunge Stretch** to 0.5, F8 and replay one windup. |
| `03a-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.png` | This guide's reproduction prompt in the AI chat. |
| `03-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` | `GrantMoney.SkipToBoss`, get in range and run sideways: the first dash goes to where you were when the long windup began, the quick follow-ups lead you. Comparison take: F8, select the boss, set **Boss\|Lunge → First Dash Lead Strength** to `0.6`, F8, run sideways again and record whether the first dash overshoots. |

## Update: the dash stays on the ground (December 2026)

**What went wrong.** Once enemies could climb (SCRUM-29) and levels had obstacles and hills (Module 4), a boss dash that hit something started climbing it. Climbing turns gravity off, and at dash speed (1400 cm/s) the boss slid up the obstacle's face and flew into the air.

**Prompt:** "There is an issue with the boss and climb mechanic interaction where the boss flies off into the air when it hits something and climbs while dashing. I think making the boss quickly go down and have a heavier weight when it dashes would stop that from happening."

**What changed.**

| File | Change |
|---|---|
| `Public/EnemyBase.h`, `Private/EnemyBase.cpp` | New `virtual bool CanClimbNow()` (true by default). `UpdateClimbing` asks it, and an enemy already on a wall lets go when it turns false. |
| `Public/BossSlimeEnemy.h`, `Private/BossSlimeEnemy.cpp` | The boss cannot climb during a windup or a dash. A combo only starts when it is on the ground (not on a wall or in the air). While dashing its gravity is multiplied by `LungeGravityScale`, and its normal gravity returns when the dash ends or it dies. |
| `Public/BossLunge.h`, `Private/BossLunge.cpp` | `FBossLungeMath::ComputeLungeVelocity`: a dash's velocity is flat and never upward; in the air it is driven down at `LungeFallSpeed` or faster. |

Between dashes and in its cooldown the boss still climbs like any other enemy.

**Tunable values** (`BP_BossSlime` → Class Defaults → **Boss|Lunge**)

| Property | Default | Effect |
|---|---|---|
| `Lunge Gravity Scale` | 6 | How many times heavier the boss is during a dash. 1 = no change. |
| `Lunge Fall Speed` | 1500 cm/s | Downward speed forced on a dash that is in the air. 0 = gravity only. |

**Verification.** Whole `GrantMoney` suite: 410 of 410. New tests: `Boss.Lunge.DashVelocityIsFlatAndNeverUpward`, `Boss.Slime.DashIsHeavyAndDoesNotClimb`, and `Boss.Slime.DashIntoAWallStaysOnTheGround`, which dashes the boss into a wall taller than itself in a ticking test world and checks it never climbs, never has gravity off and never leaves the ground. That last test was confirmed to fail when climbing during the dash is allowed again. Not verified in the Editor.

**Yes/no checks for the developer**
1. When the boss dashes into a rock, tree, wall or cliff, does it stop against it instead of going up it?
2. If a dash runs off a ledge, does the boss drop straight down instead of sailing forward?
3. After a dash, does the boss still climb obstacles to reach you, at the normal slow rate?
4. Does the boss only start a windup while standing on the ground?

## Later boss attacks

The splitting slam and the half-health sky fall are Module 4 work: see `Module4-FromPrototypeToProduct/Sprint3/SCRUM-X9-BossAttacks-ScriptDocumentation.md`.

## Verification handoff

Historical checks: regular squish 2/2; boss squish 10/10 in that stage; first-dash stage 11/11. Developer reported the look and later dash behavior worked; verify detailed crowd/rest/bounds behavior separately. These are different historical runs, not totals to add together.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
