# SCRUM-46 / SCRUM-42 / SCRUM-34 / SCRUM-41 / SCRUM-47 – Vertical Slice Polish: Real Slimes, Squish and Sound
## Module 3 Sprint 1 – Development and Recording Guide (combined milestone)

This guide covers the last pass on the vertical slice before it is shown as an early build. The slime
enemies stop being engine spheres and become a textured Meshy model; slimes and the boss squash and stretch
as they move; the boss's first dash aims straight at the player; the whole run gets sound (music, combat,
pickups, UI, boss intro and theme) with the music ducking under menus and charging totems; and the
shrine/totem glow that never ended is removed.

- **Part A:** change report
- **Part B:** developer implementation guide
- **Part C:** AI workflow log
- **Part D:** video voice-over script
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written on branch `SCRUM-Slime-Placeholder` and are **not committed
yet** (read from `git status`). Every targeted test run in the session passed after fixes: slime squish 2/2,
boss slime 11/11, boss 25/25, audio 4/4, totems 21/21 and then 22/22. The full suite was not run. The
developer did all asset, material and Blueprint work in the Editor and gave general approval as the session
went along ("This looks really good", "It looks great now", "everything else is working great"), but most
of the AI's itemised yes/no quizzes have no recorded answers in the transcript. Those items are listed as
**Pending** in §9.

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading the project's source or git status. Not a test. |
| Compiled | UnrealBuildTool finished with `Result: Succeeded`. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world. |
| Developer reported | The developer played it in the Editor and said what they saw. |
| Developer did | An Editor step (import, material, Blueprint) the developer carried out and described. |

---

## Jira

The developer filed this session under SCRUM-46, SCRUM-42, SCRUM-34, SCRUM-41 and SCRUM-47. The ticket
texts were not given in the session. The project's `Module3-VerticalSlice-AI-Workflow-and-Recording-Guide.md`
describes this group as "Assemble the single level, verify win/loss/restart, package for Windows, and
prepare course material", and lists "replace visual placeholders and integrate combat, reward, boss, and
menu audio" under SCRUM-30/40. Check the Jira descriptions and adjust this table before recording.

| Goal in this session | Met by | Evidence |
|---|---|---|
| Replace the sphere placeholder with the textured slime model | Developer imported the Meshy model (FBX, then GLB) and built `BP_SlimeEnemy` and `BP_EnemySpawner`; no C++ change was needed because `PlaceholderMesh` was already exposed | Developer did / reported |
| Slimes lightly squish while walking, cheaply | `ASlimeEnemy` squash-and-stretch on `PlaceholderMesh`, base held on the floor, random phase, eased in and out | `Run.Slime.SquishPose`, `Run.Slime.SquishDefaults`; developer reported "looks really good" |
| Custom boss mesh spawns at the boss phase and squishes | `BP_BossSlime` → `BP_BossEncounter` → game mode; boss squashes during the windup and stretches during the dash | `Boss.Slime.BodySquashesInWindupAndStretchesInLunge`; developer reported "Looks good" |
| First dash aims directly at the player | `FirstDashLeadStrength` (default 0); later dashes keep `LungeLeadStrength` | `Boss.Slime.FirstDashAimsDirectlyLaterDashesLead`; developer reported "It looks great now" |
| Sound for the vertical slice | Sound slots on each class, defaulting to the developer's files in `Content/Sound` | `Audio.DefaultSlotsPointAtRealAssets`, `Audio.EmptySlotsAreSilentAndSafe`; developer reported in general |
| Music ducks under pause, level-up and charging totems | `UGrantMoneyAudioSubsystem` duck sources; music plays as a UI sound so it keeps playing while paused | `Audio.MusicDuckHeldBySourcesUntilAllRelease`; PIE pending |
| Totem charge sound follows the bar | Sound position = bar fill × `ChargeSeconds`; stops on step-off, resumes at the matching point | `Audio.TotemChargeSoundFollowsTheBar`; PIE pending |
| Boss intro, then boss theme | Level music fades out, intro plays at 1.3×, boss theme fades in when it ends | Boss 25/25 and Audio 4/4; developer reported working |
| Music loops | Subsystem restarts the track when it ends | Audio 4/4; PIE pending |
| No permanent glow from shrines | `bShowAura = false` on the default totem reward and the random pool | `Rewards.Totem.PermanentRewardsDoNotGlowOnThePlayer`; PIE pending |

