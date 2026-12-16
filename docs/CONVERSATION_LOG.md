# Dynamic Media troubleshooting conversation log

**Scope:** Windows x64 build/compile/test repair for `dvs-studio/dynamic-media`.
**Branch:** `main`.
**Recorded:** 2026-12-14.
**Current verified head:** `32fcae7663f147cceff36029db46daad88584d99`.

This log preserves the user requests and assistant findings/results from the current troubleshooting sequence. It records the technical outcome, not just the final green status.

## Conversation

### User request 1
> Troubleshoot dynamic-media compile errors thoroughly then once you're done attempt manually repairing and fixing the programme.

### Assistant response 1 — diagnosis and source repairs
- Identified vcpkg source hash and Assimp/Minizip target compatibility issues.
- Pinned compatible kubazip and Minizip versions in the manifest.
- Fixed an MSVC C2039 caused by a stale `DmThemePalette.selection_border` reference in the theme cache hash.
- Corrected required glTF compression handling: the built-in reader must reject required Draco/Meshopt extensions rather than render fallback geometry as though the required extension were supported.
- Replaced the malformed Draco test fixture with a compressed-only primitive carrying the primitive-level extension object.
- Updated build diagnostics and AI handover records.
- At that point, the combined Windows validation was still pending; no full green claim was made.

### User request 2
> Make the test run all at once, troubleshoot and fix dynamic-media.

### Assistant response 2 — combined CI test run
- Updated the Windows workflow to run the full CTest suite in the main Windows job, using parallel test execution.
- Added a custom-font test correction and refined the Draco fixture.
- The initial combined run was not green; run #135 completed with a failing `test_model_geometry` assertion. Its compile and link stages had succeeded.
- The assistant explicitly left the repair open pending the complete workflow.

### User request 3
> compile failed in the dynamic-media, check all concurrent failed build and troubleshoot all of it, then attempt fixing the errors, check the codes locally first in case of discrepancies or errors in the program and then fix in github afterward and monitor for build success

### User request 4
> can i get a status update on the fix, if you have not completed the correction please do, additionally write the entire conversations so far and result in the relevant md files or create where needed

### Investigation and final result
- Inspected the recent Actions run history, classifying failed runs separately from runs cancelled by the workflow concurrency policy.
- Inspected job steps and the full log for run #135. CMake configuration and MSVC/Ninja application compilation passed; CTest failed only in `test_model_geometry`.
- Exact run #135 failure: the application diagnostic said `glTF requires KHR_draco_mesh_compression ...`, while the test used a case-sensitive substring assertion for `Draco`. The semantic rejection was correct; the diagnostic wording did not satisfy the test contract.
- Compared run #135's commit `d32a29a` with the successful commit `32fcae7`. The only source change was to make the diagnostic explicit and human-readable:
  - `glTF requires the Draco extension KHR_draco_mesh_compression ...`
  - `glTF requires the Meshopt extension EXT_meshopt_compression ...`
- The correction was committed as `32fcae7663f147cceff36029db46daad88584d99`.
- Windows run #136 then passed every job step:
  - CMake configure and vcpkg setup
  - full MSVC x64/Ninja build
  - all 6/6 CTest suites (100%)
  - install
  - runtime DLL presence and dependency checks
  - packaged `DynamicMedia.exe --self-check`
  - packaged docs and gallery-default checks
  - portable ZIP creation and artifact upload
  - CI diagnostics artifact upload

## Relevant Actions history

| Run | Result | Finding |
|---|---|---|
| #114 | Failed | kubazip 0.3.7 archive SHA-512 mismatch |
| #115 | Failed | Assimp 6.0.4 expected Minizip target incompatible with newer registry port |
| #119 | Failed | CTest model-geometry issue after dependency configuration/build |
| #124 | Failed | CMake and full build passed; 5/6 tests passed; Draco fixture/policy issue remained |
| #125 | Failed | MSVC C2039: stale `selection_border` member reference |
| #126 | Failed | Older theme-fix baseline still failed model geometry tests |
| #132 | Failed | Intermediate Draco fixture/diagnostic baseline still failed CTest |
| #133 | Failed | Intermediate custom-font baseline still failed CTest |
| #134 | Cancelled | Superseded by the next push; not a source failure |
| #135 | Failed | Build passed; one CTest assertion failed because diagnostic wording lacked the literal `Draco` |
| #136 | **Success** | Full Windows build, 6/6 tests, install, runtime checks, package checks, ZIP and artifact upload all passed |

Runs #127–#131 and #134 were cancelled/superseded by later pushes under the Actions concurrency policy; cancellation is not classified as a compiler or test failure.

