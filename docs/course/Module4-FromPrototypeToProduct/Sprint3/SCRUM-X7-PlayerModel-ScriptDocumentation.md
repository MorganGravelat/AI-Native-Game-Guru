# SCRUM-X7 – Player Character Model Slot

> **Update:** `DA_PlayerVisual` now exists and shows the main character. See `SCRUM-X13-Characters-ScriptDocumentation.md`.

## Module 4 Sprint 3 – Development and Recording Guide

`SCRUM-X7` is a placeholder key; it will be renamed once the Jira issue exists. All Module 4 work is on the single `Module4` branch.

This guide covers the seventh Module 4 feature: giving the player a dedicated character model. **The AI cannot make or import a model**, so this feature is in two halves:

| Half | Who | What |
|---|---|---|
| The slot | The AI (done, tested) | Everything about how the player looks now comes from one data asset. A rigged model, its animations for every state, its size, its placement and its capsule are fields on that asset. An unrigged model works too: it is bobbed, leaned and squashed in code. |
| The model | The developer (§6A) | Generate or pick a model, import it, create the data asset `DA_PlayerVisual` and fill it in. No C++ and no recompiling. |

Until the asset exists **nothing changes**: the player is Epic's Manny with the idle and jog animations, exactly as before.

- **Part A:** change report
- **Part B:** developer implementation guide, with the **Editor steps from a Meshy model to a playing character** in §6A
- **Part C:** AI workflow log
- **Media Capture List:** every screenshot and clip to record, with file names

**Status:** the code and tests are written. The project builds and the Automation tests pass (run by the AI session, 2026-12-18). This feature changes the player character, so the whole `GrantMoney` suite was run at the end: **401 of 401** (391 before this feature, 10 new). **Nothing has been played in the Editor, and no model has been imported.** Every Editor step in §6A is written from knowledge of the Unreal Editor, Meshy and Mixamo, **not from doing it**: menu names can differ between versions, and the two web tools are outside the repository and change often.

**What is and is not evidence in this document:**

| Kind | Meaning |
|---|---|
| Read from source | Taken from reading project or engine source. Not a test. |
| Compiled | UnrealBuildTool finished successfully. Says nothing about behaviour. |
| Automation test | A `GrantMoney.*` Automation test passed in a headless editor run, in a synthetic game world with no screen. The "models" in those tests are the engine's cube and skeletal cube and the project's own Manny animations. |
| Not performed | An Editor or web-tool step the developer has to do. Nobody has done it yet. |
| Developer reported | The developer did it in the Editor and said what they saw. |

At the time of writing the first three apply to the code, and every Editor step is "Not performed".

---

## Jira

| Key | Goal |
|---|---|
| SCRUM-X7 | Introduce a dedicated player character model: the code provides the slot, the animation hooks and exact Editor steps; the developer imports the model. |

**Done when, and where each one is met:**