---

# Part A – Change Report

## Milestone Summary

No new gameplay rules: this pass makes the existing slice look and sound like a game. Slime visuals are
Blueprint children of the C++ enemies, so artists can swap meshes and materials without code. A small,
cheap squash-and-stretch makes the static meshes feel alive, and the boss reuses it to show its charge-up
and dash. Every sound is a slot on the class that owns the moment (enemy, player, weapon, pickup, UI,
boss, totem, game mode) and defaults to the developer's file, so it plays with no Blueprint setup. One
audio subsystem owns the music, its ducking and its looping.

## Files Created

| File | Purpose |
|---|---|
| `Public/GrantMoneyAudio.h` / `Private/GrantMoneyAudio.cpp` | Small helpers: load a slot's sound, play 2D (also while paused), play at a location, start a fading music component. |
| `Public/GrantMoneyAudioSubsystem.h` / `Private/GrantMoneyAudioSubsystem.cpp` | World subsystem that owns the music: `PlayMusic` with crossfade, `AcquireMusicDuck` / `ReleaseMusicDuck` (sources don't stack, forgotten sources are dropped), restart-on-finish looping. |
| `Private/AudioTests.cpp` | 4 tests: default paths resolve, empty slots are safe, totem sound time, duck held until all sources release. |
| `Private/SlimeSquishTests.cpp` | 2 tests: squish pose maths (base held) and defaults. |

## Files Modified

| File | Change |
|---|---|
| `Public/SlimeEnemy.h` / `.cpp` | Squish: `bSquishWhileMoving`, `SquishAmount` (0.1), `SquishFrequency` (1.5 Hz), `SquishBlendSpeed` (4); `ComputeSquishPose` / `ComputeSwingPose`; `GetSquishOverride` hook for subclasses; random starting phase. |
| `Public/BossSlimeEnemy.h` / `.cpp` | Uses the squish (it was off for the boss at first); `WindupSquash` (0.3) and `LungeStretch` (0.25) through `GetSquishOverride`, replacing the old telegraph swell; `FirstDashLeadStrength` (0); windup and dash sound slots. |
| `Private/BossSlimeEnemyTests.cpp` | New squash/stretch and first-dash tests; the older lead-strength test now sets the first-dash value explicitly. |
| `Public/BossEncounter.h` / `.cpp` | Boss audio: arrival sound at `ArrivalSoundVolume` 1.3, `BossMusic` (`SlimeBossTheme`), `LevelMusicFadeOutSeconds` 0.4, `BossMusicFadeInSeconds` 1.0; `StartBossAudio` / `StartBossMusic`. |
| `Public/GrantMoneyGameMode.h` / `.cpp` | Main music, Victory and Game Over sounds, `MusicFadeSeconds` 1.5, `MusicDuckVolume` 0.6, `MusicDuckFadeSeconds` 0.4. An earlier Boss Music slot here was removed in favour of the encounter's. |
| `Public/EnemyBase.h` / `.cpp` | Hit and death sounds (hit only while still alive). |
| `Public/GrantMoneyPlayerCharacter.h` / `.cpp` | Hurt sound (only while still alive) and level-up sound. |
| `Public/StarterWeaponComponent.h` / `.cpp` | Fire sound for every orb, including each orb of a volley. |
| `Public/XpOrbPickup.h` / `.cpp` | Collect sound. |
| `Public/PauseMenuWidget.h` / `.cpp`, `Public/LevelUpWidget.h` / `.cpp`, `Public/GameOverWidget.h` / `.cpp` | Button click sounds; pause menu and level-up hold a music duck while on screen (released in `NativeDestruct`). |
| `Public/RewardTotem.h` / `.cpp` | Charge sound that follows the bar (`ComputeChargeSoundTime`), music duck while filling, activation sound; default reward `bShowAura = false`. |
| `Private/RewardTotemSpawner.cpp` | Random pool rewards `bShowAura = false`. |
| `Private/RewardTotemTests.cpp` | New no-glow test; the aura test now turns the aura on for its timed reward. |

**Editor-side (developer):** `Content/Characters/Slime/` (Meshy meshes, textures, materials, `BP_SlimeEnemy`,
`Boss/`), `Content/Sound/` (15 assigned sounds plus `TotemCharge` and `TotemFinish`), and Blueprints
`BP_EnemySpawner`, `BP_BossEncounter`, `BP_RewardTotem`, `BP_RewardTotemSpawner`; `BP_GrantMoneyGameMode`
modified.

---

# Part B – Developer Implementation Guide

## 1. Prerequisites

- Unreal Engine 5.8, Editor **closed** whenever the AI builds (builds hit a locked DLL several times in this session).
- The boss, totem, HUD and pause/level-up screens from earlier tickets.
- Art and audio: a textured slime model (Meshy export), a boss model, and the sound files.

## 2. Architecture Overview

```
Visuals (no C++ needed for the swap)
  ASlimeEnemy::PlaceholderMesh ← BP_SlimeEnemy sets mesh, material, scale, Z offset
  AEnemySpawner::EnemyClass    ← BP_EnemySpawner (or the placed spawner) = BP_SlimeEnemy
  ABossEncounter::BossClass    ← BP_BossEncounter = BP_BossSlime;  game mode BossEncounterClass = BP_BossEncounter

Squish (per slime, per frame while walking: one transform on one mesh)
  ASlimeEnemy::UpdateSquish → ComputeSquishPose (height ± SquishAmount, width compensates, base held)
  ABossSlimeEnemy::GetSquishOverride → windup: flatten up to WindupSquash; dash: stretch LungeStretch

Audio
  class sound slots (TSoftObjectPtr, default "/Game/Sound/...") → GrantMoneyAudio helpers
  UGrantMoneyAudioSubsystem
     PlayMusic(Main_Theme) at level start ─boss spawns→ fade out, intro ×1.3, then SlimeBossTheme
     duck sources: pause menu, level-up screen, each filling totem → music at 0.6, fade 0.4 s
     music plays as a UI sound (keeps playing while paused); restarts itself when it finishes
  ARewardTotem charge sound: time = fill × ChargeSeconds; stop on step-off, resume at matching time
```

## 3. AI-Assisted Planning

### AI Prompt
The developer's testing and verification rules, then: "I have a Slime FBX that is textured, can you walk me
through and help me place them as the main slime enemy? Starting where do I place the 3d file and texture?"
Later requests in the same chat are in §5.

### Expected AI Output
Editor walkthroughs for the binary steps (import, materials, Blueprints), C++ only where the code had to
change, and yes/no quizzes for everything visual or audible.

### Human Review
- The developer did every import, material and Blueprint step, and switched from FBX to GLB when that gave a
  correctly textured mesh in one go.
- The developer chose all eleven sound categories and per-class sound slots in a quiz.
- The developer specified the duck behaviour, the bar-following totem sound and the boss intro sequence.

## 4. Step-by-Step Implementation

### Step 1 – Check the code before giving steps
The AI read `SlimeEnemy.h` and the existing content layout and found that `PlaceholderMesh` was already
exposed, and that emergence reads the mesh's rest scale and bounds at runtime. So a mesh swap needed no
C++ change.

### Step 2 – Import and material (developer)
Import through the Content Browser, not by copying files. Texture settings: colour sRGB on; normal map
**Normalmap** compression; metallic and roughness sRGB off with **Masks** compression. Material `M_Slime`
with a `Tint` VectorParameter multiplied into Base Color. The developer's files went to
`Content/Characters/Slime`, and a GLB import produced the textured mesh and material.

### Step 3 – Blueprints so the spawner uses the model (developer)
`BP_SlimeEnemy` (parent `SlimeEnemy`): set `PlaceholderMesh` to the mesh, then scale to about 60 cm and
Z −30 if the pivot is at the bottom. `BP_EnemySpawner` (parent `EnemySpawner`): **Enemy Class** =
`BP_SlimeEnemy`. The AI pointed out that a spawner Blueprint only takes effect if it is placed in the level
or set as **Enemy Spawner Class** on `BP_GrantMoneyGameMode`.

### Step 4 – Squish
`ASlimeEnemy` changes the mesh scale each frame while walking: height ±10% and width the opposite way, so
the volume roughly holds, with the bottom kept on the floor. It starts at a random phase so a crowd doesn't
pulse together, and eases in and out as the slime starts and stops. It doesn't interfere with emergence.

### Step 5 – Boss mesh, boss squish (developer + AI)
The AI moved the boss onto the same squish and replaced the old telegraph swell with `GetSquishOverride`:
the boss flattens during the windup and springs tall during each dash. Developer steps: `BP_BossSlime`
(about 180 cm, Z −90), `BP_BossEncounter` (**Boss Class** = `BP_BossSlime`), game mode **Boss Encounter
Class** = `BP_BossEncounter`.

### Step 6 – Emissive material takeover
The boss forced its own emissive material. Fix (developer, no code): clear **Body Material Base** on
`BP_BossSlime` so the code copies the mesh's own material instead. The Output Log then warns that there's
no colour parameter, which means the red windup flash won't show. Developer: "Looks good actually."

### Step 7 – First dash
The developer saw the first dash miss and the rest land. Cause (AI): the aim is locked when the windup
starts. The first windup is 1 s against 0.25 s for later dashes, so its lead predicted a full second
ahead. Fix: `FirstDashLeadStrength` (default 0) aims the first dash straight at the player.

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

### Step 13 – Shrine glow
Shrine rewards are permanent (SCRUM-39), and the aura lasts as long as its effect, so the player glowed for
the whole run. `bShowAura` is now off on the default totem reward and on every reward in the random pool.
The aura still works for timed effects that turn it on.

## 5. AI Prompts by Stage

| Stage | Prompt (developer) |
|---|---|
| Model | "I have a Slime FBX that is textured, can you walk me through and help me place them as the main slime enemy?" |
| Spawner | "How can I set the new ... textured mesh to the one that spawns" |
| Squish | "Is there any way we can have the slimes lightly squish as they walk? ... or would that cost a lot of performance?" |
| Boss | "Cannot figure out how to change the spawner to have him spawn when the boss phase starts ... squishes down when he is charging up his move then expands as he moves forward" |
| Material | "How do I disable the emissive light material that takes over?" |
| First dash | "Can you make the first dash just directly target the player instead and the rest do the normal leading behavior" |
| Sound | "I am just missing sound at the moment for my vertical slice", then "I named them obvious names so help me apply these sounds?" |
| Duck and totem | "When a level up screen or pause menu is up or a totem is charging the sound volume of the background music will go down slightly ... if you stop it will basically rewind the sound to the point of wherever it is" |
| Boss music | "When the boss appears stopping the music and playing slightly louder than the other sounds the boss entry noise then start the boss theme music" |
| Loop | "I noticed the background music doesn't loop?" |
| Glow | "When I take a shrine I start to glow and never stop, can you remove the glow" |

## 6. Common Mistakes

### 6.1 A spawner Blueprint that nothing uses
A child `BP_EnemySpawner` with the new **Enemy Class** does nothing unless it's placed in the level or set as
the game mode's **Enemy Spawner Class**. The same goes for the boss: `BP_BossEncounter` must be set on the
game mode, and a placed `BossEncounter` overrides it.

### 6.2 Code-set materials override your art
The boss code applied its own emissive material and threw away the textured one. Clearing **Body Material
Base** fixes that, at the cost of the red windup flash until the material has a colour parameter matching
**Color Parameter Name**.

### 6.3 A long windup makes lead aim a guess
Leading a target one second ahead is unreliable, so make the lead strength depend on how far ahead it
predicts.

### 6.4 Paused game, silent music
Ducking music during a paused menu needs the music to keep playing while paused. Unreal pauses ordinary
sounds, so the duck would have been silence. The AI found this when the developer asked whether the music
gets quieter on level-up, before the developer had reported a problem.

### 6.5 Looping is an asset flag
The AI told the developer to tick **Looping**, but the code relied on the asset flag and played the track
once when it wasn't set. The subsystem now restarts the track itself.

### 6.6 Permanent effects plus auras
A visual tied to an effect's lifetime is permanent when the effect is permanent. Turn the aura off for
permanent rewards.

### 6.7 Editing slips during the session
- A header edit dropped a line (first audio build, exit code 2), and the same mistake happened twice.
- The duck test first failed (exit code 1). The fix replaced the plain `UObject` test sources with
  `UDamageType` objects through a PowerShell regex edit.
- The shrine-glow change failed the totem tests once (exit code 1) because an older aura test relied on the
  aura being on. That test now turns the aura on for its own timed reward.
- A search for an engine source file failed because the path doesn't exist in the installed engine.
- Several builds hit a locked DLL because the Editor was open.

## 6A. Designer Setup

| Where | What |
|---|---|
| `BP_SlimeEnemy` → **Slime\|Squish** | `Squish While Moving`, `Squish Amount` (0.1), `Squish Frequency` (1.5), `Squish Blend Speed` (4) |
| `BP_BossSlime` → **Boss\|Visual** | `Windup Squash` (0.3), `Lunge Stretch` (0.25), `Body Material Base` (cleared), `Color Parameter Name` |
| `BP_BossSlime` → **Boss\|Lunge** | `First Dash Lead Strength` (0), `Lunge Lead Strength` (0.6) |
| `BP_BossEncounter` → **Boss\|Audio** | `Arrival Sound Volume` (1.3), `Boss Music` (`SlimeBossTheme`), `Level Music Fade Out Seconds` (0.4), `Boss Music Fade In Seconds` (1.0) |
| `BP_GrantMoneyGameMode` → **Audio** | `Main Music`, `Victory Sound`, `Game Over Sound`, `Music Fade Seconds` (1.5), `Music Duck Volume` (0.6), `Music Duck Fade Seconds` (0.4) |
| `BP_RewardTotem` → **Totem\|Feedback** | `Charge Sound` (about 3 s, matching `ChargeSeconds`), `Activation Sound` (0.5 to 1.5 s). Not defaulted in code. |
| Sound Wave assets | Tick **Looping** on `Main_Theme` and `SlimeBossTheme` for a gapless loop; optionally add Concurrency (max about 4) to `SlimeHit` and `SlimeDeath` |
| Stat-boost pickup Blueprint | `Pickup Sound` (not defaulted) |

## 7. AI Workflow Notes

The AI asked for manual checks as yes/no quizzes. Several quizzes have no recorded answers; the developer
replied in general terms or moved on to the next request. Individual answers are not transcribed.

## 8. Known Limitations

- **No in-game volume slider.** Overall music volume is the Sound Wave's Volume. The developer declined a
  slider for now.
- **The totem drain is silent.** Unreal can't reverse a sound, so a reversed "rewind" asset would be needed.
- **The boss's red windup flash is gone** while Body Material Base is cleared, until the boss material has
  a matching colour parameter.
- **Code-driven looping may leave a gap** at the seam unless the asset's Looping flag is set.
- **Totem sounds aren't defaulted in code.** They depend on `BP_RewardTotem` being set up and used by the
  spawner.
- **Nothing is committed yet**, including the Editor assets.

## 9. Verification

### Performed

| Test | Action | Result | Kind |
|---|---|---|---|
| Slime squish | `--filter GrantMoney.Run.Slime` | 2/2 | Automation test |
| Boss squish | `Run.Slime`, then `--skip-build Boss.Slime` (after closing the Editor) | 2/2, 10/10 | Automation test |
| First dash | `Boss.Slime` | 11/11 | Automation test |
| Sound slots | `Audio`, `Boss.Slime`, `Run.Slime` (after fixing the dropped line and closing the Editor) | Passed | Automation test |
| Duck and totem sound | `Audio`, `Rewards.Totem` (after the test-source fix) | 4/4, 21/21 | Automation test |
| Music while paused | `Audio` (after closing the Editor) | 4/4 | Automation test |
| Boss intro and theme | `Audio`, `--skip-build Boss` | 4/4, 25/25 | Automation test |
| Music loop | `Audio` | 4/4 | Automation test |
| Shrine glow | `Rewards` (after updating the aura test) | 22/22 | Automation test |
| Textured slime in a Blueprint; spawner Blueprint set up | — | Done | Developer did |
| Slime squish | Play | "This looks really good for what it is" | Developer reported |
| Boss with its own material | Play | "Looks good actually" | Developer reported |
| First dash | Play | "It looks great now" | Developer reported |
| Sound, ducking and boss music overall | Play | "Everything else is working great and I genuinely love it so far" (apart from the music not looping) | Developer reported |

### Pending (developer, in the Editor)

| Item | Why |
|---|---|
| Slime base on the floor, size matches the capsule, faces its direction of travel, rises from the ground | Quiz asked; no itemised answer |
| Crowd squish out of sync; squish stops when slimes reach the player | Quiz asked; no itemised answer |
| Boss sinks during the windup and stretches during the dash | Covered only by "Looks good" |
| Each sound plays at the right moment (fire, hit, death, XP, hurt, level-up, boss windup and dash, stings, clicks) | Covered only by the general "working great" |
| Totem charge sound resumes at the bar's position; music ducks while charging | Totem sounds still needed assigning on `BP_RewardTotem` when the AI last mentioned them |
| Music loops (main and boss), and the seam is acceptable | Fix made after the developer's last answer |
| No glow on the player after a shrine, and the buff still applies | Fix made at the end of the session |

## 10. Extension Ideas

- A Sound Class and Sound Mix with an in-game music and SFX volume slider.
- A reversed "rewind" sound when stepping off a charging totem.
- Restore the boss's red windup flash by adding a `Tint` parameter to its material.
- Concurrency limits for crowd sounds.
- A rigged slime with authored animation, if the code-driven squish stops being enough.

## 11. Source-Control Checkpoint

| Item | Value |
|---|---|
| Jira | SCRUM-46, SCRUM-42, SCRUM-34, SCRUM-41, SCRUM-47 (as filed by the developer) |
| Branch | `SCRUM-Slime-Placeholder` |
| Commit | None yet: 27 modified source files, 6 new source files, and new content under `Characters/Slime`, `Sound` and `Blueprints` |

Before committing, check `.gitattributes` / LFS for the new `.uasset` audio and mesh files, and leave out
the unrelated `__ExternalActors__` and `DefaultEditor.ini` changes unless they are intended.

---

# Part C – AI Workflow Log

**Tool:** Copilot (an AI assistant in VS Code), working on the repository on the developer's PC. It ran only
targeted tests and asked the developer to close the Editor before builds.

| # | Purpose | Prompt (developer) | Result | Decision | Verification |
|---|---|---|---|---|---|
| 1 | Model import | "Where do I place the 3d file and texture?" | Found `PlaceholderMesh` already exposed; gave import, texture and material steps; quiz on rig, textures and boss | Developer imported | Read from source |
| 2 | Files in place | "I made a folder under Content/Characters/Slime" | Listed the files on disk; material and `BP_SlimeEnemy` steps | Developer did | — |
| 3 | Spawn it | "How can I set the new ... textured mesh to the one that spawns" (after a GLB import) | Spawner Blueprint steps; warned that the game mode must point at it | Developer did | Developer reported |
| 4 | Squish | "Have the slimes lightly squish as they walk" | Squish on `ASlimeEnemy`, 2 tests | Accepted | 2/2; "looks really good" |
| 5 | Boss mesh and squish | Boss spawn and windup squash / dash stretch | `GetSquishOverride`, boss Blueprint and encounter steps | Accepted | 2/2, 10/10 |
| 6 | Emissive | "How do I disable the emissive light material" | Clear Body Material Base (no code) | Developer did | "Looks good actually" |
| 7 | First dash | "Make the first dash just directly target the player" | `FirstDashLeadStrength`; explained the 1 s lead problem | Accepted | 11/11; "It looks great now" |
| 8 | Sound scope | "I am just missing sound" | Quiz: all 11 categories, per-class slots | Developer decided | — |
| 9 | Sound wiring | "Help me apply these sounds? ... how long does the totem charge" | Slots defaulted to the developer's paths; path test; totem timing advice | Accepted | Passed after 2 build fixes |
| 10 | Duck and totem sound | Duck rules and the "rewind" totem sound | Audio subsystem, bar-following charge sound | Accepted | 4/4, 21/21 |
| 11 | Volume question | "Can I adjust the music?" | Listed the controls; offered a slider | Developer declined for now | — |
| 12 | Paused music | "Does the music get quieter in the level up screen?" | Found music would stop while paused; now a UI sound | Accepted | 4/4 |
| 13 | Boss music | Intro, then theme | Sequence in `ABossEncounter` | Accepted | 4/4, 25/25 |
| 14 | Loop | "The background music doesn't loop?" | Restart-on-finish in the subsystem | Accepted | 4/4 |
| 15 | Glow | "Remove the glow that attaches to the player for a shrine" | `bShowAura = false` for totem rewards; new test | Accepted | 22/22 |

**Where AI helped most:** checking the code before giving Editor steps (no C++ needed for the slime swap),
explaining the first-dash miss, and spotting the paused-music problem before the developer heard it.

**Where it needed a human:** every import, material and Blueprint, the choice of sounds and how they should
behave, and judging the look and sound.

---

# Part D – Video Voice-Over Script

## Opening
**SAY:** "The slice plays well, but it still looks like grey balls and sounds like nothing. This pass fixes
both."

## Acceptance Criteria
**SAY:** "Real slime models, a bit of squish, a fairer boss dash, and a full set of sounds, with music that
gets out of the way when something important happens."

## Engineering Principle
**SAY:** "Keep the art in Blueprints and the behaviour in C++. Swapping a model shouldn't need code, and
every sound slot already knows where its file lives."

## Step-by-Step Demonstration

### 1. The model
- **SAY:** "The AI checked the code first: the mesh was already exposed, so this is all Editor work."
- **DO:** import, set up the textures, create `BP_SlimeEnemy`, point the spawner at it. *(media 02–04)*

### 2. Squish
- **SAY:** "One transform per slime per frame. Taller and thinner, then flatter and wider, with its base
  kept on the floor."
- **SHOW:** a crowd chasing out of sync. *(media 05)*

### 3. The boss
- **SAY:** "The boss reuses the squish to telegraph: it flattens while charging up, then springs forward."
- **SHOW:** a windup and a dash combo. *(media 06)*

### 4. The first dash
- **SAY:** "Leading a target a whole second ahead is guessing. Now the first dash aims straight at you."
- **SHOW:** before and after, if captured. *(media 07)*

### 5. Sound
- **SAY:** "Every class has its sound slots, already pointing at our files. One subsystem owns the music."
- **SHOW:** a fight with sound; pause and level-up ducking; a totem charge resuming where the bar is; the
  boss intro into the boss theme. *(media 08–11)*

## Common Mistakes
**SAY:** "Unreal pauses sounds when the game pauses, so ducked menu music would have gone silent. And a
glow tied to a permanent buff glows forever."

## Verification Checkpoint
**SAY:** "Tests cover the maths, the file paths and the duck rules. How it looks and sounds is judged in
play."

## Next Milestone
**SAY:** "Package it and show the early build."

---

# Media Capture List

Store under `Media/SCRUM-46-42-34-41-47/` (outside the repository). Only record what actually happens.

| # | File | Type | Show | Proves |
|---|---|---|---|---|
| 01 | `01-branch.png` | Screenshot | `git branch --show-current` | Branch |
| 02 | `02-texture-settings.png` | Screenshot | Normal map compression; roughness/metallic with sRGB off | Import settings |
| 03 | `03-bp-slime.png` | Screenshot | `BP_SlimeEnemy` with the mesh on `PlaceholderMesh` and the capsule | Mesh swap |
| 04 | `04-spawner-class.png` | Screenshot | `BP_EnemySpawner` Enemy Class and game mode Enemy Spawner Class | Spawner wiring |
| 05 | `05-slime-squish.mp4` | Clip | Crowd of textured slimes squishing out of sync | Squish |
| 06 | `06-boss-windup-dash.mp4` | Clip | Boss flattening, then stretching through a combo | Boss squash/stretch |
| 07 | `07-first-dash.mp4` | Clip | First dash straight at the player, later dashes leading | First dash |
| 08 | `08-combat-audio.mp4` | Clip | Fire, hits, deaths, XP, hurt | Sound slots |
| 09 | `09-duck.mp4` | Clip | Music dipping for pause and level-up | Ducking |
| 10 | `10-totem-sound.mp4` | Clip | Charging, stepping off, stepping back on | Bar-following sound |
| 11 | `11-boss-music.mp4` | Clip | Boss arrival: fade out, intro, boss theme | Boss audio |
| 12 | `12-tests.png` | Screenshot | Audio, Boss and Rewards test output | Tests green |
