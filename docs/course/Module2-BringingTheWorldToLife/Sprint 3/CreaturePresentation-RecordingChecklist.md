# Creature Presentation — Recording and Asset Handoff Checklist

Companion: [development and recording guide](CreaturePresentation-ScriptDocumentation.md).

Stored in Module2/Sprint2 by request; planned editorial use is the new Module 2 Sprint 3 lesson. Preserve completed Sprint 1–2 videos.

## Session details

| Field | Fill in before recording |
|---|---|
| Recorder/date | Pending |
| Git branch and commit | Pending |
| Unreal version | Pending |
| Demonstration map | Pending |
| Regular/boss Blueprint asset paths | Pending |
| Shared raw-media location | Pending |
| Original recording or reconstructed walkthrough | Pending |
| Final video title/sprint designation | Pending |

## Shot list

All rows start Pending. A filename below is a requested capture, not evidence that the file exists.

| ID | Filename | Show | Status |
|---|---|---|---|
| 01 | 01-baseline.mp4 | Working player/camera and the creature lesson starting point | Pending |
| 02 | 02-checkout-and-assets.png | Commit, map, relevant Blueprint/content paths | Pending |
| 03 | 03-textured-model-preview.mp4 | Rotate textured Meshy model and show face | Pending |
| 04 | 04-export-settings.png | Textured GLB export choice | Pending |
| 05 | 05-glb-import.mp4 | Import and open the resulting Static Mesh | Pending |
| 06 | 06-mesh-face-and-material-slot.png | Face on actual mesh and assigned material | Pending |
| 07 | 07-regular-blueprint-setup.mp4 | Mesh assignment, alignment, scale, component overrides | Pending |
| 08 | 08-regular-transform-and-capsule.png | Visual fit against collision capsule | Pending |
| 09 | 09-spawner-class-settings.png | Active spawner Enemy Class and GameMode path where relevant | Pending |
| 10 | 10-runtime-textured-slime.mp4 | Newly spawned configured regular slime | Pending |
| 11 | 11-boss-blueprint-and-material.png | BP_BossSlime mesh and Body Material Base | Pending |
| 12 | 12-runtime-boss-appearance.mp4 | Boss retains its intended imported appearance in Play | Pending |
| 13 | 13-emergence-source.png | Saved rest pose and ComputePose bottom compensation | Pending |
| 14 | 14-emergence-closeup.mp4 | Existing spawner triggers ground-emergence effect | Pending |
| 15 | 15-emergence-pause-resume.mp4 | Pause freezes effect; resume completes it | Pending |
| 16 | 16-rest-scale-comparison.png | Mesh settings and finished pose preserve configured size | Pending |
| 17 | 17-verification-results.png | Actual pass/fail notes and unresolved items | Pending |
| 18 | 18-packaged-presentation.mp4 | Optional packaged executable showing working visuals | Pending |

Capture readable prompts and relevant source findings as additional numbered screenshots. Keep source screenshots short enough to read in the final video.

## Manual verification record

Use Pass / Fail / Not run; add the clip or log reference. None has been performed for this documentation addition.

| Check | Result | Evidence/notes |
|---|---|---|
| Regular slime face/material correct on actual mesh | Not run | |
| Newly spawned slime uses BP_SlimeEnemy | Not run | |
| Mesh scale/base/facing align to capsule/forward arrow | Not run | |
| Visual replacement introduces no extra blocking collision | Not run | |
| Boss material correct after runtime slot-0 assignment | Not run | |
| Emergence base stays near its resting ground height | Not run | |
| Non-unit mesh scale preserved at finish | Not run | |
| Duration zero completes without flattening/resetting scale | Not run | |
| Pause/resume preserves animation progress | Not run | |
| Existing gameplay still works on the demonstration checkout | Not run | |
| Packaged executable includes required assets and shows them correctly | Not run | |

If code changes become necessary, record the targeted automated test names, commands, actual results, and commit separately. Do not copy historical test totals into a fresh result column.

## Asset handoff

- [ ] Original textured GLB exports, if available; identify recreated exports clearly.
- [ ] Generation prompts and original Meshy project/export reference, if available.
- [ ] Working regular slime mesh, material, and referenced textures.
- [ ] Working boss mesh, material, and referenced textures.
- [ ] BP_SlimeEnemy and BP_BossSlime.
- [ ] Configured spawner/GameMode assets used by the demonstration.
- [ ] Integrated source checkout/commit and engine version.
- [ ] For project migration, dependency list reviewed in Unreal; destination has required C++ classes.
- [ ] Import settings and component/material overrides captured.
- [ ] No unnecessary historical failed assets added to the runtime package.
- [ ] Raw footage uploaded to shared course media; filenames match this checklist.
- [ ] Packaged-build download location and actual verification result supplied, if produced.

## Editor handoff

- [ ] Do not repeat player creation, locomotion, camera follow, or skybox lessons already recorded.
- [ ] Label this as an adapted/reconstructed lesson where appropriate.
- [ ] Use BP_BossSlime, the existing repository asset name.
- [ ] Teach boss visual configuration here; retain boss combat/run progression in Module 3.
- [ ] Separate source inspection, developer-reported history, and fresh verification.
- [ ] Read all captions and voice-over claims against the actual recorded result.
- [ ] Leave failures and unrecorded checks visible in the production notes.

