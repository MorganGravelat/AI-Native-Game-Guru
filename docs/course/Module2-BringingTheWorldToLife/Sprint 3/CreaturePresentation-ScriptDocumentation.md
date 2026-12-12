# Creature Presentation — Development and Recording Guide

## Purpose and placement

Turn a generated creature model into a correctly textured Unreal actor and demonstrate a reusable ground-emergence animation. Use a regular slime and its separate boss model as two visual configurations.

This guide is filed in Module2/Sprint2 as requested. Its intended new recording is the proposed Module 2 Sprint 3 presentation lesson. Player setup, camera, collision, safe spawning, locomotion, and skybox are covered by finished Sprint 1–2 videos; mention those only as prerequisites.

The lesson adapts work originally documented in Module 3. It uses the existing integrated game as its demonstration baseline. It does not move or reimplement boss combat, timed encounter transitions, enemy AI, damage, XP, or victory rules.

## Part A — Change report and evidence

### What this documentation addition changes

Adds this guide, a recording checklist, and a folder index. No C++ code or binary assets are changed.

### What the underlying work accomplished

1. Imported a textured slime model through a working GLB path.
2. Used a Blueprint child of a C++ enemy for visual configuration.
3. Configured the regular slime class selected by the existing spawner.
4. Introduced a separate boss model and its visual settings.
5. Used an existing presentation component to animate the body from a flattened shape into its normal pose.

### Evidence and limits

| Item | Evidence available | Recording status |
|---|---|---|
| Regular slime GLB import | Developer reported that GLB fixed the visible model and that regular spawner configuration worked | Recapture the working result; original raw clip not located |
| Missing face on earlier import | Developer described the failure; exact underlying cause was not isolated | Explain the observation without inventing a UV diagnosis |
| Boss model | Developer reported creating a separate model; repository contains BP_BossSlime and imported assets | Assignment/material behavior needs an editor check |
| Emergence component | Current header/implementation inspected; Duration, FlattenedScale, saved rest transform, and bottom compensation verified in source | Appearance and imported-mesh behavior need a visual check |
| Historical build/tests | Original combined Module 3 guide reports a build and 100/100 tests at its milestone | Historical evidence only; not a test result for this documentation session |
| New footage, fresh build/package | None performed during this documentation task | Pending |

A reconstructed walkthrough is acceptable. Say it is a recreation on the named checkout. Do not label a fresh clip as footage from the original implementation.

### Sources

- [Original Module 3 workflow guide](../../Module3-CreatingChallengeAndReward/Sprint1/Module3-VerticalSlice-AI-Workflow-and-Recording-Guide.md), Parts C and E.
- [Original spawning/emergence guide](../../Module3-CreatingChallengeAndReward/Sprint1/SCRUM-31-30-38-42-ScriptDocumentation.md), emergence steps and failure notes.
- [Project delivery workflow](../../../process/GrantMoney_How_We_Deliver.md).

## Part B — Prerequisites and file manifest

Open the integrated project with the current enemy foundations available. Record the commit, engine version, map, and Blueprint names. Pull required Git LFS assets using the project's normal workflow.

The existing spawner/run systems provide the demonstration trigger. They are dependencies here, not new Module 2 implementation. A plain actor dragged into the level does not automatically reproduce the spawner's emergence call.

### Source landmarks

Paths below are relative to Game/Source/GrantMoney. Headers are in Public and implementations in Private.

| File pair | What the instructor shows |
|---|---|
| SlimeEnemy.h/.cpp | PlaceholderMesh, saved mesh pose, visual selection for emergence, existing squish settings |
| EnemyEmergenceComponent.h/.cpp | Duration, FlattenedScale, Begin, ComputePose, Finish, Cancel |
| EnemyBase.h/.cpp | Owner starts emergence and handles completion |
| EnemySpawner.h/.cpp | EnemyClass and existing spawn-to-emergence integration |
| BossSlimeEnemy.h/.cpp | Boss visual configuration and runtime material assignment |
| GrantMoneyGameMode.h/.cpp | Existing EnemySpawnerClass configuration |

These classes have other gameplay dependencies. Hand over the integrated checkout or migrate with a separately reviewed dependency list; the five pairs alone are not a compilable standalone project.

### Verified content paths

