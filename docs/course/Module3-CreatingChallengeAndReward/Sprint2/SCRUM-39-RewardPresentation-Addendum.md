# Totem aura lifetime correction

## Module 3 Sprint 2 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 2. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-39 | [SCRUM-18](https://sneakymorgan.atlassian.net/browse/SCRUM-18) | Create temporary environmental reward totems |

**Source:** SCRUM-46-42-34-41-47-ScriptDocumentation.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Add the reward-glow lifetime correction to the existing SCRUM-39 guide. Follow the implemented behavior rather than assuming every reward is temporary from the Jira title.

## Implementation and actual workflow

### Step 13 – Shrine glow
Shrine rewards are permanent (SCRUM-39), and the aura lasts as long as its effect, so the player glowed for
the whole run. `bShowAura` is now off on the default totem reward and on every reward in the random pool.
The aura still works for timed effects that turn it on.

### 6.6 Permanent effects plus auras
A visual tied to an effect's lifetime is permanent when the effect is permanent. Turn the aura off for
permanent rewards.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect the implemented reward lifetime and aura ownership. Preserve the stat effect while correcting unwanted persistent glow. Do not duplicate the reward or pickup systems. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Keep the file names below unchanged.

| File | What to record |
|---|---|
| `01a-SCRUM-39-RewardPresentation-Addendum.png` | The AI chat with the Reproduction prompt. |
| `01b-SCRUM-39-RewardPresentation-Addendum.png` | `RewardTotemSpawner.cpp` showing `Buff->bPermanent = true;` beside `Buff->bShowAura = false` and the four `AddBuff(...)` lines. |
| `01c-SCRUM-39-RewardPresentation-Addendum.png` | `RewardTotem.cpp` showing `SpeedBoost->bShowAura = false;`. |
| `01d-SCRUM-39-RewardPresentation-Addendum.png` | In Play → F8 → select `RewardTotemSpawner` → **Totems\|Reward → Random Effect Pool → [0]** expanded: **Permanent** ticked, **Show Aura** unticked. |
| `02-SCRUM-39-RewardPresentation-Addendum.mp4` | In Play (`GrantMoney.PlayerHealth 100000`), stand in a totem's disc until the bar fills: no ring at the player's feet, a toast and a gold BUFFS row with no countdown. Then run `GrantMoney.GiveBuff 8` for contrast: a green countdown row and a glowing ring that both vanish after 8 s while the gold row stays. |
| `02a-SCRUM-39-RewardPresentation-Addendum.png` | Right after the totem activates, F8 → select the player → **Stats → Modifiers** expanded, showing the new entry. |

## Verification handoff

The historical Rewards check passed 22/22 after the aura test update. The final no-glow visual check was still pending after that fix; verify it now before claiming it works.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