| Criterion | Met by | Evidence |
|---|---|---|
| One data asset can express a whole rigged model without recompiling: mesh, materials, placement, size, capsule, animations | `UGrantMoneyCharacterVisualData` (the new fields), `AGrantMoneyPlayerCharacter::ApplyVisualDataAsset` | Test `Visual.PlayerVisualData.SkeletalMeshPlacementAnimationsAndTimings` |
| An Animation Blueprint can be used instead of single animations | `AnimClass` (it existed; it still switches the built-in logic off) | Read from source. Not tested: the project has no Animation Blueprint to test with. |
| The built-in animation logic covers idle, jog, jump, fall, land, dash, hurt and death, and empty slots fall back | `FPlayerLocomotion::SelectPose(Input, Slots)` | Tests `Movement.Locomotion.EveryStateHasItsPoseAndItsPriority`, `EmptySlotsFallBackGracefully`, and the unchanged `PoseSelection` |
| A death animation can actually be seen | `DeathScreenDelaySeconds` (0 by default = today's behaviour) | Test `Visual.PlayerVisualData.DeathScreenDelayHoldsTheLossBackForTheDeathPose` |
| An unrigged model works: a static mesh instead of a skeletal mesh | `StaticMesh` on the asset, `ApplyStaticMeshVisual` | Test `Visual.PlayerVisualData.StaticMeshReplacesTheSkeletalMeshAndCanBeUndone` |
| An unrigged model still feels alive: bob, lean, stretch in the air, squash on landing, stretch in a dash | `FStaticCharacterMotion` | Tests `Visual.StaticMotion.*` (4) |
| A capsule change is followed by everything that depends on it | Everything reads the live capsule; `SetPlayerCapsuleSize` keeps the feet where they were | Test `...StaticMeshReplacesTheSkeletalMeshAndCanBeUndone` (radius, feet), §4 "What follows the capsule" (read from source) |
| With no asset, nothing changes | The soft path is simply not found | Test `Visual.PlayerVisualData.MissingAssetKeepsTheBuiltInLook`; the 391 earlier tests |
| A quick way to compare looks | `GrantMoney.PlayerVisual <AssetPath\|none>`, `AGrantMoneyPlayerCharacter::SetVisualData` | The same tests (they call `SetVisualData`). The command itself is not tested. |
| Enemies have their own mesh and material slots | Already true since SCRUM-X3: each enemy's shapes are ordinary components a Blueprint child can swap | Read from source (§6A F). No code changed. |
| Exact Editor steps from a model to a playing character | §6A | **Not performed.** |

---

# Part A – Change Report

## Milestone Summary

The visual data asset grew from six fields to a full description of a character. The player character applies it in one function that can be called again at any time, picks one of eight animation states with a pure function, and, for a model with no skeleton, hangs a static mesh from a pivot at its feet and moves that pivot with pure math. The Game Over screen can be held back long enough for a death animation. No asset was created or changed.

## Files Created

| File | Purpose |
|---|---|
| `Public/StaticCharacterMotion.h`, `Private/StaticCharacterMotion.cpp` | `FStaticCharacterMotionSettings` (the tunables, a field on the asset) and `FStaticCharacterMotion`: the pose of an unrigged model from what the player is doing, the easing between poses, "scale this model to that height" and "stand this model on the ground". No world access. |
| `Private/StaticCharacterMotionTests.cpp` | Its tests (area `GrantMoney.Visual`). |
| `Private/GrantMoneyCharacterVisualDataTests.cpp` | The asset applied to the real player character in a test world (area `GrantMoney.Visual`). |

## Files Modified

| File | Change |
|---|---|
| `Public/GrantMoneyCharacterVisualData.h` | New fields: `StaticMesh`, `MaterialOverrides`, eight state animations, `LandSeconds`, `HurtSeconds`, `DeathScreenDelaySeconds`, `FitHeight`, `bAlignStaticMeshToFeet`, the capsule override and `StaticMotion`. The six old fields are unchanged. |
| `Public/GrantMoneyPlayerCharacter.h`, `.cpp` | `SetVisualData`, `ApplyVisualDataAsset`, `ResetVisualToClassDefaults`, the static mesh route, `SetPlayerCapsuleSize`; `FallAnimation`, `LandAnimation`, `HurtAnimation`, `DeathAnimation` slots and the landing / hurt timers; the tick uses the full state selection; `DeathScreenDelaySeconds` and `FinishDeath`; a dead player ignores move input; `GrantMoney.PlayerVisual`. |
| `Public/PlayerMovementLogic.h`, `.cpp` | `EPlayerLocomotionPose` gains `Fall`, `Land`, `Hurt`, `Death`; `FPlayerLocomotionInput`, `FPlayerAnimationSlots`, the new `SelectPose`, `IsLoopingPose`. The SCRUM-X1 `SelectPose` is kept and calls the new one. |
| `Private/PlayerMovementLogicTests.cpp` | Two new tests. |

## Files Not Changed

- `Game/Content/**`: no `.uasset` was created, edited or read. `/Game/Characters/Player/` does not exist yet; creating `DA_PlayerVisual` there is the developer's step.
- The enemies: their mesh slots already exist (§6A F).
- The game mode and the run controller: the death delay lives entirely on the player. The run simply stays in its current state a little longer.
- `UDashComponent`, `UPickupComponent`, the attacks, the camera: they read the player's location and capsule live, so they follow a capsule change with no code (§4).

---

# Part B – Developer Implementation Guide

## 1. Objective

Make "the player has its own model" a job for the Content Browser: import, create one data asset, fill in fields, press Play.

## 2. Why This System Exists

The model will come from a generator (Meshy) and the animations from somewhere else again (Mixamo, a retarget of Manny's, or nowhere at all). Each of those arrives at a different scale, facing a different way, with or without a skeleton. A system that only accepts "a Manny-compatible skeletal mesh with an Animation Blueprint" would mean a C++ change for each surprise. A data asset with a field for each surprise means none.

## 3. Prerequisites

- Module 2: `UGrantMoneyCharacterVisualData` and the player loading `/Game/Characters/Player/DA_PlayerVisual` if it exists.
- SCRUM-X1: `JumpAnimation` and `DashAnimation` slots, `FPlayerLocomotion::SelectPose`, `UDashComponent::IsDashing`.
- Module 3: `UHealthComponent` (`OnDeath`, `OnHealthChanged`, `IsDead`), `ARunController::RequestLoss`, the slime's squish (`ASlimeEnemy::ComputeSwingPose`), whose "taller means slightly thinner" rule the static motion reuses.

## 4. Architecture Overview

**One asset, two routes**

```
DA_PlayerVisual (UGrantMoneyCharacterVisualData)
        |
        v
AGrantMoneyPlayerCharacter::ApplyVisualDataAsset
        |
        +-- capsule override (feet stay where they are)
        +-- timings: Land Seconds, Hurt Seconds, Death Screen Delay Seconds
        |
        +-- Skeletal Mesh set (or neither mesh set: Manny stays)
        |       mesh, Fit Height, offset / rotation / scale, material overrides
        |       animations:  Anim Class            -> Animation Blueprint, built-in logic off
        |                    Preview Animation     -> one looping animation, built-in logic off
        |                    otherwise             -> built-in logic: one animation per state
        |
        +-- only Static Mesh set
                skeletal mesh hidden
                pivot at the feet  ->  static mesh (aligned to the ground, centred, fitted)
                every tick: FStaticCharacterMotion moves, tips and scales the pivot
```

**The built-in state logic** (`FPlayerLocomotion::SelectPose`). Each tick the character describes itself (`MakeLocomotionInput`: on the ground, vertical speed, ground speed, dashing, dead, just landed, just hurt) and says which slots have an animation (`GetAnimationSlots`). The function returns one pose, in this order:

| Priority | Pose | When | Plays | If the slot is empty |
|---|---|---|---|---|
| 1 | Death | health is zero | once, holds | carries on down the list |
| 2 | Dash | dashing | once, holds | carries on |
| 3 | Fall / Jump | in the air: Fall while going down, Jump while going up | Fall loops, Jump plays once and holds | each stands in for the other; neither = carries on (idle/jog in the air, as before SCRUM-X1) |
| 4 | Hurt | for Hurt Seconds after a hit | once | carries on |
| 5 | Land | on the ground, for Land Seconds after touching down | once | carries on |
| 6 | Jog | ground speed above the threshold | loops | Idle |
| 7 | Idle | otherwise | loops | the previous animation keeps playing |

With only Idle and Jog filled this is exactly the Module 3 behaviour. **Looping is decided by the state, not by the animation asset.**

**Which animation fills a slot.** The asset's, if it names one. Otherwise the character's own (Manny's idle and jog), but only if that animation was made for the skeleton now shown. So a new rig with empty slots stands in its reference pose instead of having Manny's jog forced onto the wrong bones, and Quinn (same skeleton as Manny) keeps them.

**The static route.** The model is a child of an empty pivot component at the bottom of the capsule. The pivot is what moves: scaled for squash and stretch, lifted for the step bob, pitched for the lean. Because the pivot is at the feet, no amount of squashing pushes the feet into the ground, wherever the model's own origin is. `FStaticCharacterMotion::ComputeTargetPose` gives the pose to head for; `Advance` steps the walk phase with ground speed and eases toward the target.

**What follows the capsule** (read from source, and the radius by test):

| System | How it finds the player's size or position | Follows a capsule override? |
|---|---|---|
| Enemy contact damage | `GetSimpleCollisionRadius()` of both actors | Yes |
| Brute slam, Spitter and telegraph hits, attack targeting | `GetSimpleCollisionCylinder()` | Yes |
| Pickup radius | Measured from the player's location (the capsule centre) | Yes; the centre is lower on a shorter capsule |
| Dash | Sweeps the character's own capsule | Yes |
| Camera | Follows the player's location plus `FollowOffset` (50 cm up) on the camera pawn | Yes, but the offset is not scaled: on a very short capsule the camera aims a little above the head. Tune `FollowOffset` on the camera pawn if it bothers you. |
| Player start | Chosen by the game mode with the class's default capsule, before the asset is applied | The capsule is then resized around the feet, so a smaller or larger one still starts standing on the ground. A much wider one could start overlapping a prop. |
| Movement step height, walkable slope | `UCharacterMovementComponent` settings, not the capsule | Unchanged |

**Death.** The Game Over screen pauses the game the instant the run is lost, and the run is lost the instant the player dies. With `DeathScreenDelaySeconds` above 0 the player's death starts a timer instead: the player is dead (cannot be hurt, cannot jump or dash, ignores movement input, stops attacking), the death pose plays, and when the timer ends the run is lost as usual. The run controller already refuses a win, a portal phase or a level completion while the player is dead, so nothing can turn that window into a victory.

## 5. Design decisions

| Decision | Chosen | Why |
|---|---|---|
| Where the model is described | The existing data asset, extended | It already existed, the player already loads it by path, and "edit an asset" is the workflow the developer asked for. |
| Single animations or an Animation Blueprint | Both: single animations by default, `AnimClass` if set | Single animations match how idle and jog already play, need no graph, and are what a retarget or Mixamo produces. An Animation Blueprint is there for blending later. |
| Fall and Jump | Two slots that stand in for each other | One "in the air" clip is the common case (SCRUM-X1 had exactly that); two clips are the better-looking case. |
| Land and Hurt | Short timed windows (0.2 s and 0.3 s) | Without an Animation Blueprint there are no notifies or transitions; a duration is the simplest thing that works. Both are on the asset. |
| Manny's animations on another skeleton | Dropped, with one log line | Otherwise the first thing a developer sees after assigning their mesh is an error per frame or a broken pose. |
| The death delay | A property on the player (and the asset), default 0 | 0 keeps today's behaviour exactly. The delay lives with the animation it is for. |
| Where the delay is implemented | On the player, before the loss is requested | The game mode and the result screen are untouched, and it is testable without a player controller. The cost: the survival clock runs for those extra moments. |
| Unrigged models | A static mesh moved in code | Meshy exports are often unrigged, and an unrigged model that slides around like a statue reads as broken. |
| Where the static mesh sits | Under a pivot at the feet | Squash, stretch and lean are then about the ground, and the model's own origin (often its centre) stops mattering. |
| Size | `FitHeight`: "make it this tall" | The usual import problem is a factor of 100. Saying "180 cm" is easier than finding the right scale. `MeshScale` still multiplies on top. |
| Feet on the ground for a static mesh | Automatic from the model's bounds, after its rotation | "Feet in the ground" is the most common placement mistake. `bAlignStaticMeshToFeet` turns it off for a model whose pivot is already right. |
| Both meshes set | The skeletal mesh wins | A rigged model is always the better choice when there is one. |
| Capsule | Optional override; the feet stay put | Most humanoids fit Manny's capsule. Resizing around the centre would sink a taller capsule into the floor. |
| Swapping at runtime | `SetVisualData` resets to the class defaults first | Applying asset B over asset A must not leave A's animations, capsule or delay behind. |
| Enemies | No change | Each already has its shapes as components a Blueprint child can replace (SCRUM-X3). |
| Hurt feedback for a static mesh | None | A flash needs a material parameter the model's material may not have. Listed under extension ideas. |

## 6. Step-by-Step Implementation

### Step 1 – Read before writing
Read the visual data asset, the player's `ApplyVisualData` and tick, `FPlayerLocomotion`, the slime's squish, where the run is lost on death, and every use of a capsule size in the module. Found: the asset had six fields; the project has only two Manny animations (idle and jog forward); the pause on Game Over is immediate; nothing caches the player's capsule size.

### Step 2 – The state selection
`FPlayerLocomotionInput`, `FPlayerAnimationSlots` and the new `SelectPose`, with tests, keeping the SCRUM-X1 function as a wrapper so its test stays as it was.

### Step 3 – The static motion math
`FStaticCharacterMotion`, with tests, before any component existed.

### Step 4 – The asset and the character
The new fields; `ApplyVisualDataAsset` split into the skeletal and static routes; `ResetVisualToClassDefaults` and `SetVisualData`; the capsule; the timers; the death delay.

### Step 5 – Console command, world tests
`GrantMoney.PlayerVisual`; four tests with the real player character and engine placeholder assets. One failed (§9.1).

### Step 6 – The Editor steps
§6A, written last, from the fields that now exist.

## 6A. Designer / Developer Setup: from a model to a playing character

**Not one of these steps was performed by the AI.** They are written from general knowledge of the tools. Meshy and Mixamo are web services outside the repository: their buttons move. Where a menu name here does not match what you see, the nearest equivalent is what is meant.

Pick a route first:

| Your model | Route | Result |
|---|---|---|
| Has a humanoid skeleton (rigged in Meshy, or through Mixamo) | **A, B, C, E** | Real animations for every state you have a clip for. |
| Has no skeleton and you do not want to rig it | **A, D, E** | The model hops, leans and squashes in code. Works in ten minutes. |

You can do route D first to see the model in the game today, and A–C later: the same asset holds both, and the skeletal mesh wins when both are set.

### A. Get the model out of the generator

1. **Pose.** Generate (or re-generate) the character standing upright in a **T-pose or A-pose**, arms away from the body, legs slightly apart. Auto-riggers fail on arms that touch the torso. For the unrigged route any standing pose is fine.
2. **Rigging, if you want route B.** Either:
   - *In Meshy:* use its rigging / animation feature on the model if your plan has it, and export with the skeleton. Unverified by the AI.
   - *Through Mixamo* (mixamo.com, free with an Adobe account): export the model from Meshy as **FBX**, then in Mixamo **Upload Character**, place the chin, wrist, elbow, knee and groin markers, let it rig, and **Download** as **FBX Binary (.fbx)**, **T-pose**, **With Skin**. Unverified by the AI.
3. **Format.** **FBX** for a rigged model. **FBX or GLB** for an unrigged one. Export textures with it.
4. **Scale.** Unreal works in centimetres: a person is about **180** units tall. If the tool has an export scale or unit setting, choose centimetres. If it does not, don't worry: `Fit Height` on the data asset fixes it (step E).
5. Keep the downloaded file **outside** `Game/Content` (for example `C:\Dev\Media\Module4\Models\`). The Editor makes its own `.uasset` copies.

### B. Import a rigged model (Skeletal Mesh)

1. In the Content Browser, create the folder `Content/Characters/Player`.
2. Drag the `.fbx` into it (or **Import**).
3. In the import dialog: **Skeletal Mesh** on, **Skeleton** left empty (a new one is created), **Import Animations** off (this file is the character, not a clip), materials and textures on. Import.
4. You should now have a Skeletal Mesh (rename it `SK_Player`), its Skeleton, a Physics Asset, materials and textures.
5. Open `SK_Player`. In the viewport's info text find **Approx Size**. The middle-to-large number should be near 180. If it reads 1.8 or 18000, either re-import with **Import Uniform Scale** 100 or 0.01, or leave it and use `Fit Height` (step E).
6. Check the materials are not grey: if they are, open each material and reconnect the Base Color texture, or re-import with textures next to the FBX.

### C. Get animations onto the model's skeleton

The built-in logic wants single animation assets (**Animation Sequences**) made for `SK_Player`'s skeleton. The project itself only has two for Manny: `MM_Idle` and `MF_Unarmed_Jog_Fwd`. Two ways to get more; they can be mixed.

**C1. Retarget Manny's (and the Third Person template's) animations with the IK Retargeter**

1. Optional, for jump, fall and land clips: Content Browser → **Add → Add Feature or Content Pack → Third Person → Add to Project**. This adds more `MM_*` animations for Manny (jump, fall loop, land) under `Content/Characters/Mannequins/Animations`. Unverified by the AI.
2. In `Content/Characters/Mannequins/Anims/Unarmed`, select `MM_Idle` and `MF_Unarmed_Jog_Fwd` (and any others), right-click → **Retarget Animations**.
3. In the dialog: **Source Skeletal Mesh** `SKM_Manny_Simple`, **Target Skeletal Mesh** `SK_Player`, leave the retargeter on automatic generation. Check the preview: the target should mirror the source.
4. **Export Animations** to `Content/Characters/Player/Anims`.
5. If automatic generation refuses the skeleton (unusual bone names), the manual way is: create an **IK Rig** for `SK_Player` (right-click → Animation → Retargeting → IK Rig), define a retarget root (the pelvis) and chains (spine, head, each arm, each leg) with the same chain names as Manny's IK Rig, create an **IK Retargeter** from Manny's IK Rig to yours, then export from there. A Mixamo skeleton is a standard case and should not need this.

**C2. Use Mixamo's own animations** (only for a model rigged in Mixamo)

1. In Mixamo, with your character loaded, pick an animation, tick **In Place** where the option exists (running, walking), and **Download** as **FBX Binary**, **Without Skin**.
2. Useful clips: an idle, a run (in place), a jump, a falling idle, a landing, a dash or dodge, a hit reaction, a dying.
3. Drag each `.fbx` into `Content/Characters/Player/Anims`. In the import dialog set **Skeleton** to `SK_Player`'s skeleton, **Import Mesh** off, **Import Animations** on.
4. A Mixamo skeleton has no root bone: a clip that was not exported In Place will slide the mesh away from the capsule and snap back. Re-download it In Place.

### D. Import an unrigged model (Static Mesh)

1. Create `Content/Characters/Player` if it is not there. Drag the `.fbx` or `.glb` in.
2. In the import dialog: **Skeletal Mesh** off (a Static Mesh), **Combine Meshes** on so the character is one mesh, materials and textures on. Import.
3. Rename the Static Mesh `SM_Player`. Open it and check its materials.
4. Nothing else: no collision is needed (the mesh is only a picture), and its pivot does not matter.

### E. Create and fill `DA_PlayerVisual`

1. Content Browser → `Content/Characters/Player` → right-click → **Miscellaneous → Data Asset**.
2. In the class list pick **Grant Money Character Visual Data**. Name the asset exactly **`DA_PlayerVisual`**. (The player looks for `/Game/Characters/Player/DA_PlayerVisual`. Any other name or folder is ignored at start, though `GrantMoney.PlayerVisual` can still load it.)
3. Open it and fill in:

| Category → Field | Rigged model | Unrigged model |
|---|---|---|
| Visual → **Skeletal Mesh** | `SK_Player` | empty |
| Visual → **Static Mesh** | empty | `SM_Player` |
| Visual → **Material Overrides** | Usually empty. Add entries only to replace a material: entry 0 goes on slot 0. | Same |
| Animation → **Anim Class** | Empty, unless you built an Animation Blueprint (then nothing under States is used) | n/a |
| Animation → **Preview Animation** | Empty (it loops one clip and turns the states off) | n/a |
| Animation → States → **Idle / Jog** | Your idle and run clips. Required: without them the model stands in its reference pose. | n/a |
| States → **Jump / Fall / Land / Dash / Hurt / Death** | Whatever you have. Each empty one falls back (§4). | n/a |
| States → **Land Seconds / Hurt Seconds** | 0.2 / 0.3, or the length of the clip | Land Seconds also sets how long the landing squash lasts |
| States → **Death Screen Delay Seconds** | About the length of the Death clip (for example 1.5). 0 = the Game Over screen appears at once and the clip is never seen. | 0.5 shows the model flatten before Game Over |
| Placement → **Fit Height** | 180 (or the height you want). 0 if the import size was already right. | Same |
| Placement → **Mesh Rotation** | (0, −90, 0) as for Manny. If the character runs sideways or backwards, change **Yaw** in steps of 90. | Start with (0, 0, 0) and change Yaw in steps of 90 until it faces the way it walks. If it lies on its back or its face, set **Pitch** or **Roll** to ±90. |
| Placement → **Mesh Offset** | (0, 0, 0). If the feet float or sink, change Z. | (0, 0, 0): the feet are placed automatically. |
| Placement → **Mesh Scale** | (1, 1, 1) | Same |
| Placement → **Align Static Mesh To Feet** | n/a | On |
| Capsule → **Override Capsule** | Off, unless the model is clearly smaller or larger than a person | Same |
| Capsule → **Capsule Radius / Half Height** | Half the model's width at the shoulders / half its height. Manny is 34 / 88. | Same |
| Static Motion | n/a | Leave the defaults first (§7) |

4. **Save** the asset.
5. Type `GrantMoney.SkipMainMenu 1` in the Editor's Cmd box and press **Play**. The player is your model.
6. To compare while playing: `GrantMoney.PlayerVisual none` (Manny) and `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual` (yours). After changing a field in the asset during Play, type the second command again to re-apply it.
7. `show collision` draws the capsule: check the model fits inside it, roughly.
8. **Git.** The new `.uasset` files (mesh, skeleton, physics asset, materials, textures, animations, the data asset) are binary and already covered by Git LFS in `.gitattributes` (`*.uasset`, and `*.fbx` / `*.glb` for sources). Add them by path, and check with `git lfs ls-files` that they are listed before committing. Don't commit the downloaded source files unless you mean to.

### F. The same for an enemy (nothing new in code)

Each Module 4 enemy builds its look from ordinary components under a `VisualRoot` at its feet, so no data asset is needed:

| Enemy | Components to swap in a Blueprint child |
|---|---|
| Slime, Boss Slime | `PlaceholderMesh` (the boss also has **Boss\|Visual → Body Material Base**) |
| Brute | `BodyMesh`, `HeadMesh` |
| Flyer | `BodyMesh`, `WingMesh` |
| Spitter | `BodyMesh`, `MouthMesh` |
| Archer | `BodyMesh`, `HeadMesh`, `BowMesh` |

Create a Blueprint child of the enemy class, select the component, change **Static Mesh** and its material (or untick **Visible** and add your own mesh under `VisualRoot`). The full steps are in the SCRUM-X3 guide, §6A. These are static meshes: a rigged, animated enemy would be new work.

## 7. Tunable values

**`DA_PlayerVisual`** (`UGrantMoneyCharacterVisualData`)

| Field | Default | Effect |
|---|---|---|
| Skeletal Mesh / Static Mesh | empty | The model. Skeletal wins if both are set. Both empty keeps Manny. |
| Material Overrides | empty | Replacement materials by slot number. |
| Anim Class | empty | An Animation Blueprint; turns the state logic off. |
| Preview Animation | empty | One looping animation; turns the state logic off. |
| Idle, Jog, Jump, Fall, Land, Dash, Hurt, Death Animation | empty | One animation per state (§4). |
| Land Seconds | 0.2 | How long the land animation, or the static landing squash, lasts. |
| Hurt Seconds | 0.3 | How long the hurt animation shows after a hit. |
| Death Screen Delay Seconds | 0 | Seconds between death and the Game Over screen. 0–5. |
| Mesh Offset | (0, 0, 0) | Added to the feet position. |
| Mesh Rotation | (0, −90, 0) | Turns the model to face the way the player walks. |
| Mesh Scale | (1, 1, 1) | Multiplies the size (after Fit Height). |
| Fit Height | 0 | If above 0, the model is scaled to stand this many cm tall. |
| Align Static Mesh To Feet | on | Static mesh: lowest point on the ground, centred on the player. |
| Override Capsule, Capsule Radius, Capsule Half Height | off, 34, 88 | The collision capsule. |

**Static Motion** (same asset; static meshes only)

| Field | Default | Effect |
|---|---|---|
| Enabled | on | Off = a rigid statue. |
| Reference Speed | 600 cm/s | The ground speed at which the walk motion is at full strength. |
| Walk → Bob Height | 8 cm | Height of the hop on each step. |
| Walk → Bob Frequency | 2.6 Hz | Steps per second at full speed. |
| Walk → Walk Squash | 0.06 | Taller / flatter by 6% on each step. |
| Walk → Lean Degrees | 10 | Forward lean at full speed. |
| Jump → Jump Stretch / Fall Stretch | 0.15 / 0.08 | Taller while rising / falling. |
| Jump → Stretch Reference Speed | 800 cm/s | Vertical speed for the full stretch. |
| Jump → Land Squash | 0.25 | Flatter on touchdown, fading over Land Seconds. |
| Dash → Dash Stretch | 0.3 | Longer front to back while dashing. |
| Dash → Dash Lean Degrees | 22 | Lean into the dash. |
| Death → Death Squash | 0.7 | How flat the model ends up when the player dies. |
| Blend Speed | 12 | How quickly it eases between poses. 0 snaps. |

**`AGrantMoneyPlayerCharacter`** (Class Defaults; a data asset overwrites the last three)

| Property | Default | Effect |
|---|---|---|
| Animation → Fall / Land / Hurt / Death Animation | empty | The same slots for the built-in Manny look. |
| Animation → Land Pose Seconds / Hurt Pose Seconds | 0.2 / 0.3 | As Land Seconds / Hurt Seconds. |
| Animation → Death Screen Delay Seconds | 0 | As on the asset. |

**Console** (not in shipping builds)

| Command | Effect |
|---|---|
| `GrantMoney.PlayerVisual <AssetPath>` | Applies that visual data asset to the player now. The path is what the Content Browser's **Copy Reference** gives, or just `/Game/Characters/Player/DA_PlayerVisual`. |
| `GrantMoney.PlayerVisual none` | Back to the built-in Manny. |
| `GrantMoney.PlayerVisual` | Logs which asset is applied. |

## 8. AI Prompts by Stage

| Stage | Prompt |
|---|---|
| Inspection | "Read GrantMoneyCharacterVisualData, the player character's ApplyVisualData and Tick, FPlayerLocomotion, the slime's squish, and what happens between the player's health reaching zero and the Game Over screen. List every place in the module that uses a capsule size. Which Manny animations does the project actually have?" |
| Plan | "I am going to make the player model in Meshy and I cannot tell you yet whether it will be rigged. You cannot import it. Make the code side so that importing it is only Editor work: one data asset that can describe a rigged model with an animation per state, or an unrigged static mesh, plus its size, placement, materials and capsule. With no asset, nothing may change. Show me the plan before writing code." |
| States | "Extend the built-in animation logic to idle, jog, jump, fall, land, dash, hurt and death as a pure function: what the player is doing and which slots have an animation in, one pose out. An empty slot must fall back, and with only idle and jog it must behave exactly as today. Test it." |
| Death | "The Game Over screen pauses the game at once, so a death animation would never be seen. Check the timing, then add a delay that defaults to 0 so nothing changes unless I set it. A dying player must not move, attack, or win." |
| Unrigged | "If the model has no skeleton I still want it to feel alive: a hop and a squash on each step, a lean with speed, taller in the air, flat on landing, stretched in a dash. Pure math first, with tests. Reuse the slime's rule for keeping the bulk the same." |
| Import mistakes | "Meshy exports come in at the wrong scale, with the pivot in the middle, sometimes lying down. Give the asset a 'make it this tall' field and stand a static mesh on the ground from its bounds, after its rotation." |
| Capsule | "Let the asset change the capsule, keep the feet where they are when it does, and tell me which systems follow the new size and which do not." |
| Comparison | "A console command to swap the visual data asset while playing, and back to Manny, for before and after shots." |
| Editor steps | "Write the exact Editor steps from a Meshy model to a playing character for both routes, including retargeting Manny's animations and the Mixamo route. Say plainly which of it you have not done and cannot check." |
| Verification | "Test the state selection, the static motion math, and the asset applied to the real player with engine placeholder meshes: components, visibility, capsule, feet, undo. Run the areas you touched, then the whole suite. Tell me what only I can check." |

## 9. Common Mistakes

### 9.1 A destroyed component came back under the same name (happened during this work)
The static mesh and its pivot were created with fixed names. Applying a second asset destroyed the old components and created "new" ones with the same names, and the test that compared the old and new component found them to be the same object: Unreal reuses an object that still exists under that name, and a destroyed component still exists until it is garbage collected. The components now get unique names (`MakeUniqueObjectName`). First run of the `Visual` tests: 7 of 8; after the fix 8 of 8.

### 9.2 Mistakes the developer is likely to meet in the Editor (none of these has been seen; they are the known traps)

| What you see | Why | Fix |
|---|---|---|
| The player is still Manny | The asset is not at `/Game/Characters/Player/DA_PlayerVisual`, is not of class Grant Money Character Visual Data, or was not saved | Rename / move / save. The Output Log says "…DA_PlayerVisual not found. Using built-in Manny defaults." when it is not found. |
| A giant or a speck | The model was exported in metres, or at 100× | Set **Fit Height** to 180. |
| Lying on its back or face | The model's up axis is not Z | **Mesh Rotation** Pitch or Roll ±90. (Or re-import with the import dialog's axis conversion options.) |
| Walks sideways or moonwalks | The model does not face the way Manny does | **Mesh Rotation** Yaw in steps of 90. |
| Feet in the ground, or floating (rigged) | The skeleton's root is not at the feet, or the capsule half height does not match the model | **Mesh Offset** Z; or override the capsule so its half height is half the model's height. |
| Grey or checkerboard model | Textures were not imported or not connected | Re-import with textures beside the file, or reconnect them in each material; or use **Material Overrides**. |
| Stands in a T-pose and never animates | Idle and Jog are empty and Manny's were dropped because the skeleton is different (the log says so once per slot) | Fill **Idle** and **Jog** with animations made for *this* skeleton (§6A C). |
| The states do nothing although they are filled | **Anim Class** or **Preview Animation** is set: either turns the state logic off | Clear them. |
| The run animation jerks back once per loop | The clip is not a clean loop, or it was not exported In Place | Re-export In Place / trim the clip. Looping itself is automatic for Idle, Jog and Fall; no setting on the animation asset is needed. |
| The model slides away and snaps back while running | Root motion in the clip (a Mixamo clip without In Place) | Re-download In Place. |
| The death animation never plays | **Death Screen Delay Seconds** is 0, so the game pauses at once | Set it to about the clip's length. |
| Enemies hit from too far, or the player no longer fits between props | A capsule override that is too wide | Lower **Capsule Radius**. `show collision` shows it. |
| An edit to the asset during Play changes nothing | The asset is read when it is applied | `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual` again. |
| A static model tips over oddly when leaning | Its rotation was fixed with Pitch or Roll and the lean is about the wrong axis | It should not: the lean is applied to the pivot, not the model. If it does, tell the AI. |
| The model is there in the Editor but missing in a packaged build | The asset is only reached through a path in C++ | Project Settings → Packaging → **Additional Asset Directories to Cook** → add `/Game/Characters/Player`. Not tried. |

### 9.3 Avoided on paper (not hit, but worth knowing)
- Putting Manny's jog on another skeleton. The character now checks.
- Resizing a capsule about its centre sinks a taller one into the floor. `SetPlayerCapsuleSize` moves the player so the feet stay put.
- Applying a second asset over the first would leave the first one's animations, capsule and delay behind. `SetVisualData` starts from the class defaults every time.
- A death delay makes the player controllable while dead. Move input is ignored while dead, the dash is cancelled and the attacks are switched off.

## 10. Verification

### Performed

| Run | Result |
|---|---|
| `python scripts/run_tests.py --filter GrantMoney.Visual` (first build; it compiled first time) | 7 of 8 (§9.1), then 8 of 8 |
| `--filter GrantMoney.Movement` | 19 of 19 |
| `--filter GrantMoney` (the whole suite) | 401 of 401 |

Per area (before → now): Visual 0 → 8, Movement 17 → 19. Every other area is unchanged and still passing, including Run 37 (the existing "dying loses the run at once" tests, which now go through `FinishDeath`).

What the world tests use: the real `AGrantMoneyPlayerCharacter`, visual data assets made in memory, the engine's cube (`/Engine/BasicShapes/Cube`) as the unrigged model, the engine's `SkeletalCube` as "another rig", the engine's basic shape material, and the project's two Manny animations standing in for hurt, fall and death clips. The player is frozen in mid-air (no ground in a test world), so nothing in these tests walks, jumps or dashes: the motion in those states is covered by the pure-math tests only.

### Pending: not verified in the Editor

None of the following has been done or observed:

- **Every step of §6A**: generating, rigging, exporting, importing, retargeting, creating the data asset.
- A real rigged model in the game: its size, facing, feet, materials.
- Any animation actually playing on a new skeleton: idle, jog, jump, fall, land, dash, hurt, death, and how the hard cuts between them look (there is no blending without an Animation Blueprint).
- The jump / fall split and the land window by eye: whether 0.2 s is right for a real landing clip.
- The death delay in play: the death clip, enemies around a dead player, the Game Over screen arriving afterwards.
- A real unrigged model: the automatic feet alignment, the centring, a rotated model.
- The static motion by eye: bob, squash, lean, air stretch, landing squash, dash stretch, the death flatten, and whether the defaults suit a real model.
- A capsule override in play: against enemies, props, ramps, the terrain steps, and the camera on a short character.
- `AnimClass` with a real Animation Blueprint.
- `GrantMoney.PlayerVisual` as typed, with a real asset path.
- A packaged build finding the asset.

**Developer check (yes/no):** answer the ones for the route you took.

1. With no `DA_PlayerVisual`, is the player still Manny, idling and jogging as before?
2. After creating `DA_PlayerVisual` with your model, is the player your model on the next Play?
3. Is it the right size, facing the way it walks, with its feet on the ground and its textures showing?
4. (Rigged) Does it idle when standing and run when moving?
5. (Rigged) Does a jump show the jump clip on the way up and the fall clip on the way down, and the land clip on touchdown?
6. (Rigged) Does a dash show the dash clip, and a hit the hurt clip?
7. With Death Screen Delay Seconds set, does the death clip play before the Game Over screen, with the player unable to move meanwhile?
8. With the delay at 0, does Game Over appear at once, as before?
9. (Unrigged) Does the model hop and lean when walking, stretch in a jump, squash on landing and stretch forward in a dash?
10. (Unrigged) Do its feet stay on the ground through all of that?
11. Does `GrantMoney.PlayerVisual none` turn the player back into Manny, and the asset path back into your model?
12. With a capsule override and `show collision`, does the capsule match the model, and do enemies touch it where it looks like they should?
13. Does everything else still work with the new model: pickups fly to it, attacks fire from it, the camera follows it?

Per the project workflow these are asked as a yes/no quiz; this guide will record only whether everything was confirmed.

## 11. Known Limitations

- No model, no rig and no new animation exists in the repository. The slot is empty.
- The project has only two Manny animations (idle, jog forward). Jump, fall, land, dash, hurt and death clips have to come from the Third Person content pack plus a retarget, or from Mixamo.
- Single animations cut from one to the next. There is no blending, no blend space for walking versus running, and no upper-body layer. An Animation Blueprint (`AnimClass`) is the way to get those, and then it has to read the player's state itself.
- Land and Hurt are fixed-length windows, not driven by the clip's length.
- The death delay keeps the run in its current state: the survival clock and the spawner run for those extra moments.
- A static model has no hurt feedback and no attack animation.
- The static motion leans and stretches along the direction the player faces, not the direction of travel (they are the same except during knockback).
- The camera's follow offset is not scaled with a capsule override.
- The player start is chosen with the default capsule.
- The enemies' "model slots" are static mesh components: there is no skeletal-mesh route for an enemy.
- A visual data asset is read when applied. Editing it during Play needs `GrantMoney.PlayerVisual` again.
- Packaged builds were not checked (§9.2, last row).

## 12. Extension Ideas

- A hurt flash for any model, through a material parameter collection or a material override.
- An Animation Blueprint for the player with a walk/run blend space and blended transitions, reading `MakeLocomotionInput`.
- Attack animations (a cast for the orb, a spin for the shockwave) as extra slots.
- A second data asset per level (a desert outfit, a hell outfit), chosen by the level definition.
- The same data asset approach for enemies, with a skeletal route.
- A character-select panel in the main menu that calls `SetVisualData`.

---

# Part C – AI Workflow Log

| Step | What the AI did | Human decision / correction |
|---|---|---|
| 1 | Read the visual data asset, the player character, the locomotion logic, the slime's squish, the loss-on-death path and every capsule use. Listed the project's Manny animations by file name (two). | The developer had agreed in the Module 4 plan: the AI provides the slot, the animation hooks for jump and dash and exact Editor steps; the developer imports the model. |
| 2 | Wrote the state selection and the static motion math with their tests, then the asset's new fields and the character's two routes, the capsule, the timers, the death delay and the console command. The first build compiled. | None needed. |
| 3 | Ran the `Visual` tests: 7 of 8. A re-created component was the destroyed one under the same name (§9.1). Unique names; 8 of 8. `Movement`: 19 of 19. | None needed. |
| 4 | Ran the whole suite: 401 of 401. | None needed. |
| 5 | Wrote §6A from the fields that exist, marking every step as not performed. | Every Editor step, and every play check, is the developer's (§10 Pending). |

---

# Media Capture List

Save to `C:\Dev\Media\Module4\Sprint3\SCRUM-X7\` (outside the repository). Record what actually happens. Shots 03 to 09 need the Editor steps of §6A done first; if you take only one route, skip the other route's rows.

**Setup (off camera):**
- `GrantMoney.SkipMainMenu 1` in the Editor's **Cmd** box, so Play goes straight into the run.
- After pressing Play: `GrantMoney.PlayerHealth 100000`, `GrantMoney.SpawnerEnabled 0`, `GrantMoney.ClearEnemies` for clean shots of the player alone.
- `GrantMoney.PlayerVisual none` shows Manny; `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual` shows your model and re-reads the asset.
- For the unrigged shots without touching your main asset: create a second data asset `DA_PlayerVisual_Static` (same class), set only **Static Mesh** and **Fit Height** 180, and apply it with `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual_Static`.
- `GrantMoney.DamagePlayer 5` is one small hit (set `GrantMoney.PlayerHealth 100` first so it is not fatal and shows on the bar); `GrantMoney.DamagePlayer 1000000` kills.
- `slomo 0.3` slows the game for the jump and dash shots; `slomo 1` restores it. `show collision` draws the capsule.
- Space jumps, Left Shift dashes.
- Don't save the map.

| File | What to record |
|---|---|
| `01a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | The **Plan** prompt from §8 in the AI chat. |
| `01b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | The AI's reply listing the two routes (rigged, unrigged) and saying it cannot import the model, if you have it. |
| `02a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | `Private/PlayerMovementLogic.cpp`: the whole of `FPlayerLocomotion::SelectPose(const FPlayerLocomotionInput&, const FPlayerAnimationSlots&)`. |
| `02b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | `Private/StaticCharacterMotion.cpp`: the whole of `ComputeTargetPose`. |
| `02c-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | `Private/GrantMoneyPlayerCharacter.cpp`, `ApplyVisualDataAsset`: from the top of the function to the end of the `Resolve` lambda. |
| `02d-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Same file: `ApplyStaticMeshVisual`, from the pivot's creation to `AddInstanceComponent(StaticVisualMesh)`. |
| `02e-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Same file: `HandleHealthDepleted` and `FinishDeath`. |
| `03a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | The import dialog for your model's file, with the Skeletal Mesh (route B) or Static Mesh (route D) settings of §6A visible, before clicking Import. |
| `03b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | The imported mesh open in its editor with **Approx Size** readable in the viewport. |
| `03c-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Route C1 only: the **Retarget Animations** dialog with Manny as the source, your mesh as the target and the preview showing both. |
| `04a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Creating the asset: the **Pick Class For Data Asset Instance** list with **Grant Money Character Visual Data** selected. |
| `04b-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | `DA_PlayerVisual` open, filled in: the **Visual** and **Animation** categories with **States** expanded. |
| `04c-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Same asset: **Placement** and **Capsule**. |
| `04d-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | Unrigged route only: `DA_PlayerVisual_Static` open with **Static Motion** fully expanded (the defaults of §7). |
| `05-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` | Before and after. Play, `GrantMoney.PlayerVisual none`: run a short circle as Manny. Then `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual`: the model changes on the spot; run the same circle. |
| `06-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` | Rigged route, every state. As your model: stand (idle), run (jog), `slomo 0.3` and jump once on the spot and once while running (jump, fall, land), dash, `slomo 1`. `GrantMoney.PlayerHealth 100`, `GrantMoney.DamagePlayer 5` (hurt). Then `GrantMoney.DamagePlayer 1000000`: the death clip plays, then the Game Over screen appears. |
| `07-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` | Unrigged route. `GrantMoney.PlayerVisual /Game/Characters/Player/DA_PlayerVisual_Static`. Walk slowly, then at full speed (the hop and the lean grow with speed). `slomo 0.3`: jump (taller in the air, flat on landing), dash (stretched and leaning), `slomo 1`. Set **Death Screen Delay Seconds** to 0.5 in the asset, re-apply it with the same command, `GrantMoney.DamagePlayer 1000000`: the model flattens, then Game Over. |
| `08-SCRUM-X7-PlayerModel-ScriptDocumentation.mp4` | Fixing an import in the asset, live. With the static asset applied and Play running, open `DA_PlayerVisual_Static` beside the viewport: set **Fit Height** to 0 and re-apply with the command (the model is whatever size it was exported at); set it to 180 and re-apply (right size); change **Mesh Rotation** Yaw by 90 and re-apply (it faces sideways), then put it back. |
| `09a-SCRUM-X7-PlayerModel-ScriptDocumentation.png` | The capsule. In the asset tick **Override Capsule** and set a radius and half height that suit your model, re-apply, `show collision`: the model inside its capsule, standing on the ground. `show collision` again to turn it off. |