| Asset | Repository location |
|---|---|
| Regular slime Blueprint | Game/Content/Characters/Slime/BP_SlimeEnemy.uasset |
| Boss Blueprint | Game/Content/Characters/Slime/Boss/BP_BossSlime.uasset |
| Regular imported mesh/material/textures | Game/Content/Characters/Slime/Meshy_AI_textured_slime_mesh_1113054208_texture/ |
| Boss imported mesh/material/textures | Game/Content/Characters/Slime/Boss/Meshy_AI_angry_slime_enemy_1113060549_texture/ |
| Configured spawner Blueprint | Game/Content/Blueprints/BP_EnemySpawner.uasset |
| GameMode Blueprint | Game/Content/Blueprints/BP_GrantMoneyGameMode.uasset |

Use BP_BossSlime, the existing asset name. An earlier narrative suggested BP_BossSlimeEnemy; do not create a duplicate just to match that wording.

The older Characters/Slime/Texture assets and untextured generation are useful historical context. Include them only if needed for the failure demonstration or referenced by the working assets. The file named M_Slime is not automatically the material used by the successful GLB import.

For a separate project, use Unreal's Asset Actions > Migrate and review the dependency list, targeting the destination Content directory. Moving only a mesh file can omit materials and textures. Keep C++ class dependencies available in the destination project.

## Part C — Reproduce and record the setup

### Step 1 — Establish the baseline

1. Open the configured gameplay map.
2. Show the completed player and camera briefly.
3. Identify the current slime class and its visual component.
4. Capture the branch/commit and current asset paths.
5. For a placeholder comparison, use a disposable recording copy. Do not overwrite working Blueprint defaults simply to manufacture a before shot.

**Capture:** 01-baseline.mp4 and 02-checkout-and-assets.png.

**Copilot prompt — inspect first**

> Read CLAUDE.md and applicable AGENTS.md. This is a creature-presentation recording task on an integrated checkout. Inspect SlimeEnemy, EnemyEmergenceComponent, EnemyBase, the relevant EnemySpawner integration, and the boss material setup. Identify the existing visual component, asset class fields, emergence trigger, and runtime material assignment. Do not edit gameplay or binary Unreal assets. Give exact editor instructions and distinguish source findings from settings that require an editor check. Preserve the completed player, camera, lighting, and combat systems.

### Step 2 — Generate or select the textured model

Use the original Meshy project if available. Otherwise describe this as a new example, not recovery of the original generation.

Suggested generation brief:

> A simple low-poly green slime for a stylized third-person survivor game. One rounded gelatinous body, readable friendly monster face, broad base, clear front direction, clean silhouette at a small on-screen size, no scenery, no weapons, no accessories. Supply a textured model.

For the boss, request a separate larger-looking silhouette with an angry face and a distinct palette. Physical size is configured in Unreal; a generation prompt does not define game collision.

Rotate the textured 3D preview and check the face from the front and sides. Export the textured GLB option offered by the tool. Preserve the original export and generation brief with the asset handoff.

**Capture:** 03-textured-model-preview.mp4 and 04-export-settings.png.

### Step 3 — Import and inspect on the actual mesh

1. Import the textured GLB into a dedicated creature folder.
2. Use the importer available in the installed Unreal version and include the mesh, materials, and textures.
3. Inspect the import results. Open the Static Mesh asset itself.
4. Check material slot 0 and the face on the model under neutral lighting.
5. If slot 0 is empty, assign the matching imported material and save.
6. If the mesh is already correct, keep its imported material rather than rebuilding it unnecessarily.

The preview sphere in a Material editor is not a reliable test of how a face texture maps onto this slime. A green preview alone cannot prove the mesh/material pairing is right.

If the face is absent, compare the textured Meshy preview with the imported mesh; inspect the selected material, referenced color texture, and component overrides. The earlier GLB import worked, but the original failure cause was not conclusively isolated.

**Capture:** 05-glb-import.mp4, 06-mesh-face-and-material-slot.png, and an optional clearly labeled failure comparison.

**Copilot prompt — material diagnosis**

> The imported slime has the expected green color, but its face is missing on the actual mesh. Ask for the relevant mesh/material slot and texture settings rather than guessing. Help me compare a clean textured GLB import with the existing setup. Preserve the working import if it already contains correct materials. Do not claim the problem is definitely UVs, and do not generate replacement art or edit .uasset files.

### Step 4 — Configure the regular slime Blueprint

