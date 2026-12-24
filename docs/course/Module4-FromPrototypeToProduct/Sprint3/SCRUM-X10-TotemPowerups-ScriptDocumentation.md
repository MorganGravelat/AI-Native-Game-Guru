# SCRUM-X10 – Totem Powerups: the Choice Menu

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X10` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

A fully charged totem used to give one small fixed buff. It now pauses the game and opens a menu with three powerups of different rarity. The player takes one, refreshes the cards a few times per run, or skips. This guide replaces the reward half of the SCRUM-39 totem guide (Module 3); charging and placement are unchanged.

**Status:** the code and tests are written, the project builds and the scoped Automation tests pass (§10). **Nothing has been seen on screen yet.**

---

## Jira

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| A fully charged totem opens a menu | `ARewardTotem::Activate`, `UTotemOfferComponent::BeginOffer` | Test `Rewards.TotemOfferComponent.AFullTotemOpensTheMenu` |
| It offers various stat powerups | `FTotemOfferMath::RollOffers` | Tests `Rewards.TotemOffer.*` |
| It looks somewhat like the reference: title, a line of text, rarity-coloured cards, Skip and Refresh | `UTotemOfferWidget` | Content: test `Rewards.TotemOfferWidget.ShowsTheCardsAndItsButtonsWork`. Looks: §10 Pending |
| Picks last for the run and add up | One permanent buff per powerup | Test `Rewards.TotemOfferComponent.PicksAddUpIntoOneBuffAndCarryOver` |

---

# Part A – Change Report

## Files Created

| File | Purpose |
|---|---|
| `Public/TotemOffer.h`, `Private/TotemOffer.cpp` | The powerups, the rarities and how cards are rolled. No world access. |
| `Public/TotemProjectSettings.h` | The settings page. |
| `Public/TotemOfferComponent.h`, `Private/TotemOfferComponent.cpp` | On the player: the open offer, applying a pick, the refreshes. |
| `Public/TotemOfferWidget.h`, `Private/TotemOfferWidget.cpp` | The menu, built in C++. |
| `Private/TotemOfferTests.cpp`, `TotemOfferComponentTests.cpp`, `TotemOfferWidgetTests.cpp` | The tests in §10. |

## Files Modified

| File | Change |
|---|---|
| `RewardTotem`, `RewardTotemSpawner` | `bOfferChoice` (on). Off brings the old behaviour back. |
| `GrantMoneyPlayerCharacter` | Owns the component and tells the controller when an offer opens and closes. |
| `MapCameraPlayerController`, `RunUiPolicy` | Show, hide and pause; what happens when a level-up comes at the same moment. |
| `PlayerRunSnapshot` | Used refreshes go along to the next level. |
| `BossDebugCommands.cpp` | `GrantMoney.TotemOffer`. |

No asset was edited.

---

# Part B – Developer Implementation Guide

## 4. Architecture Overview

```
ARewardTotem (bar full)
  └─► UTotemOfferComponent::BeginOffer        on the player
        ├─ FTotemOfferMath::RollOffers         three different powerups, each with a rarity
        └─ OnOfferOpened ─► player ─► AMapCameraPlayerController::ShowTotemOffer
                                        pause, cursor, UTotemOfferWidget
              card    ─► ChooseOffer  ─► one permanent UStatModifierEffect per powerup
              Refresh ─► RefreshOffer ─► new cards, one refresh used
              Skip    ─► SkipOffer
        └─ OnOfferClosed ─► HideTotemOffer     play goes on