## Links
- Successful run #136: https://github.com/dvs-studio/dynamic-media/actions/runs/49276524129
- Failed combined run #135: https://github.com/dvs-studio/dynamic-media/actions/runs/49193912549
- Successful source correction: https://github.com/dvs-studio/dynamic-media/commit/32fcae7663f147cceff36029db46daad88584d99
- Portable Windows build artifact: https://github.com/dvs-studio/dynamic-media/actions/runs/49276524129/artifacts/16747528166
- CI diagnostics artifact: https://github.com/dvs-studio/dynamic-media/actions/runs/49276524129/artifacts/16748404713

## Local inspection limitation
A fresh local clone was attempted before any further source edits, but the execution environment could not resolve `github.com` (`Could not resolve host: github.com`). Therefore no claim is made that a fresh local Windows/MSVC build was run in this session. Source and workflow files were inspected through the repository's current GitHub file/commit APIs, and the authoritative full Windows verification is Actions run #136.

## Final status
**Windows CI verified green at commit `32fcae7663f147cceff36029db46daad88584d99`.** This confirms the automated build/test/install/package pipeline. It does not substitute for manual interactive testing on a Windows desktop.

## User request — repair standalone 3D viewer (2026-12-14)

> the resource/viewer/index.html file is returning blank, can you try to fix it, the html itself, i think it was a standalone to parse the 3d models for preview purpose, right? if there are dependencies needed, please try embedding it into the html file itself so everything occurs inside the standalone file, so i can use it to test out 3d model animation and bone representation animation

### Audit
The existing HTML was a decorative metadata lightbox, not a 3D parser. It had no WebGL renderer, geometry loader, bone helper or clip player. The native C17 Bone Presenter was a separate component.

### Implementation committed
- Embedded Three.js r128, FBXLoader, BVHLoader, GLTFLoader, OrbitControls and NURBS helper code directly in `resources/viewer/index.html`.
- Added direct local file picker/drag-drop for FBX, BVH, GLB and glTF 2.0, plus geometry/bone/clip stats and rig display.
- Added animation clip selection, Play/Pause, Loop, speed and timeline scrubbing; playback starts paused.
- Added fit/reset camera, orbit/pan/zoom, wireframe, grid/axes and intentional neutral texture fallback.
- Updated native Edge launch for local model/buffer reads and added workflow checks for package completeness, loader markers, no CDN references and JavaScript syntax.
- Commit: https://github.com/dvs-studio/dynamic-media/commit/478f1fec10a17802a7a0f26a56bb74a887960ddd. First full Actions validation run #138 is pending; manual browser/WebGL verification remains open.

## Final viewer integration verification (2026-12-14)

- Final source commit: https://github.com/dvs-studio/dynamic-media/commit/6e51ea66c56bdfd4eae91e3e0afe784060af4269
- Final Windows workflow: https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334 — **success**.
- Verified: CMake/MSVC x64 build; all 6 CTest suites; install; runtime DLL verification; packaged executable self-check; viewer presence/size; embedded FBX/BVH/glTF/OrbitControls markers; no CDN includes; inline JS `node --check`; portable ZIP and artifact uploads.
- Final integration hardening keeps the viewport as a drag/drop target after initial load and launches Edge with a dedicated temporary profile to reliably apply local-file access permission. Corrected an intermediate missing brace and duplicate startup declaration before final run #142 passed.
- Artifact: https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334/artifacts/16774426149
- **Limit remaining:** no interactive physical Windows Edge/WebGL acceptance was run. The viewer is ready for user testing, but visual/model-exporter runtime behavior should still be checked against real test files.

## 2026-12-16 — Built-in presenter and Windows Quick Access

Requested: keep the HTML presenter camera fixed during ordinary clip playback; add separate turntable and action-framing triggers; reuse Replay's 3D viewer capabilities; restyle the scrollbar; and mirror Windows Known Folders and bookmarks in collapsible groups.

Implemented in this change: the HTML preview now uses the matching Replay Three.js r149 runtime and loaders for FBX, BVH, GLB/glTF, OBJ/MTL, STL, PLY, 3DS and LWO with embedded Draco support. It displays locally available imported material textures. Clip selection and playback no longer trigger camera re-framing. Turntable and 48-sample Action Framing are opt-in. The native Full Preview route sends these model formats to the HTML presenter first. The navigation tree provides collapsible Windows Places and Pinned Folders groups, with Desktop, Documents, Downloads, Pictures, Music and Videos resolved through Windows Known Folders. HTML inspector scrollbars are themed.

Not yet implemented: capture and export of animation frames into a persistent animated XCache entry, confirmation-based cache replacement, and a directory-wide batch bake queue. Action Framing is only the camera-analysis behavior that a later bake pipeline can reuse. CI will verify compilation and bundle syntax; hands-on WebGL and format compatibility testing remains separate.
