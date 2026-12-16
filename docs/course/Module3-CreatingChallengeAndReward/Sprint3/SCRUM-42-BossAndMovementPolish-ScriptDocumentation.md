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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. File names stay fixed so media you already captured still match. Only record what actually happens.

**Setup for all three shots:** open `PlayGame1`, press **Play**, press the backtick key and type `GrantMoney.PlayerHealth 100000` (slimes otherwise kill you in about 10 seconds). Don't use `GrantMoney.GiveXp` here, because level-ups pause the game and cover the screen. Don't record the slimes' or boss's rise from the ground close up; that's Module 2.

### `01-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` — Video, ~30 s

**Say:** "Walking feedback is independent of entrance presentation. Each slime squishes as it walks, out of step with its neighbours, and settles when it stops."

**Show:**
1. Setup, then press **F8**, select the player in the Outliner, select its **StarterWeapon** component and set **Weapon → Damage** to `0` so the crowd survives. Press **F8** again.
2. Walk in a slow circle for about 10 seconds so a group of slimes follows. Then press **F8** and frame the crowd from the side at ground level.
3. Point out that each slime gets a little taller and thinner, then shorter and wider, with its bottom staying on the floor, and that neighbours are at different points in the cycle (not pulsing together).
4. Select one slime (BP_SlimeEnemy) in the Outliner. In **Details → Slime|Squish**, show Squish Amount (0.1), Squish Frequency (1.5) and Squish Blend Speed (4). Raise **Squish Amount** to `0.3` so the effect is easy to see on camera, then set it back.
5. Settling at rest: with that slime still selected, set **Character Movement → Max Walk Speed** to `0`. It stops and its squish eases out to its normal shape over a moment instead of snapping.
6. Optional, 3 seconds: in the IDE, `Private/SlimeEnemy.cpp`, the squish update. Plain English: "Height goes up and down by 10%, width does the opposite, so the slime keeps roughly the same volume."

**Viewer should see:** an out-of-sync crowd squish and a smooth ease to rest.

### `02-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` — Video, ~25 s

**Say:** "Attack motion telegraphs the boss state: it flattens while winding up and stretches while it dashes."

**Show:**
1. Setup, then `GrantMoney.SkipToBoss`. If the weapon kills the boss too fast, set Weapon Damage to 0 as in shot 01.
2. Type `slomo 0.3`. Walk to within about 7 m of the boss.
3. During the windup the boss flattens and swells (with the red ground line). On the dash it stretches out long. On each combo dash, it flattens briefly and stretches again.
4. Type `slomo 1`. Press **F8**, select the boss (BP_BossSlime) in the Outliner, and show **Details → Boss|Visual → Windup Squash (0.3)** and **Lunge Stretch (0.25)**. Optionally raise both to 0.5, press **F8**, and replay one windup so the change is obvious.

**Viewer should see:** a clear flatten-then-stretch on every dash, controlled by two Details values.

### `03-SCRUM-42-BossAndMovementPolish-ScriptDocumentation.mp4` — Video, ~35 s

**Say:** "The first windup is long, so leading the player that far ahead was a guess and the first dash kept missing. Now the first dash aims straight at you, and the later dashes lead your movement."

**Show:**
1. Open with the reproduction prompt from this guide on screen for 3 seconds. Highlight "Explain FirstDashLeadStrength separately from later dash prediction."
2. Setup, then `GrantMoney.SkipToBoss`. Get within range, then run sideways across the boss's view.
3. The **first** dash goes to where you were when the long windup began. The quick **follow-up** dashes aim ahead of you and cut you off.
4. Comparison take: press **F8**, select the boss, and set **Details → Boss|Lunge → First Dash Lead Strength** to `0.6` (the same as Lunge Lead Strength). Press **F8** and run sideways again. The first dash now predicts a whole second ahead; record whether it overshoots or misses when you change direction.
5. Stop PIE to reset it to 0.

**Viewer should see:** why the first dash and the follow-ups use different aim, shown side by side.

## Verification handoff

Historical checks: regular squish 2/2; boss squish 10/10 in that stage; first-dash stage 11/11. Developer reported the look and later dash behavior worked; verify detailed crowd/rest/bounds behavior separately. These are different historical runs, not totals to add together.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
