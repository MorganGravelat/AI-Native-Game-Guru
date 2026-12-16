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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. File names stay fixed so media you already captured still match. Only record what actually happens.

**Setup:** open `PlayGame1`, press **Play**, press the backtick key. Dock the **Output Log** where it's visible, and in its search box type `RunController` (or `BossEncounter`) to show only the run's own messages. Level-ups pause the game and cover the screen, so avoid `GrantMoney.GiveXp` except where a step asks for it.

### `01-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` — Video, ~25 s

**Say:** "The timer exposes the event; the encounter owns the boss lifecycle."

**Show:**
1. In the IDE, `Public/RunController.h`: point at `OnBossPhaseStarted`. Plain English: "The run doesn't know about bosses. It just announces that the boss phase started."
2. `Private/BossEncounter.cpp`: point at `OnBossPhaseStarted.AddUniqueDynamic(this, &ABossEncounter::HandleBossPhaseStarted)`. "The encounter listens and does the spawning."
3. Switch to the Editor. Press Play, type `GrantMoney.PlayerHealth 100000`, then `GrantMoney.SkipToBoss`.
4. In the Output Log, the two lines appear in order: `RunController: Active -> Boss Phase …` then `BossEncounter: boss phase started; spawning the boss …` and `… spawned at … on attempt 1.` The boss appears in the game view.

**Viewer should see:** the run announces, the encounter responds, and one boss appears.

### `02-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` — Video, ~40 s

**Say:** "A terminal result must happen once. One boss death causes one win; one player death causes one loss."

**Show:**
1. **Win:** Play, `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.BossHealth 200`. Stand near the boss; the auto-firing weapon kills it.
2. The Victory screen appears once. In the Output Log there is one `BossEncounter: the boss was defeated; asking the run to win.` and one `RunController: Boss Phase -> Won`.
3. Optional proof that a late event can't change the result: with Victory showing, type `GrantMoney.DamagePlayer 200000`. Record what happens. The expected result is no Game Over screen and no `-> Lost` line.
4. Click **Restart**. **Loss:** let the slimes kill you (about 10 s) or type `GrantMoney.DamagePlayer`. One Game Over screen appears, with one `RunController: Active -> Lost` line.

**Viewer should see:** each ending happens exactly once, and a late event doesn't flip it.

### `03-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` — Video, ~60 s (can be cut down)

**Say:** "Restart returns all run-owned systems to a clean baseline, including pickups and modifiers."

**Show:**
1. Play, `GrantMoney.PlayerHealth 100000`. Build up some state: play 15 s so XP gems are on the ground, `GrantMoney.GiveXp 10` and pick an upgrade, `GrantMoney.GiveFrenzy` (a permanent modifier shows as a gold buff row). The HUD now shows a level, an upgrade and a buff.
2. Win (`GrantMoney.SkipToBoss`, `GrantMoney.BossHealth 200`, wait) and click **Restart**. Hold on the HUD: level 1, 0 XP, no upgrades or buffs listed, timer 3:00, no gems or boss left over.
3. Lose (`GrantMoney.DamagePlayer`) and click **Restart**. The HUD is clean again.
4. Repeat one more win/restart or loss/restart so the viewer sees it hold up twice.

**Viewer should see:** no leftover XP, upgrades, buffs, pickups or bosses after any restart.

## Verification handoff

Use SCRUM-42-43, SCRUM-44, and SCRUM-45 in this folder for actual implemented details. The historical excerpt describes remaining work at the earlier milestone; it is not a claim those items remain missing today.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
