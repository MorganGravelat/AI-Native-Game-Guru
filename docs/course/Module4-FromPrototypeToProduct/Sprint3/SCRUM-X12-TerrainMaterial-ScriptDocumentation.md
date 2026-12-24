# SCRUM-X12 – Stylized Terrain Material: the Forest Ground

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X12` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

A reusable pixelated ground material for generated levels, and its first use: the forest ground of the experimental Highlands level. It replaces the plain block colours. Terrain shape, collision, spawning and movement are unchanged.

**Status:** built, assets created and saved, scoped Automation tests pass (§10). The ground was looked at in the Editor on a temporary copy of the Highlands terrain. **Not seen in play, and the stone has not been seen on screen.**

---

# Part A – Change Report

## Assets created (`/Game/Environment/Terrain/`)

| Asset | What it is |
|---|---|
| `M_TerrainStylized` | The master material |
| `MI_TerrainForest` | The forest instance Highlands uses; tune this one |
| `T_ForestGrass`, `T_DryGrass`, `T_ForestDirt`, `T_MossyStone` | Colour textures, sRGB on |
| `T_PatchMask` | The grayscale mask, sRGB off, Masks compression |

Sources: `C:\Dev\Textures` (originals, unchanged) and `C:\Dev\Textures\Prepared` (resized from 1254 to 1024 pixels: Unreal builds no mipmaps for 1254).

## Files changed

| File | Change |
|---|---|
| `Public/TerrainTypes.h` | `FTerrainTheme::SurfaceMaterial`: one material for tops and cliffs. `FTerrainStonePatch`. |
| `TerrainBuilder.h`, `.cpp` | Seven numbers of custom data per block; one component for all tops when a real material is used; `ApplyStone`. |
| `TileMapRenderer.h`, `.cpp` | `SetStonePatches`; keeps the material referenced so a packaged game includes it. |
| `EnvironmentTypes.h`, `MapEnvironmentPopulator.h`, `.cpp` | `StoneRadius` on a scenery rule; the three ruin rules use it. |
| `GrantMoneyLevelSelection.cpp` | Highlands' theme names `MI_TerrainForest`. |
| `TerrainBuilderTests.cpp`, `MapEnvironmentPopulatorTests.cpp` | Tests (§10). |

---

# Part B – Developer Implementation Guide

## 5. How it works

The terrain is instanced cubes: tops, cliff columns and tilted ramp slabs. Vertex colours and UV channels would be shared by every cube, so each block carries **per-instance custom data** instead. No dynamic material per tile is needed.

| Data | Meaning |
|---|---|
| 0–2 | The ground surface over the block, as a plane in the world |
| 3–6 | Stone amount at the block's four corners |

- **Mapping.** All textures use world position, along whichever axis the face points, so blocks line up and cliffs do not stretch. One UV set, six texture samples.
- **Crisp pixels.** The textures are drawn on a grid of about 100 blocks. The material reads the middle of each block but picks the mipmap from the smooth position: hard edges close up, no extra shimmer far away. `CrispPixels` turns it off.
- **Dirt.** From the angle of the block's own face; there is no normal map to disturb it.
- **Grass fringe.** Depth below the block's own surface (data 0–2) against blocky noise. It works at every elevation and along ramps, with no world-height threshold.
- **Stone.** Only where the data asks for it. The scenery already knew where ruins stand, so every tower, wall and low wall paves the ground around it. A level with no such rules has none.

## 7. Parameters (`MI_TerrainForest`)

| Group | Parameter | Value |
|---|---|---|
| 0 Overall | OverallTint | 0.3 grey |
| | Roughness / Specular | 0.95 / 0.15 |
| 1 Scale | TextureSize (cm per tile) | 1200 |
| | BlocksPerTile / CrispPixels | 100 / on |
| 2 Grass | PatchSize (cm) | 4500 |
| | DryGrassStrength / DryGrassCutoff | 0.2 / 0.6 |
| | PatchSharpness / PatchShading | 1.4 / 0.18 |
| | ForestGrassTint | 0.8, 0.95, 0.85 |
| | DryGrassTint | 0.8, 0.75, 0.7 |
| 3 Dirt | DirtSlopeAngle (degrees) / DirtSlopeSharpness | 50 / 10 |
| | DirtTint | 0.75, 0.7, 0.65 |
| 4 Stone | StoneCoverage / StoneBreakup / StoneSharpness | 1 / 0.7 / 6 |
| | StoneTint | 0.9, 0.95, 0.9 |
| 5 Cliff Fringe | FringeDepth / FringeJaggedness (cm) | 70 / 55 |
| | FringeSharpness / EdgeNoiseSize (cm) | 5 / 900 |

Stone around ruins: `MapEnvironmentPopulator` → **Level Rules > Highlands > Rules** → **Stone Radius** (towers 1000, wall ruins 750, low walls 550 cm; full to half of it, then fading).

**Another level:** make a material instance of `M_TerrainStylized`, swap the textures, and name it in that level's `Theme.SurfaceMaterial` in `GrantMoneyLevelSelection.cpp`. Add it to `LevelSurfaceMaterials` in the `ATileMapRenderer` constructor, so it is packaged.

## 8. Update: fixed exposure

Automatic exposure brightened every view full of dark ground, so tints alone could not make the level as dark as the reference. Highlands now holds one brightness.

- `FLevelSkyTint` has **Fixed Exposure** (on/off, and the value in stops: each 1 higher halves the light). `ASkyLightingActor` applies it through an unbound post-process component, off by default.
- Highlands: exposure 0, ambient light 3 instead of 1 so shaded cliffs stay readable, the sun unchanged. The other levels keep automatic exposure.
- The value was chosen on pictures at -1, 0 and 1 of a temporary scene with a tree, a rock, a ruin and a slime.
- With the exposure held, **OverallTint** on `MI_TerrainForest` now really makes the ground lighter or darker.

Files: `GrantMoneyLevelDefinition.h`, `SkyLightingActor.h`/`.cpp`, `GrantMoneyLevelSelection.cpp`, and the test `Campaign.Sky.LevelTintRecoloursTheSunAndAmbientLight`. `Campaign`, `Levels`, `Boss` and `Environment`: 89 of 89 passed. Not seen in play.

## 8A. Update: stone fades in at random

Stone only around ruins looked forced. It now shows in random patches all over the ground, at several strengths, with grass between the stones. The ruins no longer pave the ground (`StoneRadius` still works on any rule, 0 by default).

`M_TerrainStylized` makes the patches from noise in world space (node **Random stone**), on the same pixel grid as the textures. Parameters in `MI_TerrainForest`, group **4 Stone**:

| Parameter | Value | Meaning |
|---|---|---|
| RandomStoneAmount | 0.52 | How much of the ground has stone; 0 = none |
| RandomStonePatchSize (cm) | 1600 | Size of the patches |
| RandomStoneOpacity | 0.9 | Strength at its strongest |
| RandomStoneFade / RandomStoneFadeLevels | 0.4 / 5 | Width of the fade, and its steps |
| RandomStoneGrassGaps | 0.8 | Grass between the stones |

StoneTint is now 1.25, 1.4, 1.25. The five ground textures are always kept at full detail (**Never Stream**), as the ground fills the screen.

Checked on pictures of a temporary copy of the terrain; not seen in play.

## 9. Common mistakes

- **A 1254-pixel texture has no mipmaps.** The size must be a power of two.
- **Tests failing before the asset exists.** The constructor names the material; until it was created, every test that spawns the renderer reported it missing.
- **The first look was camouflage.** Dry grass at 0.45 with hard edges was far brighter than the forest grass.

## 10. Verification

### Performed

| Check | Result |
|---|---|
| Material compiles | Yes |
| Textures tiled 2 × 2 | No visible seams; dry grass repeats most, its yellow spots are noticeable |
| Highlands terrain in the Editor: patches run across blocks, dirt on cliffs without stretching, fringe on every elevation and along ramps | Yes, on pictures of a temporary copy (not saved) |
| `GrantMoney.Environment`, `Terrain`, `Map`, `Levels`, `Campaign`, `Enemies`, `Movement` | **135 of 135 passed** |
| Material and stone kept after a rebuild; stone only near ruins | Test `Environment.Populator.HighlandsPropsStandClearOnTheGround` |
| Blocks know the ground above them | Test `Terrain.Builder.BlocksKnowTheGroundAboveThem` |

### Pending: not verified

1. Does the stone fade in and out naturally across the map?
2. Is the level dark and muted enough in play, with enemies, pickups and attack circles still easy to see?
3. Is distant ground calm while running (no shimmer)?
4. Is the frame rate unchanged?

## 11. Known limitations

- The fixed exposure and the light are set in code, not in the Editor.
- The boundary wall keeps its own material.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Chose per-instance data on the existing blocks over a new terrain system. | The developer gave the textures, the references and a written specification. |
| 2 | Built the material through the Editor connection and toned it down after the first pictures. | Not reviewed yet. |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X12\` (outside the repository).

| File | What to record |
|---|---|
| `01a-SCRUM-X12-TerrainMaterial-ScriptDocumentation.png` | `M_TerrainStylized` open in the Material Editor. |
| `02a-SCRUM-X12-TerrainMaterial-ScriptDocumentation.png` | `MI_TerrainForest` with its parameter groups. |
| `03-SCRUM-X12-TerrainMaterial-ScriptDocumentation.mp4` | `GrantMoney.Highlands`: run over the grass patches, past a cliff with its grass edge, and to a ruin with stone. |