```

## 5. Design decisions

| Decision | Reason |
|---|---|
| Separate from the level-up choice | Level-ups give attacks and fixed steps. Totems give stats with a lucky roll, so finding one feels different. |
| Each powerup is one buff holding its total | The HUD shows one line per powerup however many were picked, and the buff reaches the next level through the existing snapshot. |
| Limits on attack speed, dash recharge and a few more | Lower is better there; without a limit enough picks would reach zero. A powerup at its limit is no longer offered. |
| Piercing has no Common and Multishot starts at Epic | They are whole numbers. One more orb is worth far more than a few percent. |
| Refreshes are free, three per run | The reference charges gold. This game has no currency. |
| Skip is unlimited and uses the totem up | Otherwise the bar would fill and the menu open again while the player still stands there. |
| No card has focus when the menu opens | The player may be in the middle of a jump, and Space would pick a card. |
| A level-up in the same frame is answered first | The two menus never cover each other. |
| All totems have the same colour | The colour used to say which buff a totem gave. The cards are only rolled when the menu opens. |

## 6. Step-by-Step Implementation

1. **The rules.** `FTotemPowerup`, `FTotemOfferSettings` and `RollOffers`, with tests.
2. **The player's side.** `UTotemOfferComponent`: open, choose, refresh, skip.
3. **The menu.** `UTotemOfferWidget`, in the style of the main menu.
4. **The connections.** The totem, the player, the controller, the snapshot, the console command.

## 6A. Designer / Developer Setup

Nothing is required. To give a powerup a picture: import the texture, then **Edit > Project Settings > Game > Totem Powerups > Powerups**, open the powerup and set **Icon**. Until then the square shows its **Icon Text**.

## 7. Tunable values

**Edit > Project Settings > Game > Totem Powerups.** Changes count from the next totem, during Play too.

| Property | Default | Effect |
|---|---|---|
| `Offers Per Totem` | 3 | Cards, 1 to 4. |
| `Refreshes Per Run` | 3 | Shared by all totems and levels of a run. |
| `Common` / `Rare` / `Epic` / `Legendary Weight` | 55 / 28 / 13 / 4 | How often each comes up, relative to the others. |
| `Whispers` | 5 lines | One is shown above the cards. |

**Powerups** (each can be edited, removed or added to):

| Powerup | Common | Rare | Epic | Legendary | Limit |
|---|---|---|---|---|---|
| Might: damage | 8% | 12% | 18% | 30% | – |
| Frenzy: attack speed | 5% | 7% | 10% | 15% | 30% |
| Swiftness: move speed | 5% | 8% | 12% | 20% | 40% |
| Vitality: max health | 10 | 20 | 35 | 60 | – |
| Precision: crit chance | 4% | 6% | 10% | 15% | 40% |
| Ruin: crit damage | 10% | 15% | 25% | 40% | – |
| Quickfoot: dash cooldown | 6% | 9% | 13% | 20% | 30% |
| Piercing: enemies per orb | – | 1 | 2 | 3 | 6 |
| Multishot: extra orbs | – | – | 1 | 2 | 3 |

On a totem or a `RewardTotemSpawner` placed in a level: `bOfferChoice` off gives the old fixed buffs. `Effects Override` on the spawner also does.

**Console:** `GrantMoney.TotemOffer` opens the menu without a totem.

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Menu | "Now I want to revamp the totem system, it is going to have a menu that looks somewhat like this when you charge it all the way offering various powerups to stats" (with a picture of another game's item menu) |

## 9. Common Mistakes

### 9.1 A parameter named like an engine member
- **Symptom:** the first build failed with C4458, "declaration of 'Padding' hides class member".
- **Cause:** `UUserWidget` already has a `Padding`.
- **Fix:** the parameter is called `InnerPadding`.

### 9.2 Swapping a health buff the wrong way round
- **Avoided while writing:** taking the old Vitality off before putting the new total on would lower max health for a moment, and current health with it.
- **Fix:** the new buff goes on first. Tested.

## 10. Verification

### Performed

| Action | Result | Kind |
|---|---|---|
| `python scripts/run_tests.py`, 2026-12-20, `GrantMoney.Rewards`, `UI`, `Campaign`, `Effects`, `Audio`, `Menu` | **95 of 95 passed** (first build failed, see §9.1) | Automation test |
| `GrantMoney.Progression`, `Run`, `Pickups`, `Movement`, `Portal`, `Terrain` | **147 of 147 passed** | Automation test |

| Group | New tests |
|---|---|
| `Rewards.TotemOffer` | `DefaultPowerupsAreComplete`, `RollsDifferentCardsByWeight`, `StopsAtTheLimitAndAvoidsShownCards`, `CardsSayWhatTheyGive` |
| `Rewards.TotemOfferComponent` | `AFullTotemOpensTheMenu`, `PicksAddUpIntoOneBuffAndCarryOver`, `RefreshShowsNewCardsAndRunsOut`, `ReadsTheProjectSettings` |
| `Rewards.TotemOfferWidget` | `ShowsTheCardsAndItsButtonsWork` |
| `UI.RunUiPolicy` | `TotemMenuWaitsForTheLevelUpChoice` |

### Pending: not verified in the Editor

- The whole look of the menu, and whether everything fits on the screen.
- The mouse, keyboard and gamepad in the real menu, and the pause behind it. The tests press the buttons directly.
- The balance of the numbers.

**Developer check (yes/no):**

1. Does a fully charged totem freeze the game and open the menu?
2. Do the cards fit on the screen and read well?
3. Does picking a card close the menu, continue the game and add a line to the buff list?
4. Does Refresh show three new cards and count down?
5. Do the number keys, and the arrow keys with Enter, work?
6. Does holding Space while the menu opens leave the cards alone?
7. After the portal, do you still have your powerups?

## 11. Known Limitations

- The font and the panels are plain engine ones, and the icon squares show letters until pictures are assigned.
- More max health does not heal, the same as the health pickups.
- A new stat (life steal, health regeneration) needs code; the menu can only offer stats the player already has.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the totem, its spawner, the level-up choice, the stats, the HUD's buff list and the level carry-over. | The developer asked for the menu and gave the reference picture. |
| 2 | Wrote the rules, the component, the menu and the connections. Chose the powerups, numbers, rarities and free refreshes. | Not reviewed yet. |
| 3 | Wrote 10 tests. All passed on the first run after the build fix (§9.1). | None needed. |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X10\` (outside the repository). Record what actually happens.

**Setup (off camera):** `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box, press **Play**, then `GrantMoney.PlayerHealth 100000` and `GrantMoney.SpawnerEnabled 0`. Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` | The **Menu** prompt from §8 in the AI chat, with the reference picture. |
| `02a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` | `Public/TotemOffer.h`: `FTotemPowerup` and `FTotemOfferSettings`. |
| `02b-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` | `Private/TotemOffer.cpp`: `RollOffers`. |
| `02c-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` | `Private/TotemOfferComponent.cpp`: `ChooseOffer`, with the comment on why the new buff goes on first. |
| `03a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` | Not playing. **Edit > Project Settings > Game > Totem Powerups**, with one powerup expanded. |
| `04-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` | A totem from start to finish: stand in the ring until the bar is full, the menu opens and the game freezes, move over each card, pick one, play goes on. Hold on the new line in the buff list. |
| `05-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` | Refresh and Skip: `GrantMoney.TotemOffer`, press **Refresh** until it is greyed out, then **Skip**. |
| `06-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` | Picks add up: `GrantMoney.TotemOffer` several times until the same powerup comes up twice. Show "You have" on the card and the total in the buff list. |
| `07-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` | Keyboard only: `GrantMoney.TotemOffer`, the arrow keys and Enter; again with the number keys. |
