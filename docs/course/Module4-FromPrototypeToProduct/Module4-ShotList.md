# Module 4: shot list

Every shot from the eleven Module 4 guides' `| File | What to record |` tables, in one checklist. Each item is the guide's own text; the guide has the full context, the tunable values and the yes/no play checks. Only record; the voice-over is written later.

The 43 code screenshots (the `02a`, `02b` … items) are already rendered and saved in their folders, so they are not listed here, except the ones for the December additions (the slide, the ten-minute run, SCRUM-X9 and SCRUM-X10), which still have to be made. 164 items remain.

The Jira keys are placeholders (`SCRUM-X1` … `SCRUM-X13`) until the real issues exist. **Save to** is relative to `C:\Dev\Media\Module4\`.

## Before you record (applies to everything)

- **Nothing in Module 4 has been played yet.** Every feature passed its automated tests (401 in total), but looks, feel and balance are unverified. Work through each guide's yes/no checks (section 10) before recording it; if something is broken, report it rather than recording around it.
- **Main menu:** Play now opens the main menu first. For every guide except SCRUM-X6, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box before pressing Play. It lasts until the Editor closes; `0` turns the menu back on.
- **Campaign:** a plain Play is the three-level campaign, so the Plains boss opens the portal instead of Victory. `GrantMoney.SingleLevel Plains` gives the Module 3 ending. This also applies when re-recording Module 3 material.
- **Window:** record at 1920×1080 with the Output Log docked. Keep raw video out of Git. Record only what actually happens.
- **Don't save the map** or any asset changed only for a shot. Everything changed during Play resets when Play stops.
- **Placeholders:** new enemies, attacks, the portal and terrain use plain engine shapes, and every new sound slot is empty. Record them as they are, or assign assets first (each guide's section 6A says where).
- **Screenshots vs. video:** `.png` items are single screenshots (code, Details panels, AI prompts and replies); `.mp4` items need motion.

### Console commands added in Module 4 (press backtick in Play)

| Command | Effect |
|---|---|
| `GrantMoney.SkipMainMenu <0|1>` | Skip the main menu on Play (type in the Editor Cmd box before Play) |
| `GrantMoney.MainMenu` | Return to the main menu with a fresh run |
| `GrantMoney.JumpHeight <cm> [gravityScale]` | Set the jump (default `160 2.5`) |
| `GrantMoney.DashCooldown <s>` / `DashDistance <cm> [s]` / `DashCharges <n> [airDashes]` | Tune the dash |
| `GrantMoney.Highlands [seed]` | Load the experimental hills map |
| `GrantMoney.SetLevel <Plains|Desert|Hell|Highlands>` | Start a run on that level |
| `GrantMoney.SingleLevel <id>` | Play one level alone (boss death = Victory) |
| `GrantMoney.TerrainSeed <seed>` / `GrantMoney.Hills <0|1>` | New terrain seed / hills on any level |
| `GrantMoney.TerrainHeights [seconds]` | Draw each cell's height number |
| `GrantMoney.SpawnEnemy <Slime|Brute|Flyer|Spitter|Archer> [count] [distance]` | Spawn enemies near the player |
| `GrantMoney.SpawnerEnabled <0|1>` / `GrantMoney.ClearEnemies` | Stop normal spawning / remove all enemies (clean arena) |
| `GrantMoney.SpawnerTime <s|-1>` / `GrantMoney.Swarm <0|1>` | Jump the roster clock / force swarm spawning |
| `GrantMoney.GiveUpgrade <id> [count]` | Apply an upgrade without a level-up (no arguments lists ids) |
| `GrantMoney.PlayerWeapon <0|1>` / `GrantMoney.StarterWeapon <0|1>` | All automatic attacks off/on / only the orb |
| `GrantMoney.CritChance <0..1> [mult]` / `GrantMoney.DamageNumbers <0|1>` | Force crits / toggle damage numbers |
| `GrantMoney.StartCampaign` / `NextLevel` / `CampaignStatus` | Campaign control (NextLevel carries progress) |
| `GrantMoney.BossSlam` / `GrantMoney.BossSkyFall` | The boss's splitting slam / its sky fall, without waiting |
| `GrantMoney.TotemOffer` | Open a charged totem's powerup menu |
| `GrantMoney.Scenery <props> [grass]` | Place the level's scenery again with these amounts (Highlands) |
| `GrantMoney.KillBoss` / `SpawnPortal` / `PortalCharge <0..1>` | Skip to the portal and its charge |
| `GrantMoney.LevelTwist <0|1>` / `GrantMoney.TwistNow` | Level twists off/on / fire one now |
| `GrantMoney.PlayerVisual <AssetPath|none>` | Swap the player's visual data asset |

The Module 3 commands (`PlayerHealth`, `DamageEnemies`, `DamagePlayer`, `GiveXp`, `SkipToBoss`, `BossHealth`, `GiveBuff`, `GiveTotemBuff`, `slomo`, `show collision`) still work. `PlayerHealth` is not carried between levels: retype it after each portal.

---

# Sprint 1

### SCRUM-X1: Jump and dash
Guide: `Sprint1/SCRUM-X1-JumpAndDash-ScriptDocumentation.md` · Save to: `Sprint1\SCRUM-X1\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000` so slimes do not end the take, except for shot 07.
- Don't use `GrantMoney.GiveXp` except in shot 09 (level-ups pause the game and cover the screen).
- To select the player during Play: **F8**, click the player in the Outliner; **F8** again to return.
- Don't save the map.

- [ ] `01a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — The **Plan**, **Jump** and **Dash** prompts from §8 in the AI chat.
- [ ] `01b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — The AI's reply listing the files it will touch and the pure-struct plan, if you have it.
- [ ] `03a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — During Play, F8, select the player: Details panel, **Movement → Jump** category (Jump Height 160, Jump Gravity Scale 2.5, Jump Air Control 0.7, Coyote Time 0.12, Jump Buffer 0.12).
- [ ] `03b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — Same selection, click the **Dash** component in the component list: its **Dash** category (Dash Distance 450, Duration 0.18, Cooldown 1.5, Max Charges 1, Max Air Dashes 1, Invulnerability).
- [ ] `03c-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — Same selection, the player's **Input** category showing `Jump Keys` and `Dash Keys`.
- [ ] `04-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Jump: stand still and press Space three times, then run and jump, then steer left and right in the air. Then type `GrantMoney.JumpHeight 300 1.0` and jump (high and floaty), then `GrantMoney.JumpHeight 160 2.5` and jump again.
- [ ] `05-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Dash: run and press Left Shift in four directions, then stand still and dash (goes the way the player faces). Hold on the HUD dash bar emptying and refilling. Then jump and dash once in the air, and press Left Shift again before landing (nothing happens).
- [ ] `06-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Walls and the map edge: walk to the boundary wall, back off a few steps and dash straight at it (stops at the wall). Then `GrantMoney.DashDistance 1500 0.3` and dash at the wall again from further away (still stops), then `GrantMoney.DashDistance 450 0.18`.
- [ ] `07-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Immunity: restart Play without `PlayerHealth`. Let slimes close in, dash through the crowd and watch the health bar (no loss during the dash). Then stand in the crowd without dashing (health drops). `slomo 0.4` makes it easier to see; `slomo 1` afterwards.
- [ ] `08-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Tuning live: `GrantMoney.DashCooldown 0.3` and dash repeatedly; `GrantMoney.DashCharges 3` and dash three times in a row, with the HUD reading `DASH  x3` then counting down; then `GrantMoney.DashCharges 1 1` and `GrantMoney.DashCooldown 1.5`.
- [ ] `09a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — `GrantMoney.GiveXp 50` (repeat until it appears): the level-up choice showing **Quick Step – Dash recharges 15% sooner**.
- [ ] `09-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Pick Quick Step, then dash and hold on the HUD: the upgrade row lists Quick Step and the dash bar refills faster than before. Then open the pause menu and press Space and Left Shift (nothing happens), and resume.
- [ ] `10a-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — The slide prompt and description (Update: the slide) in the AI chat.
- [ ] `10b-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — `Private/SlideLogic.cpp`: `FSlideMath::ComputeVelocity` (steering, friction, slope).
- [ ] `10c-SCRUM-X1-JumpAndDash-ScriptDocumentation.png` — **Edit → Project Settings → Game → Player Slide**: the whole page.
- [ ] `11-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Slide. `GrantMoney.Highlands`. Run and hold Left Ctrl on flat ground (a gradual stop), down a wide slope (speeds up), then up one (slows quickly). Then a gentle curve and a sharp turn. Then dash with Left Ctrl held (the slide keeps the dash's speed and wears down).
- [ ] `12-SCRUM-X1-JumpAndDash-ScriptDocumentation.mp4` — Chaining. Slide down a slope, jump at the bottom, land with Left Ctrl held and glide on; then let go and hop with well-timed jumps, keeping the speed.

### SCRUM-X2: Terrain and the Highlands map
Guide: `Sprint1/SCRUM-X2-Terrain-ScriptDocumentation.md` · Save to: `Sprint1\SCRUM-X2\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.Highlands` loads the Highlands map; the choice lasts until you stop Play.
- `GrantMoney.PlayerHealth 100000` after each reload so slimes do not end the take.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- For the overview shots: **F8** to leave the player, fly the camera up, **F8** again to return.
- To select the renderer during Play: **F8**, click **TileMapRenderer** in the Outliner.
- Don't save the map.

- [ ] `01a-SCRUM-X2-Terrain-ScriptDocumentation.png` — The **Plan**, **Heights** and **Reachability** prompts from §8 in the AI chat.
- [ ] `01b-SCRUM-X2-Terrain-ScriptDocumentation.png` — The AI's reply saying where the heights live (`FSpawnArena`) and which files it will touch, if you have it.
- [ ] `03a-SCRUM-X2-Terrain-ScriptDocumentation.png` — Not playing. Select **TileMapRenderer** in `PlayGame1`: Details panel, **Terrain** category with **Terrain Settings** expanded.
- [ ] `03b-SCRUM-X2-Terrain-ScriptDocumentation.png` — Same selection, **Terrain Theme** expanded (Top Color, Side Color, Height Tint, Checker Tint, Top Band Thickness, the two material slots).
- [ ] `03c-SCRUM-X2-Terrain-ScriptDocumentation.png` — Same selection with **Generate Terrain** ticked: the Editor viewport showing level 1 with hills from above. Untick it afterwards and don't save.
- [ ] `04-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Play on the flat map, type `GrantMoney.Highlands`, and hold on the reloaded island. Then **F8**, fly up for a wide view of the whole island, slow turn, **F8** back.
- [ ] `05-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Seeds: from a high F8 view, `GrantMoney.Highlands 7`, hold; `GrantMoney.Highlands 42`, hold; `GrantMoney.TerrainSeed 1337`, hold. Each reload shows a different island.
- [ ] `06-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Moving on terrain: walk up a ramp and back down; jump up a single step; run at a two-step cliff and jump (does not make it); walk off a ledge and land.
- [ ] `07-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Enemies: stand on a plateau near its cliff edge and let slimes arrive below; hold while they climb the face and come over the top. `slomo 0.5` helps; `slomo 1` afterwards.
- [ ] `08-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Dash and wall: dash up a ramp, dash off a ledge, then go to the highest ground next to the boundary wall and jump at it (stays in).
- [ ] `09-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Camera: walk along the foot of a tall cliff with the cliff behind the camera, then turn the camera a full circle around the player there.
- [ ] `10a-SCRUM-X2-Terrain-ScriptDocumentation.png` — `GrantMoney.TerrainHeights 30`, then **F8** and look down at the area around the player: the height numbers on the cells, with `R` on the ramps.
- [ ] `10b-SCRUM-X2-Terrain-ScriptDocumentation.png` — `show collision` on Highlands from an F8 view: the collision columns and a tilted ramp slab. `show collision` again to turn it off.
- [ ] `11-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Level 1 with hills: `GrantMoney.SetLevel 1` (the flat Module 3 map), hold; `GrantMoney.Hills 1`, hold on the same map with hills and its tile textures on top; `GrantMoney.Hills 0`, flat again.
- [ ] `12-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Live tuning in the Editor (not playing): with **TileMapRenderer** selected and **Generate Terrain** ticked, drag **Max Height Steps** from 4 to 1 and back, then **Plateau Bias** from 0 to 1, then change **Seed**, watching the viewport rebuild. Untick and don't save.
- [ ] `13-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Highlands at its new size: `GrantMoney.Highlands`, run across one flat area to its edge, then slide down a wide slope. Finish with an **F8** view from high up that shows the whole island.
- [ ] `14-SCRUM-X2-Terrain-ScriptDocumentation.mp4` — Taller: `GrantMoney.Highlands`. Stand at the foot of a tall cliff and look up, walk up a slope to the top, look back down, then slide all the way down again.

---

# Sprint 2

### SCRUM-X3: Enemy roster: Brute, Flyer, Spitter, Archer
Guide: `Sprint2/SCRUM-X3-EnemyRoster-ScriptDocumentation.md` · Save to: `Sprint2\SCRUM-X3\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- Clean arena: `GrantMoney.SpawnerEnabled 0`, then `GrantMoney.ClearEnemies`.
- `GrantMoney.PlayerHealth 100000` so nothing ends the take. For clips 08 and 09 use `GrantMoney.PlayerHealth 300` instead, so the health bar visibly drops when a hit lands.
- `GrantMoney.PlayerWeapon 0` when the shot is about an enemy's attack (it would be shot dead otherwise); `GrantMoney.PlayerWeapon 1` when the shot is about killing it.
- `GrantMoney.SpawnEnemy <Name> [count] [distance]` puts the enemy in. `GrantMoney.ClearEnemies` between takes.
- `slomo 0.5` helps for the leap and the circle; `slomo 1` afterwards.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- To see an enemy's Details during Play: **F8**, click it in the viewport or the Outliner. **F8** again to return.
- Don't save the map.

- [ ] `01a-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — The **Plan** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — The AI's reply listing what is shared (ranged base, ground telegraph, enemy projectile) and the files it will add, if you have it.
- [ ] `03-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Not playing. Content Browser → open `BP_EnemySpawner` → **Class Defaults** → **Spawning → Roster** with all five entries expanded (Enemy Class, Weight, Start Seconds, Max Alive, Pack Size).
- [ ] `04a-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Playing, clean arena. `GrantMoney.SpawnEnemy Brute`, **F8**, select the Brute: Details panel, **Brute → Leap** and **Brute → Slam** categories.
- [ ] `04b-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Same for `GrantMoney.SpawnEnemy Flyer`: **Flyer → Hover** and **Flyer → Combat**.
- [ ] `04c-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Same for `GrantMoney.SpawnEnemy Spitter`: **Spitter → Spit** and **Ranged → Movement / Attack**.
- [ ] `04d-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Same for `GrantMoney.SpawnEnemy Archer`: **Archer → Arrow** and **Ranged → Movement / Attack**.
- [ ] `05-SCRUM-X3-EnemyRoster-ScriptDocumentation.png` — Line-up: clean arena, weapon off, `GrantMoney.SpawnEnemy Slime`, `Brute`, `Flyer`, `Spitter`, `Archer` (one each). **F8** as soon as they have risen and frame all five in one view.
- [ ] `06-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Brute. Weapon off. `GrantMoney.SpawnEnemy Brute 1 800`. Stand still for the first leap: crouch, circle filling, the arc, the landing, being thrown, health bar unchanged. Then on its next leap walk out of the circle (nothing happens), and on a third dash as it lands (not thrown).
- [ ] `07-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Flyer. Weapon off. `GrantMoney.SpawnEnemy Flyer 3 1200`: they rise, fly in, swoop down and hit. Then `GrantMoney.PlayerWeapon 1` and `GrantMoney.SpawnEnemy Flyer 5 1200`: each dies to one orb and its XP orb appears on the ground.
- [ ] `08-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Spitter. Weapon off. `GrantMoney.SpawnEnemy Spitter 1 800`. First shot: stand still, the circle fills under you and takes health. Second: run in a straight line, the circle appears ahead of you; stop short of it. Third: run, then turn before it lands.
- [ ] `09-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Archer. Weapon off. `GrantMoney.SpawnEnemy Archer 1 1400`: it walks in, stops, turns red, fires; take the first arrow, sidestep the second. Walk toward it so it backs away. Then stand behind a prop or hill so an arrow stops against it.
- [ ] `10-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — The roster over a run, shortened: `GrantMoney.ClearEnemies`, `GrantMoney.SpawnerEnabled 1`, weapon on. `GrantMoney.SpawnerTime 10` and hold for a few batches (slimes only); `GrantMoney.SpawnerTime 60` (a flyer pack arrives); `GrantMoney.SpawnerTime 170` (all five types). `GrantMoney.SpawnerTime -1` afterwards.
- [ ] `11-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Live tuning. Clean arena, weapon off, `GrantMoney.SpawnEnemy Spitter 1 800`. **F8**, select the Spitter, set **Spit Radius** to 400 and **Spit Fuse Seconds** to 3, **F8** back: the next circle is large and slow. Then the same on a Brute with **Slam Knockback Speed** 2500.
- [ ] `12-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Highlands: `GrantMoney.Highlands`, then the setup commands again, `GrantMoney.SpawnEnemy Flyer 4 1500` from the far side of a hill (they come over it), and `GrantMoney.SpawnEnemy Spitter 1 800` while standing on a plateau (the circle sits on the plateau).
- [ ] `13-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Going around. Clean arena, weapon off, stand with a tree between you and the spawn side, `GrantMoney.SpawnEnemy Slime 10 1200`: they walk around the trunk. Then **F8**, select one slime, set **Enemy > Traversal > Max Detour Distance** to 0, **F8** back: that one climbs the tree.
- [ ] `14-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Big crowds: `GrantMoney.SkipMainMenu 1`, Play, `GrantMoney.PlayerHealth 100000`. Film the first 20 seconds, then `GrantMoney.SpawnerTime 300` and 20 more, then `GrantMoney.SpawnerTime 590` and 20 more. Keep the enemy count at the top in frame.
- [ ] `15-SCRUM-X3-EnemyRoster-ScriptDocumentation.mp4` — Left behind: with a crowd around you, run, dash and slide away in a straight line. Turn the camera back to show the ones behind shrinking into the ground, then forward to show others rising ahead.

### SCRUM-X4: Combat variety: new attacks
Guide: `Sprint2/SCRUM-X4-CombatVariety-ScriptDocumentation.md` · Save to: `Sprint2\SCRUM-X4\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- A plain Play is now the three-level campaign (SCRUM-X5): killing the Plains boss opens the portal instead of Victory. For the Module 3 ending, type `GrantMoney.SingleLevel Plains`.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- Clean arena: `GrantMoney.SpawnerEnabled 0`, then `GrantMoney.ClearEnemies`.
- `GrantMoney.PlayerHealth 100000` so nothing ends the take.
- `GrantMoney.StarterWeapon 0` for clips 04 to 07, so only the attack being shown does damage. `GrantMoney.StarterWeapon 1` afterwards.
- `GrantMoney.GiveUpgrade <Id> [count]` gives an attack: `OrbitBlades`, `Shockwave`, `ChainLightning`, `DashStrike`, `CritChance`. `GrantMoney.GiveUpgrade` alone lists them in the Output Log.
- Upgrades cannot be taken away: **stop and press Play again** before each of clips 04 to 10 so it starts with no attacks, then repeat the setup lines.
- `GrantMoney.SpawnEnemy <Slime|Brute|Flyer|Spitter|Archer> [count] [distance]` puts enemies in. `GrantMoney.ClearEnemies` between takes.
- `slomo 0.4` helps for the lightning beams and the dash; `slomo 1` afterwards.
- Don't use `GrantMoney.GiveXp` except in shots 10a to 10 (level-ups pause the game and cover the screen).
- To select the player during Play: **F8**, click the player in the Outliner; **F8** again to return.
- Don't save the map.

- [ ] `01a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — The **Plan** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — The AI's reply saying what the attacks share (the abstract component, the level stat, the one damage path) and the files it will add, if you have it.
- [ ] `03a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — During Play, **F8**, select the player, click **OrbitBlades** in the component list: Details, **Attack** and **Orbit Blades** categories (Base Level 0, Max Level 5, Damage Bonus Share 0.5, Orbit Radius 160, Rotation Speed 170, Blade Damage 6, Blade Hit Radius 60, Hit Cooldown 0.5).
- [ ] `03b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **Shockwave** component: **Shockwave** category (Interval 4, Max Radius 420, Expand Seconds 0.35, Damage 14, Knockback Speed 650, Wait For Target).
- [ ] `03c-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **ChainLightning** component: **Chain Lightning** category (Interval 2.5, Damage 12, Falloff 0.85, Target Range 700, Jump Range 380, Base Jumps 2).
- [ ] `03d-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **DashStrike** component: **Dash Strike** category (Damage 18, Strike Half Width 110, Knock Side Speed 500).
- [ ] `03e-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **DamageNumbers** component: **Damage Numbers** category (Show Damage Numbers, the two colours, the two sizes, Lifetime, Max Active Numbers).
- [ ] `03f-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **UpgradeComponent**: **Upgrades → Available Upgrades** with the `OrbitBlades` entry expanded (Stat = Orbiting Blades Level, Magnitude 1, Max Stacks 5, Is Attack ticked, Stack Description).
- [ ] `03g-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — Same selection, **Stats** component: **Base Stats** showing `Crit Chance` 0 and `Crit Multiplier` 2.
- [ ] `04-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Orbiting Blades. Orb off. `GrantMoney.GiveUpgrade OrbitBlades`: two blades circle. `GrantMoney.SpawnEnemy Slime 8 700`: slimes are cut as they come in and while they press against you, numbers pop. Then `GrantMoney.GiveUpgrade OrbitBlades 2` (four blades, faster) and `GrantMoney.SpawnEnemy Flyer 4 1200`: the flyers are cut overhead.
- [ ] `05-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Shockwave. Orb off. `GrantMoney.GiveUpgrade Shockwave`, stand in the open for a few seconds (no ring: nothing in reach). `GrantMoney.SpawnEnemy Slime 8 700`: the ring bursts as they arrive and throws them back, twice. Then `GrantMoney.SpawnEnemy Brute 1 500` (thrown much less), then `GrantMoney.GiveUpgrade Shockwave 4` (wider, more often).
- [ ] `06-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Chain Lightning. Orb off, `slomo 0.4`. `GrantMoney.GiveUpgrade ChainLightning`, `GrantMoney.SpawnEnemy Slime 6 500`: the bolt strikes the nearest and jumps to two more, the numbers get smaller down the chain. Then `GrantMoney.GiveUpgrade ChainLightning 4` and `GrantMoney.SpawnEnemy Slime 10 500`: up to seven struck per bolt.
- [ ] `07-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Dash Strike. Orb off. `GrantMoney.SpawnEnemy Slime 8 500`, dash through the group (nothing happens to them). `GrantMoney.GiveUpgrade DashStrike`, dash through again: the streak, the numbers, slimes knocked to both sides. Then `GrantMoney.GiveUpgrade DashStrike 2` and one more dash (the survivors die). `slomo 0.4` for one of the dashes.
- [ ] `08-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Crits and numbers. Orb on. `GrantMoney.SpawnEnemy Brute 2 700`: white 10s from the orb. `GrantMoney.CritChance 1`: every number is yellow, bigger and reads 20!. `GrantMoney.CritChance 0`, then `GrantMoney.GiveUpgrade CritChance 3`: a mix of white and yellow. `GrantMoney.DamageNumbers 0` (none), `GrantMoney.DamageNumbers 1` (back).
- [ ] `09-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — The boss. Leave the spawner on for this one. Give `OrbitBlades 3`, `Shockwave 3`, `ChainLightning 3`, `DashStrike`. `GrantMoney.BossHealth 3000`, then `GrantMoney.SkipToBoss`. Fight it: the boss bar drops from blades, rings, bolts and a dash through it, and the boss is never thrown, while `GrantMoney.SpawnEnemy Slime 6 500` beside it are.
- [ ] `10a-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — `GrantMoney.GiveXp 50` (repeat until one appears): the level-up choice with an option reading **New: …** (any of the four attacks) and its description.
- [ ] `10b-SCRUM-X4-CombatVariety-ScriptDocumentation.png` — After picking it, `GrantMoney.GiveXp 50` until the same attack is offered again: the option now reads **… II** with the level-up description.
- [ ] `10-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — In the same session as 10a and 10b: from the first choice, click the **New:** option, the game resumes and the attack starts at once; hold on the HUD upgrade list showing it. Level up until its **II** is offered and pick it: the HUD row gains the **II** and the attack is visibly stronger.
- [ ] `11-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Live tuning. Clean arena, give `OrbitBlades` and `Shockwave`, `GrantMoney.SpawnEnemy Slime 6 700`. **F8**, select the player, **OrbitBlades**: set **Orbit Radius** 320 and **Rotation Speed** 500; **Shockwave**: set **Max Radius** 900 and **Interval Seconds** 1.2. **F8** back: a wide fast ring of blades and a huge frequent shockwave.
- [ ] `12-SCRUM-X4-CombatVariety-ScriptDocumentation.mp4` — Everything at once. `GrantMoney.PlayerHealth 100000`, give all four attacks at max (`OrbitBlades 5`, `Shockwave 5`, `ChainLightning 5`, `DashStrike 3`) and `CritChance 3`, then `GrantMoney.SpawnerTime 170` with the spawner on. Fight the full roster for 20 to 30 seconds. Then `GrantMoney.PlayerWeapon 0` (every attack stops, blades vanish, the crowd closes in) and `GrantMoney.PlayerWeapon 1` (everything resumes).

---

# Sprint 3

### SCRUM-X5: Three levels and the portal
Guide: `Sprint3/SCRUM-X5-LevelsAndPortal-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X5\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box (bottom bar) so Play goes straight into the game; the main menu (SCRUM-X6) otherwise appears first. It stays on until the Editor closes.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000` so nothing ends the take. **Type it again after every level change**: it is not carried.
- To have something to carry: `GrantMoney.GiveUpgrade OrbitBlades 2`, `GrantMoney.GiveUpgrade Shockwave`, `GrantMoney.GiveUpgrade Damage 3`, then `GrantMoney.GiveXp 60` and answer the level-up choices. `GrantMoney.TotemOffer` and pick a card if you want a buff in the list.
- `GrantMoney.SkipToBoss` ends the survival timer; `GrantMoney.KillBoss` kills the boss once it has appeared.
- `GrantMoney.SpawnPortal` starts the portal phase without a boss fight; `GrantMoney.PortalCharge 0.9` jumps the charge.
- `GrantMoney.SetLevel Desert` / `GrantMoney.SetLevel Hell` start a run on that level (nothing carried). `GrantMoney.NextLevel` goes on with everything carried.
- `GrantMoney.TwistNow` fires the level's twist; `GrantMoney.LevelTwist 0` turns twists off for a clean take (`1` to turn them back on).
- `GrantMoney.SpawnerEnabled 0` and `GrantMoney.ClearEnemies` give an empty level for the overview screenshots.
- To look at the whole level or select an actor during Play: **F8**, fly or click in the Outliner; **F8** again to return.
- Don't save the map.

- [ ] `01a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — The **Plan** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — The AI's reply saying what lives on the game instance (the campaign and the snapshot), the two new run states and the files it will add, if you have it.
- [ ] `03a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — During Play, `GrantMoney.SpawnPortal`, **F8**, select **Portal** in the Outliner: Details, **Portal → Charge** and **Portal → Swarm** (Charge Radius 350, Charge Seconds 20, Drain Per Second 0.02, Enter Radius 120, Swarm While Active).
- [ ] `03b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Same selection: **Portal → Visual** (the vortex sizes, the two spin speeds, the two colours, Beacon Height, the empty Vortex Effect and Vortex Material slots) and **Portal → Audio** (three empty sound slots).
- [ ] `03c-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — `GrantMoney.SetLevel Hell`, **F8**, select **EnemySpawner**: Details, **Difficulty** (Enemy Health Multiplier 2.4, Enemy Damage Multiplier 1.7, Max Active Enemies 8 and 42), **Spawning → Roster** expanded (five entries) and **Placement** (Require Clear Path To Player ticked).
- [ ] `03d-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Same session, select **BossEncounter**: **Boss** (Boss Display Name "Infernal Slime", Boss Health Multiplier 3, Tint Boss ticked, Boss Color).
- [ ] `03e-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Same session, select **LevelTwistDirector**: **Twist → Settings** expanded (Type Fire Eruptions, First Delay 20, Interval 9, Count 3, Radius 220, Scatter Radius 600, Fuse 1.6, Damage 12) and Damage Multiplier 1.7.
- [ ] `03f-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Same session, select **TileMapRenderer**: **Terrain** with **Terrain Settings** and **Terrain Theme** expanded (Hell's seed 6660, 6 steps, the dark top colour, the red side colour, Tint Boundary Wall ticked).
- [ ] `04a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Grassy Plains from above: fresh Play, spawner off and enemies cleared, **F8**, fly up until the whole map is in frame.
- [ ] `04b-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Desert from above: `GrantMoney.SetLevel Desert`, spawner off and enemies cleared, `GrantMoney.LevelTwist 0`, **F8**, the whole basin in frame so the two lobes and the pass show.
- [ ] `04c-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Hell from above: `GrantMoney.SetLevel Hell`, same setup, the central arena and the five around it in frame.
- [ ] `05-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — The portal phase on Grassy Plains. With upgrades and health set up: `GrantMoney.SkipToBoss`, wait for the boss, `GrantMoney.KillBoss`. Hold while the portal appears (the toast, the HUD's portal line, the beacon). Walk to it while the swarm arrives. Stand in the circle until the bar is about half. Step out for ten seconds and keep fighting (the bar drops a little). Step back in.
- [ ] `06-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — Through the portal. Continue from 05 (or `GrantMoney.PortalCharge 0.9` in the circle). The bar fills, the vortex changes colour and grows. Walk into the vortex: the fade, the Desert loads, the level toast. Hold on the HUD: "Level 2/3: Desert", the same character level, the same upgrade list and buffs. Move a few steps so the carried attacks are seen working.
- [ ] `07-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — The Desert. `GrantMoney.PlayerHealth 100000`. Walk across a dune and through the pass. `GrantMoney.SpawnerTime 60` so Flyers and Archers are in the mix, fight for 15 seconds, then `GrantMoney.TwistNow` (the Flyer swarm arrives from all sides). `GrantMoney.SkipToBoss`, hold on the yellow "Dune Tyrant" and its bar, `GrantMoney.KillBoss`, and the second portal appears.
- [ ] `08-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — Into Hell and its twist. From 07: `GrantMoney.PortalCharge 1`, walk in, Hell loads ("Level 3/3: Hell", upgrades still there). `GrantMoney.PlayerHealth 100000`. Walk from the central arena through a neck into an outer arena, with a ramp or a jump on the way. `GrantMoney.SpawnerTime 60`, fight Brutes and Spitters for 15 seconds, then stand still for `GrantMoney.TwistNow` (three red circles fill and erupt) and walk out of the next one.
- [ ] `09-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — The end of the run. On Hell with the carried build: `GrantMoney.SkipToBoss`, hold on the red "Infernal Slime", fight it for a few seconds, `GrantMoney.KillBoss`. The Victory screen appears (no portal).
- [ ] `09a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — The Victory screen from 09: the title, "Survived … - 3/3 levels" and "XP: … - Score …".
- [ ] `10-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — Restart. From the Victory screen click **Restart**. Grassy Plains loads: hold on the HUD showing "Level 1/3: Grassy Plains", character level 1, no upgrade list, no buffs.
- [ ] `10a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — Game Over on a later level: fresh Play, `GrantMoney.NextLevel`, don't raise your health, let the enemies kill you. The Game Over screen reading "Survived … - fell on level 2/3".
- [ ] `11-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — The Module 3 flow. Fresh Play, `GrantMoney.SingleLevel Plains`, `GrantMoney.PlayerHealth 100000`, `GrantMoney.SkipToBoss`, `GrantMoney.KillBoss`: the Victory screen appears straight away, no portal, reading "Survived …" and "XP: …" as in Module 3.
- [ ] `12-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — Live tuning. `GrantMoney.SpawnPortal`, `GrantMoney.SpawnerEnabled 0`, `GrantMoney.ClearEnemies`. Stand in the circle to about a third, step out and watch the slow drain. **F8**, select **Portal**, set **Drain Per Second** to 0.3 and **Charge Seconds** to 5, **F8** back: outside the bar now empties in a few seconds, inside it fills in five. Then **F8**, set **Vortex Radius** to 300 and **Spin Speed At Full** to 700, **F8** back and charge it to full.
- [ ] `13a-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.png` — `Private/GrantMoneyLevelSelection.cpp`: the Plains definition with its ten-minute run, ramp, health growth and roster.
- [ ] `13-SCRUM-X5-LevelsAndPortal-ScriptDocumentation.mp4` — The ten-minute curve, shortened: Plains, `GrantMoney.PlayerHealth 100000`, then hold for a few batches each at `GrantMoney.SpawnerTime 30`, `240`, `480` and `600`. `GrantMoney.SpawnerTime -1` afterwards.

### SCRUM-X6: Main menu
Guide: `Sprint3/SCRUM-X6-MainMenu-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X6\`
Setup:
- Open `PlayGame1`. Make sure the skip switch is off before the menu shots: type `GrantMoney.SkipMainMenu 0` in the Editor's **Cmd** box (bottom of the window).
- Press **Play**. Click once inside the viewport so it has keyboard focus. The console is the backtick key; it works while the menu is up.
- `GrantMoney.PlayerHealth 100000` after the run starts, so nothing ends a take early. It is not carried across a reload: type it again after Level Select or Restart.
- `GrantMoney.DamagePlayer 1000000` ends the run on the Game Over screen (the run must have started: wait until the clock is counting).
- Class Defaults screenshots are taken with Play stopped. During Play use **F8**, select in the Outliner, **F8** again.
- Don't save the map or any Blueprint you opened only to screenshot.

- [ ] `01a-SCRUM-X6-MainMenu-ScriptDocumentation.png` — The **Plan** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X6-MainMenu-ScriptDocumentation.png` — The AI's reply saying where the "shown once" flag lives and that the run is held by not starting it (no pause), if you have it.
- [ ] `03a-SCRUM-X6-MainMenu-ScriptDocumentation.png` — Not playing. Open **BP_GrantMoneyGameMode** → **Class Defaults**: the **Main Menu** category (Show Main Menu On Start ticked) and, under **Audio**, the empty **Menu Music** slot.
- [ ] `04a-SCRUM-X6-MainMenu-ScriptDocumentation.png` — Press Play. The main menu as it first appears: title, Play / Level Select / Quit, the controls line, the version line, the level visible behind.
- [ ] `04-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` — The menu and Play. Press Play and hold on the menu for about 10 seconds so the camera's slow circle shows and nothing spawns. Press W, Space and Left Shift (nothing moves). Move the mouse over each button (highlight). Move the mouse off the buttons and use the Down and Up arrow keys (the highlight moves). Click **Play**: the menu closes, the HUD appears, the level toast shows, the clock starts counting and the first enemies arrive.
- [ ] `05a-SCRUM-X6-MainMenu-ScriptDocumentation.png` — Stop, press Play, click **Level Select**: the level list with the four levels and Back.
- [ ] `05-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` — Level Select. From the root menu click **Level Select**, click **Back**, click **Level Select** again, click **Level 2: Desert**: the map reloads as the Desert and the run starts with no second menu; hold on the HUD reading "Level 2/3: Desert". Then stop, press Play, **Level Select** → **Highlands (experimental)**: the island loads and the run starts. One clip, the two takes joined.
- [ ] `06-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` — Shown once, and the way back. Press Play, click **Play**, wait for the clock to count. Press the pause key: the pause menu with the "M  -  Main Menu" line at the bottom; resume. `GrantMoney.DamagePlayer 1000000`: Game Over, with the same line. Click **Restart**: the run starts again with **no** menu. `GrantMoney.DamagePlayer 1000000` again, and on the Game Over screen press **M**: the map reloads into the main menu.
- [ ] `07-SCRUM-X6-MainMenu-ScriptDocumentation.mp4` — The skip switch. Press Play (the menu shows). Open the console and type `GrantMoney.SkipMainMenu 1`: the menu closes and the run starts. Type `GrantMoney.MainMenu`: the map reloads into the menu, although the variable is 1. Stop. Press Play again (keep the Editor's Cmd box in frame): the run starts at once, no menu. Finish, off camera, with `GrantMoney.SkipMainMenu 0`.
- [ ] `08a-SCRUM-X6-MainMenu-ScriptDocumentation.png` — Only if you do §6A B: **WBP_PauseMenu** in the Designer with the new button selected, the Hierarchy showing it named `MainMenuButton` and **Is Variable** ticked in the Details panel.

### SCRUM-X7: Player character model slot
Guide: `Sprint3/SCRUM-X7-PlayerModel-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X7\`
Setup:
- `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box, so Play goes straight into the run.
- After pressing Play: `GrantMoney.PlayerHealth 100000`, `GrantMoney.SpawnerEnabled 0`, `GrantMoney.ClearEnemies` for clean shots of the player alone.
- `GrantMoney.PlayerVisual none` shows Manny; `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual` shows your model and re-reads the asset.
- For the unrigged shots without touching your main asset: create a second data asset `DA_PlayerVisual_Static` (same class), set only **Static Mesh** and **Fit Height** 180, and apply it with `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual_Static`.
- `GrantMoney.DamagePlayer 5` is one small hit (set `GrantMoney.PlayerHealth 100` first so it is not fatal and shows on the bar); `GrantMoney.DamagePlayer 1000000` kills.
- `slomo 0.3` slows the game for the jump and dash shots; `slomo 1` restores it. `show collision` draws the capsule.
- Space jumps, Left Shift dashes.
- Don't save the map.

- [ ] `01a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — The **Plan** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — The AI's reply listing the two routes (rigged, unrigged) and saying it cannot import the model, if you have it.
- [ ] `03a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — The import dialog for your model's file, with the Skeletal Mesh (route B) or Static Mesh (route D) settings of §6A visible, before clicking Import.
- [ ] `03b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — The imported mesh open in its editor with **Approx Size** readable in the viewport.
- [ ] `03c-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — Route C1 only: the **Retarget Animations** dialog with Manny as the source, your mesh as the target and the preview showing both.
- [ ] `04a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — Creating the asset: the **Pick Class For Data Asset Instance** list with **Grant Money Character Visual Data** selected.
- [ ] `04b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — `DA_PlayerVisual` open, filled in: the **Visual** and **Animation** categories with **States** expanded.
- [ ] `04c-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — Same asset: **Placement** and **Capsule**.
- [ ] `04d-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — Unrigged route only: `DA_PlayerVisual_Static` open with **Static Motion** fully expanded (the defaults of §7).
- [ ] `05-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` — Before and after. Play, `GrantMoney.PlayerVisual none`: run a short circle as Manny. Then `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual`: the model changes on the spot; run the same circle.
- [ ] `06-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` — Rigged route, every state. As your model: stand (idle), run (jog), `slomo 0.3` and jump once on the spot and once while running (jump, fall, land), dash, `slomo 1`. `GrantMoney.PlayerHealth 100`, `GrantMoney.DamagePlayer 5` (hurt). Then `GrantMoney.DamagePlayer 1000000`: the death clip plays, then the Game Over screen appears.
- [ ] `07-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` — Unrigged route. `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual_Static`. Walk slowly, then at full speed (the hop and the lean grow with speed). `slomo 0.3`: jump (taller in the air, flat on landing), dash (stretched and leaning), `slomo 1`. Set **Death Screen Delay Seconds** to 0.5 in the asset, re-apply it with the same command, `GrantMoney.DamagePlayer 1000000`: the model flattens, then Game Over.
- [ ] `08-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` — Fixing an import in the asset, live. With the static asset applied and Play running, open `DA_PlayerVisual_Static` beside the viewport: set **Fit Height** to 0 and re-apply with the command (the model is whatever size it was exported at); set it to 180 and re-apply (right size); change **Mesh Rotation** Yaw by 90 and re-apply (it faces sideways), then put it back.
- [ ] `09a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` — The capsule. In the asset tick **Override Capsule** and set a radius and half height that suit your model, re-apply, `show collision`: the model inside its capsule, standing on the ground. `show collision` again to turn it off.

### SCRUM-X9: Boss attacks: splitting slam and sky fall
Guide: `Sprint3/SCRUM-X9-BossAttacks-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X9\`
Setup:
- Before pressing Play, type `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box so Play goes straight into the game.
- Open `PlayGame1`, press **Play**, open the console (backtick).
- `GrantMoney.PlayerHealth 100000`, then `GrantMoney.BossHealth 100000` so neither dies during a take, then `GrantMoney.SkipToBoss`.
- `GrantMoney.PlayerWeapon 0` when the shot is about the boss's attack.
- Don't use `GrantMoney.GiveXp` (level-ups pause the game and cover the screen).
- Don't save the map.

- [ ] `01a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — The **Slam** prompt from §8 in the AI chat.
- [ ] `01b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — The **Sky fall** prompt from §8 in the AI chat.
- [ ] `02a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — `Public/BossSplit.h`: `EBossSplitPhase` and `FBossSplitState`.
- [ ] `02b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — `Private/BossSplit.cpp`: `FindWaypoint`, the breadth-first search from the goal.
- [ ] `02c-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — `Public/BossSkyFall.h`: `EBossSkyFallPhase` with its comments.
- [ ] `02d-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — `Private/BossSlimeEnemy.cpp`: `SkyImpact`, from the circle going off to the mini slimes.
- [ ] `02e-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — `Private/BossSummons.cpp`: `TryMerge`.
- [ ] `03a-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — Not playing. `BP_BossSlime` → **Class Defaults** → **Boss → Sky Fall**.
- [ ] `03b-SCRUM-X9-BossAttacks-ScriptDocumentation.png` — Same, **Boss → Slam** and **Boss → Split**.
- [ ] `04-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — Slam. Weapon off, some slimes nearby. `GrantMoney.BossSlam` and stand still: crouch, circle, leap, everyone thrown, eight pieces, the run back, the boss growing. Again, and walk out of the circle. Again, and dash as it lands.
- [ ] `05-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — The pieces on hills: `GrantMoney.Highlands`, the setup again, stand near a cliff, `GrantMoney.BossSlam`: a piece climbs back up.
- [ ] `06-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — Sky fall, uncut, with sound: `GrantMoney.BossSkyFall`, stand still through the rise, the whistle, the dark, the impact and the swarm raining down as the picture comes back.
- [ ] `07-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — Sky fall again, running out of the circle as soon as the camera comes down (not hurt).
- [ ] `08-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — The real trigger: `GrantMoney.BossHealth 400`, weapon on, shoot the boss to half health. Hold on the health bar as it takes off.
- [ ] `09-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — Merging. Weapon off, after a sky fall: keep running in circles so the mini slimes bunch up until three merge (the pulsing half boss). Then the half boss: its three-part dash, and its slam with no split.
- [ ] `10-SCRUM-X9-BossAttacks-ScriptDocumentation.mp4` — The end of the fight: the sky fall, weapon on. Show the health bar dropping a slice with each kill, then (cut) the last slime and the boss dying with it. Set `Mini Count` to 10 on `BP_BossSlime` for a short take; don't save it.

### SCRUM-X10: Totem powerups
Guide: `Sprint3/SCRUM-X10-TotemPowerups-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X10\`
Setup:
- `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box, press **Play**, then `GrantMoney.PlayerHealth 100000` and `GrantMoney.SpawnerEnabled 0`.
- Don't save the map.

- [ ] `01a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` — The **Menu** prompt from §8 in the AI chat, with the reference picture.
- [ ] `02a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` — `Public/TotemOffer.h`: `FTotemPowerup` and `FTotemOfferSettings`.
- [ ] `02b-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` — `Private/TotemOffer.cpp`: `RollOffers`.
- [ ] `02c-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` — `Private/TotemOfferComponent.cpp`: `ChooseOffer`, with the comment on why the new buff goes on first.
- [ ] `03a-SCRUM-X10-TotemPowerups-ScriptDocumentation.png` — Not playing. **Edit > Project Settings > Game > Totem Powerups**, with one powerup expanded.
- [ ] `04-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` — A totem from start to finish: stand in the ring until the bar is full, the menu opens and the game freezes, move over each card, pick one, play goes on. Hold on the new line in the buff list.
- [ ] `05-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` — Refresh and Skip: `GrantMoney.TotemOffer`, press **Refresh** until it is greyed out, then **Skip**.
- [ ] `06-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` — Picks add up: `GrantMoney.TotemOffer` several times until the same powerup comes up twice. Show "You have" on the card and the total in the buff list.
- [ ] `07-SCRUM-X10-TotemPowerups-ScriptDocumentation.mp4` — Keyboard only: `GrantMoney.TotemOffer`, the arrow keys and Enter; again with the number keys.

### SCRUM-X11: Environment assets
Guide: `Sprint3/SCRUM-X11-EnvironmentAssets-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X11\`
Setup: not playing, except for `04`. Don't save anything.

- [ ] `01a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` — The Content Browser on `Content/Environment/Trees`, `Rocks` and `Ruins`.
- [ ] `02a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` — `M_GrassCards` open in the Material Editor.
- [ ] `03a-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` — `SM_Tree01` open with **Collision > Simple Collision** shown: the capsule on the trunk.
- [ ] `02b-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.png` — `Private/MapEnvironmentPopulator.cpp`: `MakeHighlandsRules`.
- [ ] `04-SCRUM-X11-EnvironmentAssets-ScriptDocumentation.mp4` — Highlands with the new scenery: `GrantMoney.Highlands`, run from the start through grass, trees and a ruin, and bump into a trunk.

### SCRUM-X12: Terrain material
Guide: `Sprint3/SCRUM-X12-TerrainMaterial-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X12\`
Setup: don't save anything.

- [ ] `01a-SCRUM-X12-TerrainMaterial-ScriptDocumentation.png` — `M_TerrainStylized` open in the Material Editor.
- [ ] `02a-SCRUM-X12-TerrainMaterial-ScriptDocumentation.png` — `MI_TerrainForest` with its parameter groups.
- [ ] `03-SCRUM-X12-TerrainMaterial-ScriptDocumentation.mp4` — `GrantMoney.Highlands`: run over the grass patches, past a cliff with its grass edge, and to a ruin with stone.

### SCRUM-X13: Dark wizard and main character
Guide: `Sprint3/SCRUM-X13-Characters-ScriptDocumentation.md` · Save to: `Sprint3\SCRUM-X13\`
Setup: don't save anything.

- [ ] `01a-SCRUM-X13-Characters-ScriptDocumentation.png` — `SK_DarkWizard` open, with `A_Wizard_Cast` playing.
- [ ] `02a-SCRUM-X13-Characters-ScriptDocumentation.png` — `DA_PlayerVisual` open with its animation slots.
- [ ] `03-SCRUM-X13-Characters-ScriptDocumentation.mp4` — `GrantMoney.SpawnEnemy Wizard 1 1200`: the flame grows in his hand, take one fireball, sidestep the next, then kill him.
- [ ] `04-SCRUM-X13-Characters-ScriptDocumentation.mp4` — The main character: stand, run, and slide on flat ground and down a ramp.
- [ ] `05a-SCRUM-X13-Characters-ScriptDocumentation.png` — **Project Settings > Game > Animation Style**.
- [ ] `06-SCRUM-X13-Characters-ScriptDocumentation.mp4` — Run with **Stepped Poses** off, then on; then slide off a cliff edge.
- [ ] `07-SCRUM-X13-Characters-ScriptDocumentation.mp4` — Jump on the spot, jump while running, then drop off a cliff at least two steps high.
- [ ] `08-SCRUM-X13-Characters-ScriptDocumentation.mp4` — A group of slimes and the slime boss walking, with **Step Slime Bounce** on.
- [ ] `09-SCRUM-X13-Characters-ScriptDocumentation.mp4` — Boss slam on Highlands next to boulders: a held-up piece leaps back over one. (Belongs to the SCRUM-X9 update.)
- [ ] `10-SCRUM-X13-Characters-ScriptDocumentation.mp4` — Boss fight: run far away from the boss and watch him sink and come up nearby. (Belongs to the SCRUM-X9 update.)
- [ ] `11a-SCRUM-X13-Characters-ScriptDocumentation.png` — `A_Ogre_BodySlam` open in the animation editor, scrubbed to the belly flop.
- [ ] `12-SCRUM-X13-Characters-ScriptDocumentation.mp4` — `GrantMoney.SpawnEnemy Brute 1 1400` among slimes: the windup glow, the high leap, the belly flop throwing the slimes, getting up.
- [ ] `13-SCRUM-X13-Characters-ScriptDocumentation.mp4` — `GrantMoney.SpawnEnemy Mole 1 1500`: it walks in, digs in, turns to follow you, fires; stand on a rock to show the circle on top; run at it to show it come out and flee.
- [ ] `14-SCRUM-X13-Characters-ScriptDocumentation.mp4` — `GrantMoney.SpawnEnemy Flyer 3 1200`: the bats flapping in steps, cruising, then swooping down to the player.
- [ ] `15-SCRUM-X13-Characters-ScriptDocumentation.mp4` — `GrantMoney.SpawnEnemy Brute 1 1400`: the belly flop landing with its low-poly dust puff and stones, then `NS_OgreSlam` open in the Niagara editor.
- [ ] `16-SCRUM-X13-Characters-ScriptDocumentation.mp4` — Walk up to a shrine at dusk: the crystal shifting from cool blue to gold as it charges, then breathing slowly once used, with its soft colour on the stone and ground.
- [ ] `17-SCRUM-X13-Characters-ScriptDocumentation.mp4` — A shrine in the slightly dimmer world: its soft blue bubble and ground glow, warming to gold as you charge it.
