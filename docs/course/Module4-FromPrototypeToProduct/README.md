# Module 4: From Prototype to Product

Module 4 turns the Module 3 vertical slice into a first full demo: more enemy types, hilly terrain,
three themed levels joined by a portal, a dash and a jump, more attacks, a player model slot and a
main menu.

The Jira keys below are placeholders (`SCRUM-X1` … `SCRUM-X13`). They will be renamed to the real keys
once the Jira issues exist. All work is on the single `Module4` branch, one commit (or a few) per
feature.

## Features and build order

| Key | Feature | Guide |
|---|---|---|
| SCRUM-X1 | Player movement: jump, dash and momentum slide | `Sprint1/SCRUM-X1-JumpAndDash-ScriptDocumentation.md` |
| SCRUM-X2 | Terrain: blocky hills from a seed, and the experimental Highlands map | `Sprint1/SCRUM-X2-Terrain-ScriptDocumentation.md` |
| SCRUM-X3 | Enemy roster: Brute, Flyer, Spitter, Archer (plus the existing Slime) | `Sprint2/SCRUM-X3-EnemyRoster-ScriptDocumentation.md` |
| SCRUM-X4 | Combat variety: new attacks offered through upgrades | `Sprint2/SCRUM-X4-CombatVariety-ScriptDocumentation.md` |
| SCRUM-X5 | Three levels (Grassy Plains, Desert, Hell) and the charge-up portal between them | `Sprint3/SCRUM-X5-LevelsAndPortal-ScriptDocumentation.md` |
| SCRUM-X6 | Main menu | `Sprint3/SCRUM-X6-MainMenu-ScriptDocumentation.md` |
| SCRUM-X7 | Player character model slot | `Sprint3/SCRUM-X7-PlayerModel-ScriptDocumentation.md` |
| SCRUM-X8 | Module 4 wrap-up: full shot list and handoff | `Module4-ShotList.md` |
| SCRUM-X9 | Boss attacks: the splitting slam, and the sky fall with its mini slimes | `Sprint3/SCRUM-X9-BossAttacks-ScriptDocumentation.md` |
| SCRUM-X10 | Totem powerups: the choice menu of a charged totem | `Sprint3/SCRUM-X10-TotemPowerups-ScriptDocumentation.md` |
| SCRUM-X11 | Environment assets: trees, rocks, ruins and grass | `Sprint3/SCRUM-X11-EnvironmentAssets-ScriptDocumentation.md` |
| SCRUM-X12 | Stylized terrain material: the forest ground | `Sprint3/SCRUM-X12-TerrainMaterial-ScriptDocumentation.md` |
| SCRUM-X13 | Dark wizard with fireballs, and the main character | `Sprint3/SCRUM-X13-Characters-ScriptDocumentation.md` |

The order matters: the jump exists before the terrain that needs it, the terrain exists before the
flying enemy and the levels that use it, and the levels exist before the menu that picks one.

## Design decisions (agreed with the developer, December 2026)

### Terrain (SCRUM-X2)
- Heights are generated in C++ from a seed, one integer height step per map cell, and drawn as stacked
  blocks (Megabonk-style plateaus, cliffs and ramps). No map-editor work and no new assets.
- The flat TileGen pipeline (`FMapArrays`, `ATileMapRenderer`) stays as it is. Terrain is an optional
  layer on top; a level with no terrain behaves exactly as in Module 3.
- Gameplay code asks one place for "ground height at this XY"; nothing outside the terrain code knows
  how heights are stored.
- The player crosses terrain by walking ramps and jumping one step; enemies use the existing climbing.
- The boundary wall and the `GrantMoney.NoEnemyClimb` tag keep working on raised ground.

### Enemy roster (SCRUM-X3)
Five enemy types in total. All use placeholder engine shapes until models are imported.

| Enemy | Behaviour |
|---|---|
| Slime (exists) | Approaches and slides toward the player; contact damage. |
| Brute | Slow and tough. Leaps at the player and slams down; the slam knocks the player back and does no damage. Its landing circle follows the player at 60% of their starting speed. |
| Flyer | Approaches quickly through the air, ignores terrain, dies quickly. |
| Spitter | Lobs a shot that lands on a red ground circle. The circle fills with red, then the area takes damage. It aims at where the player stands. |
| Archer | Keeps its distance and fires straight arrows the player has to sidestep. |

### Levels and portal (SCRUM-X5)
- A run is three levels in order: **Grassy Plains** (the existing starter map), **Desert**, **Hell**.
  Hell's boss ends the run with Victory.
- On levels 1 and 2, killing the boss opens a **portal** (a swirling vortex) with a charging zone.
  The player stands in the zone to charge it. Stepping out drains the charge very slowly. Enemies swarm
  the player while it charges. At full charge the player goes through to the next level.
- The player's level, XP, upgrades, permanent buffs and stats carry over between levels in one run and
  reset on Restart.
- Every level starts with slimes and adds one enemy type every two minutes, in a random order each run.
  Enemies left far behind sink into the ground and come up near the player (SCRUM-X3 guide, last section).
- Every level lasts ten minutes and gets harder the whole way (SCRUM-X5 guide, section 4 update).
- All levels load the same map file. A level definition (theme colours, layout, terrain seed, enemy
  mix, run length) decides what gets built. The experimental **Highlands** map is a fourth definition
  outside the campaign, reachable from the main menu.
- As built: pressing Play with nothing chosen starts the campaign on Grassy Plains, so the Plains boss
  now opens the portal instead of showing Victory. `GrantMoney.SingleLevel Plains` (in code,
  `UGrantMoneyCampaign::StartSingleLevel`) plays one level on its own with the Module 3 ending, for
  re-recording Module 3 material and for the menu's level select.

### Main menu (SCRUM-X6)
- Built in C++ (no widget Blueprint needed): Play, level select (including Highlands), Quit.
- Shown at game start in the same map file, before the run starts.

### Player model (SCRUM-X7)
- The AI cannot make or import a model. The code provides the slot, the animation hooks for jump and
  dash, and exact Editor steps; the developer imports the model.

## What only the developer can do
- Import models, textures, sounds and animations (Meshy, Suno, ElevenLabs) and assign them.
- Create or edit `.uasset` / `.umap` files, unless a guide step says the AI did it on request.
- Play the game: every feature's guide lists yes/no checks for things automated tests can't see.
- Record the media in each guide's capture tables.
