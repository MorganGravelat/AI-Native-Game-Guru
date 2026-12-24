# Combat/reward sound hooks and music

## Module 3 Sprint 2 — Development and Recording Guide

## Jira ownership and provenance

**Teaching folder:** Module 3 Sprint 2. Live Jira sprint membership was checked on December 12, 2026 on the sneakymorgan board. Historical SCRUM/GMS numbers below identify the original work; identical SCRUM numbers on different sites are different issues.

| Original grant-money-survivor key | Current sneakymorgan key | Task |
|---|---|---|
| SCRUM-40 | [SCRUM-19](https://sneakymorgan.atlassian.net/browse/SCRUM-19) | Integrate combat and reward audio hooks and assets |

**Source:** SCRUM-46-42-34-41-47-ScriptDocumentation.md; Module3-VerticalSlice-AI-Workflow-and-Recording-Guide.md. The full original combined document remains in your original uploaded Module3-CreatingChallengeAndReward.zip, outside this cleaned course folder. Excerpts retain historical evidence; they are not new build or test results. Original section numbers such as §8 refer to that source.

**Recording boundary:** use the creature visuals/materials and entrance presentation from Module 2 Sprint 3. Do not record their imports, Blueprint mesh fitting, material troubleshooting, or emergence close-ups here. See [Module 3 scope](../RecordingScope.md).

## Goal and dependency boundary

Teach sound slots, common combat/reward events, ducking, pause behavior, looping, and boss-audio hooks. Boss lifecycle arrives in Sprint 3; preview those hooks on the integrated checkout without reteaching the encounter.

## Implementation and actual workflow

### Step 8 – Sound slots
After a scoping quiz (all 11 categories, per-class slots), the AI found the developer's files in
`Content/Sound` and made each slot default to its path, so nothing needs assigning in Blueprints. A test
checks that every default path resolves to a real asset, which catches typos without running the game.

### Step 9 – Duck and bar-following totem sound
`UGrantMoneyAudioSubsystem` holds the music and a set of duck sources. Any source holding a duck keeps the
music at 0.6, and it comes back only when all of them let go. The totem charge sound's position is the bar
fill × `ChargeSeconds` (3 s), so it should be a 3-second sound. Unreal can't play a sound backwards, so the
drain is silent and stepping back on resumes from the bar's position. The earlier pitch-rise idea was
removed because it conflicted with this.

### Step 10 – Music during pause
The pause menu and level-up screen pause the game, and Unreal pauses ordinary sounds while paused, so the
duck would never have been heard. The music is now played as a UI sound so it keeps playing. The totem
charge sound is an in-world sound and still pauses with the game.

### Step 11 – Boss intro and theme
When the boss spawns, the level music fades out, `SlimeBossIntroSound` plays at 1.3×, and `SlimeBossTheme`
fades in when the intro finishes. If the run ends during the intro, the theme never starts. The boss music
slot moved from the game mode to `ABossEncounter`.

### Step 12 – Looping
`Main_Theme` didn't loop because the Sound Wave's **Looping** flag wasn't set. The subsystem now restarts
the current track when it ends, unless it was faded out or replaced, or it ended almost immediately.
Setting **Looping** on the asset is still the gapless option.

### 6.4 Paused game, silent music
Ducking music during a paused menu needs the music to keep playing while paused. Unreal pauses ordinary
sounds, so the duck would have been silence. The AI found this when the developer asked whether the music
gets quieter on level-up, before the developer had reported a problem.

### 6.5 Looping is an asset flag
The AI told the developer to tick **Looping**, but the code relied on the asset flag and played the track
once when it wasn't set. The subsystem now restarts the track itself.

### ElevenLabs — effects that work during combat

Use **Sound Effects**. Prompt for one event at a time, describing the attack, texture, and tail. Generate several takes. Trim leading silence so playback starts with the gameplay event, then audition the clip with music and other effects. The times below are target edits. For very short clips, trim a longer generation if needed. Export or convert the selected clips to WAV for the Unreal import workflow. [ElevenLabs Sound Effects](https://elevenlabs.io/docs/help-center/product/core-capabilities/sound-effects/what-is-sound-effects)

| Cue | Example generation direction | Playback check |
|---|---|---|
| Orb fire | One bright magic pop with an immediate outward zip, clean and dry. | Audition rapid fire and multishot. |
| Slime hit and death | Hit is one small rubbery wet plip. Death is a deeper jelly collapse with two short droplet sounds. Generate each separately. | A death should read clearly in a crowd. |
| Player hurt | One muted thup like a beanbag hitting a thick jacket, with a small fabric rustle. | Keep repeated damage understated. |
| XP, power-up, and level-up | XP is one tiny glass plink. Power-up is a two-note rising chime. Level-up is a short three-note synth-bell fanfare. | The common pickup should be quieter than the rarer reward. |
| Boss lunge | A giant slime launches like a released slingshot. Start with one sharp rubber snap, immediately followed by a thick rush of air. About 0.3 seconds, clean cutoff. | Play the existing charge-up during windup and this sound at launch. Test consecutive lunges. |
| Boss hurt | One low, muffled jelly impact like tapping a thick silicone gel pad. Tiny wet wobble, dry and close, about 0.15 seconds. | Start at a shared 0.3-second cooldown per boss. First hit plays immediately, while every hit still deals damage. Test with rapid multishot. |
| Boss arrival and death | Arrival is a deep gooey thump with a short rising warning. Death is a heavy hollow pop into a jelly collapse. | Keep these on their own events so a recent hurt sound cannot block them. |
| Totem charging and ready | Charge is a soft ceramic resonance rising with a faint shimmer. Ready is a separate bright chime. | Match a fixed charge duration, or loop a steady hum and drive pitch from progress. Fade it when charging stops. |
| Game over, victory, UI | Descending arcade synth for loss, a short resolved synth-brass fanfare for victory, and a soft dry plastic tick for menus. | Check the result stings against boss death and test frequent button presses. |

**Iteration to record.** The first dash generations did not work for the developer. The revised prompt described the instant of launch and removed the charge and impact from the clip. A separate problem was repeated boss pain audio during multishot. The proposed fix combined a short, low jelly impact with a gameplay cooldown. Record the raw take and the in-game result if available. Label the cooldown as a proposed setting until it is implemented and tested.

### Suno — gameplay and boss loops

Use **Custom** and turn on **Instrumental**. Paste the style direction into the style field. Generate alternatives and compare them during actual gameplay. The reference MP3, *Wednesday Morning Bonk It's 9AM* from the MEGABONK OST, was used to discuss tempo and energy. Signal analysis found a pulse near **143 BPM**, also countable around **72 BPM**. The first prompt's 112 BPM was an estimate and was revised after the analysis. The instrument choices below are creative directions. [Suno Custom Mode](https://help.suno.com/en/articles/3197377)

**Regular gameplay**

```text
Instrumental retro arcade funk for a low-poly survivor game. Around 143 BPM with a relaxed half-time bounce. Springy syncopated bass, punchy dry drums, bright electric-key stabs, and a short playful synth hook. Start on the groove, use small drum variations, and return to the opening bass and drum pattern. Leave room for weapon and pickup sounds. No vocals, long intro, or fade-out.
```

Other explored directions were PS1-style jungle with chopped breaks, cartoon surf rock with guitar and organ, and industrial arcade techno for a heavier boss fight.

**Slime boss**

```text
Instrumental dark arcade funk for a giant slime boss, around 146 BPM. Heavy half-time snare, tight breakbeat fills, thick rubbery bass in a minor key, a sly descending riff, and short detuned organ stabs. Tense and sinister with some arcade swagger. Start on the groove and leave gaps for the boss windup and dash cues. Repeat a 16-bar phrase and return cleanly to the opening riff. No vocals, long intro, or fade-out.
```

The first boss direction was 155 BPM. The revision made it slightly slower and more sinister in response to the developer's feedback. In an audio editor, find a steady 16- or 32-bar phrase, cut from a downbeat to just before the matching downbeat, and listen to at least two repeats. Fix the seam before importing. Preview the boss theme entering after the arrival sting and make sure the windup stays audible over the music.

## Reproduction prompt

This is an adapted prompt for this lesson, not a verbatim historical exchange.

```text
Read CLAUDE.md and inspect the existing checkout before editing. Inspect existing audio slots and the music subsystem. Reuse event-driven playback, duck ownership, pause-safe music, and loop behavior. Preserve boss/run logic and all creature presentation. Preserve the Module 2 creature presentation and all unrelated systems. Report actual changed files and verification; do not invent completed tests.
```

## Recording script and shot list

Raw media stays outside Git. Keep the file names below unchanged.

### Setup

- Record system audio with the screen; Editor volume up, other apps muted.
- In every PIE clip, open **PlayGame1** and run `GrantMoney.PlayerHealth 100000` first.
- Don't save any asset you tick or change just for a shot.

| File | What to record |
|---|---|
| `01a-SCRUM-40-Audio-ScriptDocumentation.png` | ElevenLabs **Sound Effects** with one prompt from the table above (e.g. the XP "one tiny glass plink") and its generated takes listed. |
| `01b-SCRUM-40-Audio-ScriptDocumentation.png` | The Content Browser at `Content/Sound` with its folders, and `Pickups/XP_Pickup` visible. |
| `01c-SCRUM-40-Audio-ScriptDocumentation.png` | `XpOrbPickup.cpp` showing the `CollectSound = GrantMoneyAudio::DefaultSound(...)` line. |
| `01d-SCRUM-40-Audio-ScriptDocumentation.png` | `BP_SlimeEnemy` → Class Defaults, **Enemy\|Audio** expanded: Hit Sound, Death Sound. |
| `01e-SCRUM-40-Audio-ScriptDocumentation.png` | `BP_GrantMoneyGameMode` → Class Defaults, **Audio** expanded: Main Music, Victory Sound, Game Over Sound. |
| `02-SCRUM-40-Audio-ScriptDocumentation.mp4` | About 20 s of normal combat with the weapon on normal damage: orb fire, slime hits and deaths, XP pickups. Optionally `GrantMoney.GiveXp 25` and pick **Projectile Count** for rapid volleys, and `GrantMoney.SkipToBoss` for 10 s of hits on the boss. |
| `03-SCRUM-40-Audio-ScriptDocumentation.mp4` | Cut between: Escape (music dips but keeps playing) and Resume; `GrantMoney.GiveXp 10` (same duck on the level-up screen); a totem charge where the sound follows the bar, stops when you step out at half and resumes, then the finish chime; and `GrantMoney.SkipToBoss` with the music fading, the arrival sting and the boss theme fading in. |
| `03a-SCRUM-40-Audio-ScriptDocumentation.png` | Only if the totem is silent: `BP_RewardTotem` → Class Defaults, **Totem\|Feedback** showing **Charge Sound** and **Activation Sound**. |
| `04a-SCRUM-40-Audio-ScriptDocumentation.png` | Suno in **Custom** mode with **Instrumental** on, the "Regular gameplay" style prompt pasted and the generated versions listed. |
| `04b-SCRUM-40-Audio-ScriptDocumentation.png` | `Content/Sound/Music/Main_Theme` opened, the **Looping** tick box ticked in Details. |
| `04-SCRUM-40-Audio-ScriptDocumentation.mp4` | Play `Main_Theme` from ~10 s before the end through the seam back into the start at least once, with system audio recorded. |

## Verification handoff

Preserve the original reported Audio 4/4, Rewards.Totem 21/21, and boss integration checks as historical results, not fresh runs. Check actual timing, mix, pause, totem resume, and loop seams in the editor. Final boss-intro/run-end integration is verified again in Sprint 3.

No fresh code, build, test, packaging, or on-screen verification was performed by this documentation reorganization. Record Pass / Fail / Not run and the checkout used. Historical test totals in excerpts apply only to their original milestone.
