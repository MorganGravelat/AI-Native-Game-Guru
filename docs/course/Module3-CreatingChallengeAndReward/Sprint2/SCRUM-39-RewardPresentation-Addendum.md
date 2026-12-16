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

Raw media stays outside Git. Shots use this guide's own media folder, so numbering is local. These are requested captures, not files already located. Keep the file names below unchanged.

### `01-SCRUM-39-RewardPresentation-Addendum.mp4` — Video, ~40 s
**Say:** "How long a visual lasts should match how long the reward lasts."
**Show:**
1. Start on the problem, in one sentence over gameplay or the AI chat: totem buffs became permanent, and the aura lasts as long as its effect, so the player glowed for the whole run. Show the **Reproduction prompt** above and highlight "correcting unwanted persistent glow".
2. In the IDE open `Private/RewardTotemSpawner.cpp`. In the helper that builds each pool buff, highlight `Buff->bPermanent = true;` next to `Buff->bShowAura = false`. Then scroll to the four `AddBuff(...)` lines: Swiftness, Might, Frenzy and Piercing.
3. Open `Private/RewardTotem.cpp` and highlight `SpeedBoost->bShowAura = false;` on the totem's own default reward.
4. In the Editor, press **Play**, then **F8**. In the Outliner search `RewardTotemSpawner`, select it, and in Details expand **Totems|Reward → Random Effect Pool → [0]**. Show **Effect → Permanent** ticked and **Effect|Visual → Show Aura** unticked.

**Viewer should see:** A one-setting fix, applied to every permanent reward. The aura feature itself is untouched.

### `02-SCRUM-39-RewardPresentation-Addendum.mp4` — Video, ~45 s
**Say:** "Turning off the aura must keep the stat reward."
**Show:**
1. In PIE, run `GrantMoney.PlayerHealth 100000`. Walk to the nearest totem (a glowing pillar with a disc on the ground) and stand inside the disc until the red bar fills (about 3 s).
2. Hold on the player for 3 seconds: there is **no** glowing ring or light at their feet.
3. Point at the HUD: a toast names the buff, and a **gold** row appears in the BUFFS panel with no countdown.
4. Proof the stat changed: press **F8**, select the player → **Stats**, and show the new entry in **Modifiers**. If the totem was Swiftness, the **CharacterMovement → Max Walk Speed** is about 10% higher. Press **F8** to return.
5. For contrast, run `GrantMoney.GiveBuff 8`. A timed speed buff appears with a green countdown row **and** a glowing ring at the player's feet. Wait 8 seconds.

**Viewer should see:** The permanent buff works with no glow. The timed buff glows, and its ring and row disappear together after 8 s, while the gold permanent row stays.
**Note:** The final no-glow check was still pending in the source. Record what actually happens and say whether it passed.

## Verification handoff

The historical Rewards check passed 22/22 after the aura test update. The final no-glow visual check was still pending after that fix; verify it now before claiming it works.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
