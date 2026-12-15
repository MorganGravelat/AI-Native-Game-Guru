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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located.

| File | SAY | SHOW |
|---|---|---|
| `01-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | The timer exposes the event; the encounter owns the boss lifecycle. | RunController event to BossEncounter integration. |
| `02-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | A terminal result must happen once. | One boss death causes one win; player death causes one loss. |
| `03-SCRUM-42-RunIntegration-ScriptDocumentation.mp4` | Restart returns all run-owned systems to a clean baseline. | Win/restart and loss/restart twice, including pickups and modifiers. |

## Verification handoff

Use SCRUM-42-43, SCRUM-44, and SCRUM-45 in this folder for actual implemented details. The historical excerpt describes remaining work at the earlier milestone; it is not a claim those items remain missing today.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
