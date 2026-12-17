# Timed run integration and terminal-state ownership

## Module 3 Sprint 3 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 3. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-42 | [SCRUM-21](https://sneakymorgan.atlassian.net/browse/SCRUM-21) | Complete the timed survivor run and boss win condition |

**Source:** SCRUM-31-30-38-42-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Connect the Sprint 2 run service to the boss, player death, and restart. This is integration of existing services, not a second timer implementation.

## Implementation and actual workflow

## 12. What Remains for Boss Integration

The seam is `ARunController`. Remaining work, in order:

1. **Boss spawn.** Bind to `OnBossPhaseStarted` (or `OnStateChanged` with `NewState == BossPhase`) and spawn the boss. Decide where (use `FSpawnArena` and the same three checks, or a fixed arena spot).
2. **What happens to the existing slimes.** Today they stay alive and keep chasing. Decide: leave, clear (`UGameplayStatics`/spawner API to remove them), or stop their drops.
3. **Win and loss.** Call `RequestWin()` from the boss's death (the boss can use `UCombatEventsSubsystem::OnEnemyKilled`) and `RequestLoss()` from the player's `UHealthComponent::OnDeath`. Both are single-use and ignore wrong states.
4. **Spawner during the boss.** Spawners stop in `BossPhase`. For minions, either give the boss its own spawner with `bRequireActiveRun` off, or add a state test to the spawner.
5. **Boss emergence / entrance.** `BeginEmergence` and `GetEmergenceVisual` already work for any `AEnemyBase`; a boss can reuse them.
6. **End-of-run UI.** Won / Lost screen and restart; the `ARunController` state and the player's level/XP (once implemented) are the data to show.
7. **Progress beyond survival time.** Once the character's level/XP system exists, decide whether the boss or anything else reads it (for example a stronger boss at a higher level). There is no `GetScore()` to change; survival time is read straight off `GetElapsedSeconds()` / `GetDifficultyAlpha()` today.
8. **Real HUD** replacing `ARunHUD`.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Reuse the run service, existing boss encounter, and player death contracts. Connect single-use terminal transitions and clean restart. Keep clock implementation in the Sprint 2 lesson. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. File names stay fixed so media you already captured still match. Record what actually happens.

**Setup (off camera):**
- Open `PlayGame1`, press **Play**, open the console (backtick).
- Dock the **Output Log** where it's visible and type `RunController` (or `BossEncounter`) in its search box.
- Avoid `GrantMoney.GiveXp` except where a shot asks for it (level-ups pause the game and cover the screen). Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-42-RunIntegration-ScriptDocumentation.png` | `Public/RunController.h` with the `OnBossPhaseStarted` delegate in frame. |
| `01b-SCRUM-42-RunIntegration-ScriptDocumentation.png` | `Private/BossEncounter.cpp` with the `OnBossPhaseStarted.AddUniqueDynamic(this, &ABossEncounter::HandleBossPhaseStarted)` line in frame. |
| `01-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | Play, `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`; the Output Log shows `RunController: Active -> Boss Phase …` then `BossEncounter: boss phase started; spawning the boss …` and `… spawned at … on attempt 1.`, and one boss appears. |
| `02-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | Win: `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.BossHealth 200`, stand near the boss until it dies; one Victory screen and one `RunController: Boss Phase -> Won` line. Optionally type `GrantMoney.DamagePlayer 200000` on Victory and show no Game Over follows. Click **Restart**, then lose (slimes or `GrantMoney.DamagePlayer`): one Game Over and one `-> Lost` line. |
| `03-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | `GrantMoney.PlayerHealth 100000`, play about 15 s so gems are on the ground, `GrantMoney.GiveXp 10` and pick an upgrade, `GrantMoney.GiveFrenzy`. Win (`SkipToBoss`, `BossHealth 200`) and click **Restart**: HUD back to level 1, 0 XP, no upgrades or buffs, 3:00, no gems or boss. Lose (`GrantMoney.DamagePlayer`), **Restart**, clean again; repeat one more cycle. |

## Verification handoff

Use SCRUM-42-43, SCRUM-44, and SCRUM-45 in this folder for actual implemented details. The historical excerpt describes remaining work at the earlier milestone; it is not a claim those items remain missing today.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
