# Final QA, packaged slice, and course handoff

## Module 3 Sprint 3 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 3. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-46 | [SCRUM-25](https://sneakymorgan.atlassian.net/browse/SCRUM-25) | Module 3 final QA and packaged vertical slice |
| SCRUM-47 | [SCRUM-26](https://sneakymorgan.atlassian.net/browse/SCRUM-26) | Document Module 3 Programming Sprint 3 |

**Source:** SCRUM-46-42-34-41-47-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Collect real end-to-end evidence for the integrated vertical slice. Old SCRUM-34 and SCRUM-41 were sprint documentation responsibilities, not extra gameplay features; their deliverables now live in each sprint README. This document does not claim a final package has already passed.

## Implementation and actual workflow

### Final integration procedure
1. Record the exact commit, engine version, gameplay map, and packaging configuration.
2. Start a fresh run and verify pursuit, spawning/caps, attacks, damage, drops, and XP.
3. Verify leveling and queued upgrade choices, caps, totem/reward lifetime, and pause.
4. Reach the timed boss phase: one boss, readable attacks, valid bounds, and correct HUD/audio.
5. Verify loss/restart and win/restart, including repeat cycles with clean timer, player, enemies, pickups, upgrades, and modifiers.
6. Run the relevant technical checks according to current project rules and record actual output.
7. Package the named checkout and test the executable outside the editor. Record failures rather than substituting PIE as proof.
8. Have a teammate follow the per-sprint documentation; record reproduction gaps.
9. Assemble the four reviews using actual evidence and assign raw footage in the shared media folder.

### Historical evidence boundary
The original polish document contains targeted squish, boss, audio, and reward results. It does not establish a completed packaged-build QA pass. Use those records as supporting evidence and fill in the final integration results on the current checkout.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Review the integrated slice and docs using current project verification rules. Report real failures, exact checks, and unverified editor/package items. Do not invent a passing build or duplicate features merely to fill the sprint. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. File names stay fixed so media you already captured still match. Only record what actually happens; anything that fails goes on the Pass / Fail / Not run table, not cut from the video.

### `01-SCRUM-46-FinalQAAndCourseHandoff.mp4` — Video, ~90 s (montage)

**Say:** "The integrated run needs its own evidence: every system from Modules 1 to 3, together, in one ordinary run."

**Show:** one normal run in `PlayGame1` with **no console commands** apart from the clearly labelled time skip. Keep a checklist of steps 2–4 of the Final integration procedure above on screen (as a text overlay or a notepad beside the game) and tick each item as it happens:
1. Press Play. Slimes spawn around you and chase you, climbing over obstacles in their way.
2. The weapon fires on its own, slimes take damage and die, and XP gems drop and fly to you.
3. A level-up appears, you pick an upgrade, and it shows on the HUD.
4. Walk to a reward totem and stand in it until the bar fills. The buff toast and gold row appear.
5. Press the pause key, then Resume.
6. To reach the boss without waiting 3 minutes, type `GrantMoney.SkipToBoss` and say so on screen. One boss arrives, with the message, the health bar and, if one is assigned, the boss music.

**Viewer should see:** the whole slice working together in one run.

### `02-SCRUM-46-FinalQAAndCourseHandoff.mp4` — Video, ~60 s

**Say:** "Both outcomes must restart cleanly, more than once."

**Show:**
1. **Win:** `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.BossHealth 200`. The boss dies and Victory appears. Click **Restart**.
2. Check the HUD after restart: 3:00, level 1, 0 XP, no buffs or upgrades, full health.
3. **Loss:** let the slimes kill you (about 10 s) or type `GrantMoney.DamagePlayer`. Game Over appears. Click **Restart** and check the HUD again.
4. Do one more win and one more loss so each has been restarted twice.

**Viewer should see:** four clean restarts in a row.

### `03-SCRUM-46-FinalQAAndCourseHandoff.mp4` — Video, ~60 s, or mark Not run

**Say:** "Packaging is a separate verification step. The game has to run on its own, outside the Editor."

**Show:**
1. Open the folder with the packaged game and double-click the game's `.exe`. Don't show the packaging log; start from the launch.
2. The game opens full-screen with no Editor around it.
3. Play a short loop and say each check out loud as you see it: slimes spawn and chase you, the weapon fires, XP and a level-up work, the HUD is readable, music and sound effects play.
4. Die (just stand still for about 10 seconds). Game Over appears. Click **Restart**, then click **Quit** on the next Game Over, and the game closes.
5. If it's a Development build, the backtick console works and `GrantMoney.SkipToBoss` shows the boss fight. In a Shipping build the console and the red dash ground line (a debug draw) are not available. Say which one you're running.

**Viewer should see:** the game running as a standalone program.

**Note:** if no packaged build exists, don't substitute PIE footage. Mark this shot **Not run** in the verification table.

### `04-SCRUM-46-FinalQAAndCourseHandoff.mp4` — Video, ~30 s — **Optional — skip**

**Say:** "The course must be reproducible by another teammate: every feature you saw has a guide and the prompt that built it."

**Show (if recorded):** the Sprint 3 `README.md` recording order, then scroll to one guide's **Reproduction prompt** block and its shot list.

**Why optional:** this is course-handoff paperwork rather than something built in the game. The prompts are already shown in each feature's own video.

## Verification handoff

Create a dated Pass / Fail / Not run table with clip/log/build links. The four reviews (current SCRUM-27 through SCRUM-30) remain explicit Sprint 3 deliverables; no completed review recordings were located or generated by this task.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
