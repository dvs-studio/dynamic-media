## Final verification update — 2026-12-14

Final source commit [`6e51ea66c56bdfd4eae91e3e0afe784060af4269`](https://github.com/dvs-studio/dynamic-media/commit/6e51ea66c56bdfd4eae91e3e0afe784060af4269) passed Windows Actions [run #142](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334). MSVC/Ninja build, 6/6 CTest, install, runtime DLL checks, packaged self-check, embedded viewer package checks, Node JavaScript syntax validation, portable ZIP and artifact upload all passed. Viewport drag/drop remains enabled after load; native Edge launch uses an isolated temporary profile for local file permission. Manual Edge/WebGL interactive model validation remains outstanding.

## 2026-12-14 — Standalone offline 3D animation viewer

The former `resources/viewer/index.html` contained only a 2D placeholder canvas and metadata; it was not a parser or 3D preview. Replaced it with a single HTML bundle embedding Three.js r128 and matching FBXLoader, BVHLoader, GLTFLoader, OrbitControls, NURBSUtils and NURBSCurve.

- Inputs: FBX, BVH, GLB and glTF 2.0 through local picker/drag-drop. Select glTF companion resources together when needed.
- Rig view: hierarchy/bone count and SkeletonHelper overlay; BVH is skeleton-only.
- Animation: clip selection, Play/Pause, Loop, speed and timeline seek; playback starts paused.
- Viewport: WebGL geometry render, orbit/pan/zoom, fit bounds, wireframe, grid/axes.
- Offline policy: no CDN or additional file. Textures replaced with neutral pixels; Draco/Meshopt not decoded; BVHLoader is single-root.
- CI validates packaging and embedded JS syntax; manual Windows Edge/WebGL runtime testing remains required.

# AI Studio Recommendation — Expanded 3D Formats, Bone Animation & Full Preview

> **Combined execution order:** The authoritative combined work-package order, repository boundary and final release gates are in [`AI_STUDIO_FINAL_EXECUTION_PLAN.md`](AI_STUDIO_FINAL_EXECUTION_PLAN.md). Use this document for the detailed technical decisions within its relevant work packages.


**Date:** 2026-12-11  
**Repository:** `dvs-studio/dynamic-media`  
**Target:** Windows x64, native strict C17/Win32  
**Status:** Research-backed design recommendation only. No parser, UI, animation, renderer, dependency or test changes are claimed by this document.

This document extends `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`. Read both before implementing model-thumbnail or Inspector work.

## 1. Product decision

Keep three different jobs separate:

1. **Gallery thumbnail:** bake a small, cached image in the background so the user can identify and rename a file. Use mesh geometry with a neutral studio material. Do not require textures, PBR, lights, cameras or animation.
2. **Bone Presenter:** an explicit Inspector action for rigged files. Show a simple skeleton-only view with basic play/pause, timeline scrub, loop, speed and action selection. Never autoplay in the gallery or ordinary preview. A user must explicitly enable animation in the Inspector before animated pose thumbnails or playback become available.
3. **Full Preview lightbox:** an optional, separate fullscreen inspection surface for FBX/BVH. Show the full FBX model and its bone animation; BVH naturally shows its skeleton because it is motion data rather than a skinned character mesh. Keep this outside the normal gallery path. GLB full-model viewing uses the Windows Open With/default 3D viewer handoff as requested, rather than growing another GLB viewer inside Dynamic Media.

The Inspector's left/right **Built-in | Blender** switch selects the thumbnail renderer for the selected model (with a user setting for its default). It must not change Windows file associations or the user's global Shell configuration. Windows Shell thumbnail retrieval is a separate opportunistic source, not a third position on this switch.

## 2. Current source audit — do not overstate support

Current source files:
- `native/src/dm_model_thumb.c`
- `native/include/dm_model_thumb.h`
- `native/src/dm_main.c` (model thumbnail scheduling/gallery integration)
- `native/src/dm_shell_thumbs.c` (Windows Shell image retrieval)
- `native/src/dm_media_types.c` / related format classification
- `vcpkg.json` and `CMakeLists.txt`

Confirmed current model parser dispatch:
- GLB/glTF: `cgltf` plus the in-app CPU geometry rasterizer. It currently accepts triangle primitives only.
- FBX/OBJ: `ufbx` plus the same static geometry rasterizer.
- STL: built-in binary and ASCII parsers.
- PLY: built-in ASCII parser only.
- 3DS, 3MF, DAE, USD, USDZ and BVH: no direct path in the current model-thumbnail dispatch.
- The current optional Blender CLI fallback only invokes import operators for GLB/glTF, FBX and OBJ. It is opt-in, disabled unless configured, background-only, and currently waits up to 15 seconds.
- The current FBX path reads node/mesh geometry for the static thumbnail. It does not enumerate animation stacks, expose bones, evaluate clips or play animation. BVH has no current parser path.
- The current vcpkg manifest does not include Assimp, OpenUSD, lib3mf, Three.js or WebView2.

The in-app renderer already suits the ordinary overview task: its neutral studio geometry render does not need image texture decoding. Preserve this as the fast default and keep the persistent `.Xcache/model-thumbs/*.xpng` cache.

## 3. Static format support recommendation

### Format decision table

| Format | Best first implementation path | Blender path | Recommendation / limitation |
|---|---|---|---|
| **3DS** | Assimp C API importer -> existing geometry rasterizer | Community Autodesk 3DS extension | Add to Built-in through Assimp. Blender 5.2 does not list 3DS as a core importer; the maintained extension is separate and must be detected/installed. |
| **3MF** | Assimp C API importer -> existing geometry rasterizer; evaluate lib3mf only if richer 3MF metadata is needed | Community 3MF Import/Export extension | Assimp lists a 3MF importer. For the requested silhouette/overview, extract component meshes and transforms and ignore printer/material metadata. lib3mf is a dedicated alternative with a C API, but is not needed for a basic thumbnail. |
| **DAE / COLLADA** | Assimp C API importer -> existing geometry rasterizer | Blender 4.5 LTS legacy importer, or Blender 5.x with the community Collada Support extension | Assimp is the cleaner Built-in route. Blender removed native COLLADA in 5.0; never assume a current Blender installation has DAE import unless its extension/operator is available. |
| **USD** | Defer direct Built-in parsing; keep it Blender-first | Blender 5.2 USD importer | Assimp's format list includes USD, but its USD importer is experimental and disabled by default in Assimp's CMake configuration. Do not enable it silently as a routine dependency. |
| **USDZ** | Defer direct Built-in parsing; OpenUSD helper is a possible later project | Blender 5.2 USD importer supports importing a USDZ archive and can skip texture import | Prefer Blender for the first implementation. USDZ is a structured, uncompressed USD package with alignment and layer/reference rules, not merely an arbitrary ZIP containing one mesh. Do not simply extract the first file and ignore package-relative composition. |
| **BVH** | Dedicated minimal BVH skeleton/motion reader, or Assimp C API for data extraction | Blender has a Motion Capture (BVH) importer | Treat as skeletal motion, not mesh geometry. A bones-only static thumbnail is expected. Use the dedicated Presenter for playback. |

### Assimp — recommended for 3DS, 3MF and DAE

Assimp's current supported-format list includes 3DS, 3MF and DAE/COLLADA, as well as FBX and BVH. It exposes a plain C interface through `assimp/cimport.h` (`aiImportFile`, `aiGetErrorString`, `aiReleaseImport`) even though its implementation is C++. This allows the Dynamic Media source to remain C17; do not change the main project language or add C++ source to the native application merely to call the C API.

Recommended implementation:
- Add Assimp as a pinned, licensed vcpkg dependency only after confirming the exact port/version, enabled importers, runtime DLLs and MSVC build.
- Add a small C adapter that imports only selected extensions, extracts app-owned vertex/index/transform data and releases the Assimp scene before rasterization.
- Use triangulation and primitive sorting, but preserve node transforms and instance duplication semantics. Do not flatten transforms incorrectly or count a multi-mesh scene only once.
- Request/read mesh geometry only. Ignore texture files and material graphs for the identification thumbnail. Use a neutral material and generated normals.
- Keep point/line primitives available for wire/point fallback instead of discarding non-triangle geometry.
- Apply strict file-byte, vertex, triangle, hierarchy-depth, allocation and elapsed-time budgets. Run through the existing bounded thumbnail worker system; never create a thread per model.
- Keep Assimp failure messages in the per-file preview diagnostic. Do not use extension-list presence as proof every file variant is importable.
- Test representative binary and ASCII variants, multi-object files, transforms, missing external assets, malformed files and unusually large scenes.

Assimp's own docs explicitly say that a supported extension only means an importer claims to handle that extension; it does not guarantee every file with that extension loads. Its USD importer is experimental, disabled by default, and currently has separate build caveats. This is why the initial Built-in scope is 3DS/3MF/DAE rather than a blanket claim for all five new formats.

### USD / USDZ

Use Blender's USD importer initially, with texture loading disabled. Blender's USD importer supports USDZ package import, transform animation and animated geometry; texture import can be set to None. That is a particularly good fit for a geometry-only overview.

For a later truly Built-in USD/USDZ mode, evaluate a separate OpenUSD-based helper process rather than loading the full USD stack into the C17 thumbnail path. It must correctly open stages, resolve local package-relative references/layers and traverse composed scene prims. Keep network asset resolution disabled. Render mesh geometry only; skip materials/textures. This is a substantial optional dependency and should not block normal Dynamic Media startup or the 3DS/3MF/DAE work.

## 4. Blender as the alternative thumbnail renderer

The current code already demonstrates the intended mechanism: invoke the configured Blender executable with `--background`, run a controlled Python import/render script, read the PNG result and cache it. Expand it deliberately, rather than creating a separate Blender integration architecture.

Importer availability by format on current Blender releases:
- FBX and BVH: included importers.
- USD and USDZ: included USD importer; USDZ supports an Import Textures = None mode.
- 3DS: separate Autodesk 3DS extension.
- 3MF: separate 3MF Import/Export extension.
- DAE: Blender 4.5 LTS still has the legacy importer; Blender 5.0 removed native COLLADA. Blender 5.x requires a compatible Collada Support extension.

Required Blender-mode behavior:
1. Detect the configured Blender version and the required importer/operator before launching a bake. If a community extension is missing, report “Blender importer not installed” for that format; do not silently pretend that the extension is part of Blender core and do not download add-ons at runtime.
2. Reset to a clean empty scene, import geometry, suppress texture copying/loading, assign a neutral matte material, fit the complete scene bounds, use a fixed three-quarter camera and simple lights, then render a small PNG.
3. For USD/USDZ, explicitly set the importer's texture mode to None. For all formats, ignore external texture dependencies for thumbnail purposes; never allow a missing image file to block readable geometry.
4. Do not open Blender's interactive UI for ordinary folder-bake work. Keep GUI inspection separate from background thumbnail generation.
5. Use a unique temporary directory per job, not a thread-ID-only filename. Use a controlled script file and safely passed arguments rather than interpolating unescaped file paths into Python source. Apply per-format timeouts, terminate child processes on cancellation and verify output before caching.
6. Use a small bounded Blender process concurrency (initial recommendation: one background Blender job at a time) so a folder containing many models cannot launch dozens of Blender processes or starve normal media previews.
7. Keep the Built-in renderer as the default. Blender is an explicit alternate path and may be slower. Cache identity must include renderer selection/version so a Blender thumbnail is not confused with a Built-in one.

The current 15-second timeout may be too short for complex USD/USDZ scenes; replace it with a bounded per-format budget only after measurement. Never wait on Blender from the UI thread.

## 5. Windows Shell thumbnails for formats already handled by Windows

Use `IShellItemImageFactory::GetImage` as an opportunistic source. Request a thumbnail-only result (not the generic per-class icon) and distinguish these outcomes:
- Real Shell thumbnail returned: copy the HBITMAP to app-owned pixels, release GDI/COM resources and cache it with source = Shell.
- No thumbnail provider/thumbnail available: continue to the selected Built-in or Blender renderer.
- Shell class icon only: treat as an icon fallback, not a real model preview.

Important distinction: Windows Shell is an API for asking installed thumbnail providers; it is not a universal 3D decoder and does not mean stock Windows supports thumbnails for every 3D extension. Availability depends on the handler registered on that machine. Dynamic Media should probe the handler rather than hard-code a promise that Windows itself provides 3DS/3MF/DAE/USD previews. Keep this read-only: do not register a new Explorer provider or change global file associations as part of this feature.

For other common file types that already have a working Windows thumbnail provider, direct Shell thumbnails can avoid writing a duplicate decoder. Reuse the existing asynchronous Shell-thumbnail worker/caching discipline and do not call Shell thumbnail handlers on the UI thread.

Suggested selection order:
- For ordinary non-model files: retain the existing native decoder/Shell fallback policy.
- For model files with a user-enabled “Prefer Windows Shell thumbnail when available” setting: accept only a real thumbnail result, then fall through to the Inspector-selected renderer.
- Otherwise: use the selected Built-in or Blender renderer directly.
- Never let a generic Shell icon count as a successfully generated model thumbnail.

## 6. Bone data and animation behavior

### Source/library decision

**FBX:** keep ufbx. It is already integrated as C-compatible source and upstream provides animation stacks/layers, scene evaluation and animation baking utilities. An `ufbx_anim_stack` corresponds to a take/clip; enumerate stacks, preserve names and durations, and evaluate or bake the selected stack. Do not hand-interpolate raw FBX curves: ufbx documents rotation order, pre/post rotations, pivots and layer composition as reasons to use its evaluation helpers.

**BVH:** use a small bounded BVH reader for hierarchy, OFFSET, CHANNELS, frame time and motion samples, or Assimp's C API if the common scene/clip adapter is preferred. Blender also has a built-in BVH importer. BVHLoader in Three.js supports a single-root BVH skeleton; include that constraint in validation.

**GLB/glTF:** the existing cgltf path currently reads mesh geometry only. For a skeletal Presenter, use the same Three.js animation viewer route for glTF 2.0 when a skinned mesh and animation clips exist, or implement glTF skin/joint/animation evaluation as a separately tested feature. The user's requested full GLB model preview still goes through Open With; the dedicated Full Preview lightbox is initially for FBX/BVH.

### Explicit if/else behavior

- **No mesh, no skeleton:** show the format icon and a useful diagnostic. Never invent a shape.
- **Mesh present, no skeleton:** bake the ordinary neutral geometry thumbnail. No animation controls.
- **Skeleton present, mesh absent:** bake a static bones-only thumbnail in the skeleton's rest/reference pose. Do not animate it automatically.
- **Skeleton present, no animation clips:** bones-only static thumbnail; Presenter/play controls remain disabled.
- **Skeleton and one or more clips present:** default to a static rest-pose thumbnail and keep playback disabled. Show the Inspector's opt-in animation control. Once enabled, expose the action dropdown (show it for multiple actions; keep a single action selected automatically for one clip).
- **When the user chooses an action:** optionally bake one deterministic representative-pose thumbnail for that selected action (recommended default sample: midpoint of that clip's time range). Cache it separately from the rest-pose thumbnail and other actions. Do not play the animation while making a gallery thumbnail.
- **Playback:** available only after the user enables animation and explicitly opens Bone Presenter. Ordinary gallery cards and ordinary preview remain static.
- **FBX/BVH look-development option:** keep the normal static thumbnail path unchanged. Add the alternative skeleton/animation inspection choice in Inspector; do not force the animation renderer into every folder scan.
- **GLB:** the same skeleton/clip detection and opt-in Presenter policy applies when a skinned rig with animations can be read. “Open Full Model” remains an Open With/default association action for GLB, not an extra internal full-model viewer.

### Cache design

Keep current `.xpng` PNG datastream format and SQLite model-thumb records. Extend cache identity/schema as needed to distinguish:
- source file identity (canonical path, size, high-resolution mtime/fingerprint);
- renderer source (Built-in, Blender, or Shell);
- parser/renderer version;
- thumbnail kind (mesh, rest-pose skeleton, sampled animation pose);
- selected animation/action identity and sampled time.

Do not overwrite user custom PNG overrides. Switching renderer or action should make the relevant generated cache stale without deleting unrelated cache entries. Never treat a bones-only thumbnail as a playable clip; the animation metadata and preview state are separate.

## 7. Full Preview engine recommendation

### Recommended engine: Three.js (MIT) in an optional fullscreen WebView2 helper

Three.js is the best fit for a small purpose-built inspection surface rather than a second full DCC application:
- `FBXLoader` supports FBX ASCII 7.0+ and binary 6400+ files and returns an animatable scene object.
- `BVHLoader` produces a skeleton and AnimationClip (currently documented for a single-root BVH).
- The Three.js animation system lists FBXLoader, BVHLoader and GLTFLoader as loaders that provide AnimationClip sequences, with AnimationMixer/clipAction playback.
- It has a small API surface for the features this app needs: orbit/pan/zoom, fit-to-bounds, wireframe, grid/axes, skeleton overlay, clip dropdown, play/pause, loop, timeline scrub, speed, reset camera and a few diagnostic stats.

Recommended shape:
- Keep this helper optional and launch it only from the Inspector's **Full Preview** fullscreen button.
- Build a local, bundled Three.js viewer. No CDN or runtime network calls.
- Use WebView2 for the rendering surface only if its Evergreen runtime is available. Microsoft's docs say it is preinstalled on Windows 11 and most current Windows 10 installs, but can be missing on clean Windows 10/LTSC/server systems. Check at runtime and offer Blender GUI/Open With fallback; do not package the 100–250 MB Fixed Version runtime by default.
- Keep the WebView2 host in a separate optional helper process if necessary. Do not migrate the native Dynamic Media application away from strict C17, do not add browser dependencies to normal startup, and do not make the helper required for thumbnail generation.
- The lightbox should be borderless/fullscreen, close with Escape, and return focus to Dynamic Media. Keep the normal Bone Presenter much simpler than this full inspection view.
- For FBX, show the complete imported scene and its skeleton/animation. For BVH, show the animated skeleton. No texture/PBR requirement for this task.
- For GLB, keep the lightbox button replaced by **Open With** to transfer to the user's installed 3D model viewer, as requested.

If the WebView2 helper is judged too much added complexity for the first implementation, ship Blender GUI as the explicit Full Preview fallback for FBX/BVH and defer the embedded lightbox. Do not build a new general-purpose native 3D engine just to display a file-identification preview.

### Blender's separate role

Blender remains the strongest optional full DCC inspection fallback when the user wants a complete external application with its own viewport, timeline, animation editor and importer ecosystem. Do not conflate this with Blender's background thumbnail mode. The two roles are different:
- Background Blender = alternative thumbnail renderer.
- Interactive Blender GUI = fallback/full DCC inspection, launched only by explicit user action.

## 8. Inspector layout and interaction

Recommended Inspector flow:

1. **Thumbnail renderer** — compact two-way toggle: `Built-in | Blender`. Store a global default in Settings, allow a per-selected-file override only if it can be kept simple. Show “Blender not configured” / “Importer unavailable” rather than silently switching engines.
2. **Animation** — show only when skeleton/clip metadata exists. `Enable animation` is off by default. When enabled, show the action dropdown if multiple clips exist and an action-thumbnail option. If only bones exist with no clip, show the still skeleton thumbnail and no play controls.
3. **Bone Presenter** — separate explicit button; simple skeleton-only viewport and transport controls. Entering this mode is the only way to play the bone animation in the normal preview workflow.
4. **Full Preview** — additional fullscreen lightbox button for FBX/BVH using the optional Three.js helper; GLB uses Open With as noted above.
5. **Look Dev** — keep this as a named preview mode for FBX/BVH only if it is useful to switch between neutral mesh, bones-only and mesh-with-bone-overlay. Do not add material editing, texture painting or a broad DCC feature set to Dynamic Media.

Do not add any animation controls to ordinary gallery cards. Use clear file capability states (Mesh, Skeleton, Clips: N) so the user can see why an option is enabled or disabled.

## Maya ASCII (`.ma`) scene thumbnail support

Maya ASCII `.ma` can have a native scene-thumbnail sidecar. Autodesk documents 256×256 swatches stored as `.ma.swatch` files in the project `mayaSwatches` folder, alongside equivalent `.mb.swatch` and `.fbx.swatch` files. Use a valid existing `.ma.swatch` first because it avoids launching Maya. Do not assume the swatch exists or that it is up to date.

For missing or stale swatches, use Maya only as an optional, external, background thumbnail worker:
1. Detect a usable Maya executable/version on the current PC. Never bundle, redistribute or silently install Autodesk Maya, and do not make it a prerequisite for Dynamic Media's startup.
2. Run the scene load and thumbnail render in an isolated temporary workspace with a fixed camera, fixed thumbnail resolution (256×256 initially), bounded output size, a process timeout, cancellation and deterministic cleanup.
3. Load using Maya's Python command API with script-node execution disabled (e.g. `cmds.file(path, open=True, force=True, executeScriptNodes=False)`). Do not execute MEL script nodes, embedded commands, callbacks or arbitrary scene code during thumbnail generation.
4. Constrain external references, textures and caches to explicitly approved local content; do not fetch network resources. Report missing references or unsupported procedural/plugin dependencies rather than hanging or pretending the result is complete.
5. Cache the generated still thumbnail against source identity/mtime/size plus Maya version and thumbnail settings. Keep the thumbnail worker separate from gallery UI so rename, select and navigation remain responsive.

Do not claim that `.ma` automatically always contains an embedded thumbnail. The Autodesk swatch is an associated sidecar, not a guarantee that every file has one. A basic text parser can provide an explicitly labelled approximation for supported simple geometry, but Maya's native scene evaluator is authoritative for full scene appearance. If Maya is absent, return a truthful unavailable state or that limited approximation; do not turn a missing optional runtime into a broken gallery.

**Test fixtures:** valid `.ma` with and without a swatch, stale swatch, missing reference, script node, unsupported plugin/procedural node, malformed/truncated scene, large scene timeout, cancellation and Maya-not-installed. Verify that script nodes are not executed, timeouts terminate the worker, temporary data is removed, and cache invalidation occurs on source/version/settings changes.

## 9. Implementation order for AI Studio

Keep each step independently testable. Do not begin with the fullscreen viewer.

1. **Parser diagnostics and regression corpus:** add curated/licensed samples for GLB, FBX, BVH, 3DS, 3MF, DAE, USD and USDZ; record successful importer path, mesh count, skeleton count, action count and failure reason. No UI change.
2. **Static format expansion:** add Assimp C API adapter for 3DS/3MF/DAE, preserving transforms/topology and the existing native thumbnail cache. Keep USD/USDZ on Blender initially.
3. **Blender fallback expansion:** support available 3DS/3MF/DAE add-ons plus built-in USD/USDZ/BVH import, no texture import, unique temp path, per-format process budgets and clean cancellation. Test on the user's supported Blender version and a clean installation with no add-ons.
4. **Skeleton metadata and still thumbnails:** expose FBX via ufbx; add BVH parse path; add rest-pose bones-only thumbnail fallback. No playback yet.
5. **Opt-in action thumbnail:** enumerate clip names/durations, Inspector enable checkbox and action dropdown, deterministic per-action thumbnail cache. Do not animate gallery.
6. **Bone Presenter:** build the simple skeleton-only playback surface. Reuse a pinned Three.js viewer implementation for FBX/BVH/GLB where practical, or use an explicit native implementation only if a complete animation evaluation design is supplied. Test multiple FBX takes and single-root/multi-root BVH cases.
7. **Fullscreen Full Preview:** optional WebView2 + Three.js helper for FBX/BVH; provide a clearly labelled Blender GUI fallback when runtime is absent. GLB remains Open With.
8. **Windows acceptance:** verify UI responsiveness, bounded process/worker counts, cancellation, cache correctness, animation selection, no autoplay, clean shutdown and real files. Windows CI must validate the native build and packaging; a successful CTest run alone does not validate the visual Presenter/lightbox.

Before adding dependencies, pin exact versions/commits, inspect license/third-party notices, sync `vcpkg.json`, CMake imported targets and runtime DLL packaging, and update `docs/DEPENDENCIES.md`. Do not download libraries, plugins, Blender extensions or 3D models at runtime. Preserve original files and user overrides.

## 10. Research references

- Assimp supported importers and extensions: https://github.com/assimp/assimp/blob/master/doc/Fileformats.md
- Assimp C API documentation: https://github.com/assimp/assimp-docs/blob/master/source/usage/use_the_lib.rst
- Assimp CMake: experimental USD importer is opt-in/off by default: https://github.com/assimp/assimp/blob/master/CMakeLists.txt
- lib3mf C API and platform support: https://lib3mf.readthedocs.io/en/develop/
- Blender 5.2 import/export list: https://docs.blender.org/manual/en/5.2/files/import_export/index.html
- Blender USD/USDZ import, including no-textures option: https://docs.blender.org/manual/en/5.2/files/import_export/usd.html
- Blender FBX animation/take import: https://docs.blender.org/manual/en/5.2/files/import_export/fbx.html
- Blender community 3DS extension: https://extensions.blender.org/add-ons/autodesk-3ds-format
- Blender community 3MF extension: https://extensions.blender.org/add-ons/threemf-io/
- Blender community COLLADA extension for Blender 5: https://extensions.blender.org/add-ons/collada-support/
- ufbx animation stacks/evaluation/baking: https://ufbx.github.io/elements/animation/
- Three.js FBXLoader: https://threejs.org/docs/pages/FBXLoader.html
- Three.js BVHLoader: https://threejs.org/docs/pages/BVHLoader.html
- Three.js animation system / supported loaders: https://threejs.org/manual/pages/animation-system.html
- Three.js MIT license: https://threejs.org/license/
- OpenUSD USDZ format and package rules: https://openusd.org/release/spec_usdz.html
- Microsoft IShellItemImageFactory: https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishellitemimagefactory
- Microsoft WebView2 runtime deployment: https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/evergreen-vs-fixed-version

## 11. Status boundary

This document is a research-backed proposal only. Do not mark any of the following implemented until code and real-file tests prove it:
- 3DS/3MF/DAE/USD/USDZ/BVH thumbnail support;
- Windows Shell model-thumbnail availability;
- Blender import expansion or Blender add-on detection;
- FBX/BVH/GLB bone detection or animation clip enumeration;
- bones-only thumbnails or animated action thumbnails;
- Bone Presenter, Three.js lightbox or WebView2 helper;
- GLB Open With viewer behavior beyond the already-existing Windows default association for ordinary file opening.

The earlier three-task handoff (DWM title bar, robust geometry fallback and Settings repaint) remains active and unchanged.