1. Open BP_SlimeEnemy. If recreating it in a separate exercise, create a Blueprint Class with SlimeEnemy as its C++ parent.
2. Select inherited PlaceholderMesh and assign the working imported Static Mesh.
3. Inspect Materials on the component. Clear an obsolete override or assign the matching imported material if an override masks the mesh's default.
4. Fit the visual to the capsule using the mesh component transform. The documented regular capsule is approximately 60 cm wide and tall; inspect the current Blueprint for actual dimensions.
5. Align the model base with the capsule bottom. A bottom-pivot model may need relative Z near -30 for that capsule; a centered pivot may need 0. Confirm visually rather than applying either value blindly.
6. Rotate yaw so the face points with the actor's forward arrow.
7. Keep collision owned by the existing capsule; the visual mesh should not introduce a second blocking body.
8. Compile and save.

Scale the visual component, not the actor/capsule, when the task is just replacing the art. This also gives emergence a meaningful resting scale to preserve.

**Capture:** 07-regular-blueprint-setup.mp4 and 08-regular-transform-and-capsule.png.

### Step 5 — Prove the configured class is spawned

Use the path already active in the map:

- If a placed EnemySpawner controls spawning, set that actor's Enemy Class to BP_SlimeEnemy.
- If the GameMode creates the spawner, open BP_EnemySpawner, set Enemy Class to BP_SlimeEnemy, then confirm BP_GrantMoneyGameMode uses BP_EnemySpawner in Enemy Spawner Class.

Do not introduce another spawner alongside the working one. Play the map and show a newly spawned textured slime. A correct editor preview alone does not prove the runtime class configuration.

**Capture:** 09-spawner-class-settings.png and 10-runtime-textured-slime.mp4.

### Step 6 — Configure the separate boss visual

1. Open the existing BP_BossSlime. Its C++ parent should be BossSlimeEnemy.
2. Assign the boss GLB mesh to PlaceholderMesh.
3. Fit the visual to the current boss capsule and align its face/base. The earlier guide described a roughly 180 cm capsule; confirm current settings.
4. In Class Defaults, set Body Material Base to the imported boss material used for the body.
5. Compile/save and inspect the result in Play.

The boss C++ implementation creates a dynamic material from BodyMaterialBase and applies it to slot 0. Leaving the default material there can replace an otherwise correct imported appearance during Play.

A runtime color flash requires the material to expose the vector parameter named by Color Parameter Name. An imported textured material may not have it. Preserve the textured appearance and record the limitation; a tintable parent material can be a separate follow-up. Do not claim that changing a parameter name creates that parameter.

Use the existing encounter to show the configured boss, or inspect the visual in a recording map. A placed preview proves appearance, not timed encounter spawning or emergence. Boss attack and victory logic remain Module 3 coverage.

**Capture:** 11-boss-blueprint-and-material.png and 12-runtime-boss-appearance.mp4.

### Step 7 — Explain and demonstrate emergence

Read the existing EnemyEmergenceComponent rather than asking AI to create another animation system.

1. The owner calls Begin with its visual component.
2. Begin saves that component's relative scale/location and local bounds.
3. ComputePose interpolates from FlattenedScale to normal scale with smooth easing.
4. Vertical compensation keeps the visual bottom at its resting height.
5. Finish restores the normal pose and broadcasts completion.
6. The owner handles gameplay activation separately. The presentation component itself does not own AI, damage, targeting, or collision.
7. Cancel restores the pose without broadcasting completion.

Source defaults inspected for this guide are Duration = 0.8 seconds and FlattenedScale = (1.25, 1.25, 0.1). Blueprint overrides can differ. A duration of zero completes immediately and should preserve the imported resting transform.

Select the inherited Emergence component to inspect these settings if exposed by the Blueprint. Use the existing spawner path to trigger the effect; a level-placed slime does not necessarily call BeginEmergence. Record one clean close-up and a pause/resume example. Test a second imported scale to verify that the effect returns to that scale rather than unit scale.

Begin is a C++ method, not a BlueprintCallable function in the inspected header. Do not tell the instructor to wire it as an existing Blueprint node. If the demonstration needs a new preview trigger, scope that as a separate implementation with its own review/tests.

**Capture:** 13-emergence-source.png, 14-emergence-closeup.mp4, 15-emergence-pause-resume.mp4, and 16-rest-scale-comparison.png.

**Copilot prompt — explain and verify reuse**

> Inspect EnemyEmergenceComponent, SlimeEnemy's GetEmergenceVisual, and the existing call to BeginEmergence. Explain how saved relative transforms and local bounds preserve the imported model's base and size. Give an editor verification procedure for the regular and boss visuals, zero duration, and pause/resume. Do not add another component or Blueprint trigger. Separate visual checks from automated pose-math tests. If a real bug requires code changes, propose a narrowly scoped fix and its relevant tests before editing.

### Step 8 — Verify and hand over

Record actual outcomes in the companion checklist. Run the existing relevant tests only if code changes are made or the instructor needs fresh technical evidence. This documentation-only addition does not require a gameplay build/test run.

For a packaged demonstration, use the project's current packaging workflow on the named checkout. Capture the actual packaged executable showing the textures and visual behavior. Do not substitute PIE footage for a packaged-build result.

Keep raw footage in the shared course media location, with numbered per-lesson filenames. Commit instructional Markdown and source changes through the project workflow; raw recordings and packaged archives do not belong in Git.

## Part D — AI workflow and useful corrections

| Observed issue or lesson | Human/AI action | Evidence boundary |
|---|---|---|
| Green body but missing face | Compare actual textured model and clean GLB import | GLB success reported; exact original failure cause unknown |
| Material was already supplied | Reuse imported material and check actual mesh assignment | Do not teach rebuilding every supplied material |
| Plain sphere still spawned | Configure Blueprint child and active spawner/GameMode class fields | Developer reported regular setup worked |
| Boss material changes during Play | Inspect BodyMaterialBase and the runtime slot-0 replacement | Source verified; current asset setting needs editor check |
| Emergence must preserve non-unit scale | Reuse saved rest transform; compare finished pose | Current source verified; fresh visual capture pending |
| Earlier work mixed several systems | Bound the lesson to art configuration and presentation | Combat/run dependencies remain explicit |

Prompt blocks here are reproduction prompts, not verbatim transcripts. Keep any new prompt, diff, correction, and verification result alongside the recording notes.

## Part E — Video voice-over and screen script

Suggested length: 8–12 minutes. Adjust to the amount of useful original footage.

| Segment | SAY | SHOW | VERIFY before claiming success |
|---|---|---|---|
| 1. Goal | "The player and camera already work. This lesson configures generated creature art and a reusable entrance animation." | Brief playable baseline, then placeholder and textured model | Correct checkout/map identified |
| 2. Give AI a contract | "I asked Copilot to find the existing visual component and preserve gameplay behavior before suggesting changes." | Inspection prompt and relevant source findings | Findings match source |
| 3. Model and export | "I checked the face on the textured model and exported a GLB for the import workflow." | Meshy preview and export | Actual textured export available |
| 4. Missing face | "An earlier import showed green but lost the face. The GLB import gave us a working mesh/material pair; we did not isolate the original cause." | Actual mesh, material slot, labeled before image if available | Working face visible on mesh |
| 5. Blueprint configuration | "The C++ class owns behavior; the Blueprint chooses the art and its transform." | PlaceholderMesh, materials, capsule, forward arrow | No unintended collision change |
| 6. Spawned result | "The class selected by the active spawner determines what appears during Play." | Class fields and newly spawned slime | Fresh spawn uses the configured Blueprint |
| 7. Boss variation | "The separate boss model uses the same configuration pattern. Its body material is also assigned by code at runtime." | BP_BossSlime and Body Material Base, then Play | Imported appearance survives runtime assignment |
| 8. Emergence | "The animation starts from this mesh's own resting pose. It changes scale and height together to keep the base grounded." | ComputePose and close-up | Bottom remains grounded and final scale matches |
| 9. Verify and hand off | "I checked the configured assets in Play and recorded the outcomes separately from the source inspection." | Completed checklist and package evidence if available | Only performed checks marked passed |

## Part F — Connection to the four Module 2 reviews

These are suggested topics, not completed review scripts or recordings.

| Review | Evidence to discuss |
|---|---|
| Studio Retrospective | What model import/configuration added, and what capture/documentation gaps remained |
| Engineering Review | Separate presentation transforms and configuration from collision and gameplay ownership |
| AI Workflow Review | Inspect first; correct material assumptions; verify actual runtime asset configuration |
| Lead Engineer's Insight | "A valid asset is only useful when the runtime system is configured to use it." Show the spawner and boss material examples |

## Known limitations

- This is an adapted course lesson from later work, using an integrated checkout.
- Existing Module 3 dependencies prevent presenting these files as a standalone Module 2 implementation.
- The documentation task has not generated new models, changed assets, run Unreal, captured footage, or verified a packaged build.
- Boss material parameters, component overrides, and visual framing require the instructor's editor checks.
- Original raw recordings and original Meshy exports still need locating.

