## Follow-up to dependency repair — 2026-12-13

The first manifest repair commit `16dd04044c9d9679eb662fc65e49b82d3333e8a7` corrected the `kubazip 0.3.7` archive-hash failure by moving to the registry commit that updated kubazip to `0.3.15#1`. Its Windows run [#115](https://github.com/dvs-studio/dynamic-media/actions/runs/49054134495) passed kubazip installation but then failed while configuring the pinned Assimp 6.0.4 port: Assimp expected CMake target `unofficial::minizip::minizip`, while the newer baseline had resolved Minizip 1.4 with a changed target contract.

The manifest was therefore refined in commit `09a0d7ccca8cbfaef0ff397810142371c3a28705` to add explicit override `minizip 1.3.1#1`, retaining compatibility with the current Assimp 6.0.4#2 pin. It continues to pin the existing direct FFmpeg, WebP, GIF, PNG and SQLite versions rather than taking an uncontrolled upgrade. No native application source has been changed in this dependency repair.

**Current verification:** Windows run [#119](https://github.com/dvs-studio/dynamic-media/actions/runs/49054416327), commit `09a0d7ccca8cbfaef0ff397810142371c3a28705`, is the workflow for the Minizip override. It was still in progress at the time of this document update. Do not mark the dependency repair verified until this run reaches a terminal result and its configure, build, six CTest tests, install/self-check, portable archive and artifact upload steps are inspected. If another vcpkg target/version incompatibility appears, continue pinning the incompatible transitive dependency rather than removing checksum verification or weakening Assimp integration.

---

# AI Studio dependency gate update — 2026-12-13

## Current Windows dependency gate — 2026-12-13

The newest Windows build, [run #114](https://github.com/dvs-studio/dynamic-media/actions/runs/48813786971), fails during vcpkg configure/install before any application source compilation because the pinned `kubazip 0.3.7` GitHub archive fails its registry SHA-512 check. A candidate manifest repair is now committed in `vcpkg.json`: use vcpkg baseline `504152f3f2a9fc3290c4214d05ff641be2c9b4c1`, pin `kubazip 0.3.15#1`, and override the existing direct dependency versions to avoid an uncontrolled Assimp/FFmpeg/etc. upgrade.

**AI Studio next action:** inspect the first Windows run after this manifest change. Do not revert to `kubazip 0.3.7`, disable Assimp, or weaken checksum verification. If vcpkg exposes a transitive-version conflict, pin the affected port or introduce a narrowly scoped overlay and keep its source hash tied to an immutable verified upstream release. Only after configuration completes should you address newly surfaced C17/compiler/test defects. Release acceptance remains six CTest targets, runtime self-check, install/package and artifact upload.

---

# Dynamic Media — Final AI Studio Coding & Release Execution Plan

**Date:** 2026-12-11  
**Repository:** `dvs-studio/dynamic-media`  
**Target:** Windows x64, native strict ISO C17 / Win32; separate React/Vite setup console  
**Purpose:** Single final implementation contract for completing Dynamic Media before any work moves to the separate Seamless-Cam project.

## 0. Mandatory project boundary

This plan consolidates the outstanding Dynamic Media coding work from:
- `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`
- `docs/AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md`

Read those two documents for the detailed DWM, parser, Blender, format, animation and viewer research. This file defines the authoritative combined task order and release gates.

**Do not begin Seamless-Cam work while any Dynamic Media task in this plan remains open.** Complete Dynamic Media, pass Windows CI, perform the required real-Windows acceptance, package the final Windows x64 artifact and update all project handover/status documents first. After that, stop work in this repository and wait for the user's next Seamless-Cam instruction. Do not edit, merge, copy code into, or otherwise mix `dvs-studio/seamless-cam` with this repository.

The user asked for a finished and efficient media browser, not a general-purpose 3D authoring application. Keep the normal application small, fast and native. Avoid unrelated redesigns, speculative features, large mandatory runtimes, and changes to already-working workflows.

## 1. Non-negotiable architecture and safety rules

1. Keep the native application strict C17: `project(DynamicMedia ... LANGUAGES C)`, C17 required, C extensions off. Do not add C++ to the application target. C++ libraries may be called through a stable C API in a small adapter where justified (Assimp is the candidate).
2. Keep the React/Vite setup console separate from the Win32 desktop app.
3. Preserve existing navigation, selection, immediate rename, preview scheduling, SQLite and `.Xcache` contracts, custom thumbnail overrides, user settings and HKCU-only Explorer integration.
4. Do not change global Windows accent colours, registry personalization, system theme, file associations or Explorer thumbnail registrations as a side effect of app theming or preview.
5. No textures, PBR maps, material graphs or physics are required for identification thumbnails or bone inspection. Geometry and bone motion are the goal.
6. Keep gallery thumbnails static and cached. Do not autoplay model animations in the gallery or normal preview.
7. All background work must be bounded, cancellable, diagnostic and non-blocking to the UI. No thread-per-file and no unbounded Blender process launch.
8. Pin and audit every new dependency, version, license, importer feature and runtime DLL. Update `vcpkg.json`, CMake, dependency notices, runtime packaging and `docs/DEPENDENCIES.md` together.
9. Never silently claim format support because an extension is recognized. Validate real representative files and report importer-specific failures.
10. Do not remove or overwrite user media or user thumbnail overrides. Use temporary files and atomic cache replacement.
11. Do not implement FTP transport as part of these tasks. FTP remains a separately assigned integration with its own contract in `docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`; preserve that boundary and do not put credentials in paths, command lines, logs or caches.
12. Do not claim a task complete based on a control being visible, source compiling locally, or documentation being written. Use the status and acceptance definitions in Section 8.

## 2. Source-audited baseline

The latest previously verified Windows build for the native interaction fixes is commit `ff18baef1814eaabdca2f463538432005b6452be`, Windows Actions run [#48714096519](https://github.com/dvs-studio/dynamic-media/actions/runs/48714096519). That run passed MSVC build, CTest 6/6, installation, runtime dependency/self-check, package checks, portable archive and artifact upload. Manual checks for Shell extensions, QuickLook plugins and physical media remain distinct.

The later theme/model-preview/Settings and advanced-format documents are research/handoff work only; they do not represent source implementation.

### Current model thumbnail source truth

| Format | Current built-in thumbnail path | Current limitation |
|---|---|---|
| GLB / glTF | cgltf + neutral CPU geometry rasterizer | Only TRIANGLES currently accepted; compression and less-common primitive modes need explicit support. |
| FBX / OBJ | ufbx + neutral CPU geometry rasterizer | Static geometry only; external file reads disabled. No animation/bone UI yet. |
| STL | Built-in binary and ASCII | Geometry thumbnail only. |
| PLY | Built-in ASCII | Binary PLY unsupported. |
| 3DS / 3MF / DAE / USD / USDZ / BVH | No direct current thumbnail dispatch | Must not be advertised as implemented until new work passes tests. |

The optional configured Blender thumbnail fallback currently attempts GLB, glTF, FBX and OBJ only, runs in background, is opt-in and has a 15-second wait. It is not a universal model importer. The native renderer is geometry-only, not a full PBR/textured renderer.

## 3. Final implementation work packages

### WP0 — Baseline, diagnostics and fixture preparation

Before code changes:
- Read `AGENTS.md`, `docs/AI_HANDOVER.md`, `docs/BUILD_AND_RELEASE.md`, `docs/DEPENDENCIES.md`, `docs/BUILD_DIAGNOSTICS.md`, `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` and both detailed handoffs.
- Inspect the current source, CMake, vcpkg manifest, workflow and tests. Do not code from old prose alone.
- Verify the latest default-branch commit and Actions status. If CI is red, diagnose and repair that first; do not stack new parser/viewer work on a broken baseline.
- Build a small, legally distributable regression corpus: GLB/glTF with each supported primitive mode, compressed and uncompressed variants where supported, FBX with and without mesh/rig/actions and multiple takes, BVH single-root and multi-root examples, STL binary/ASCII, PLY ASCII/binary, 3DS, 3MF, DAE, USD and USDZ. Record source/license and expected importer results for each fixture.
- Add parser diagnostics that report extension, importer, mesh count, vertex/triangle counts, node count, skeleton count, clip/action count, duration, fallback tier and failure reason.
- Never bundle third-party sample assets without confirming redistribution rights.

**Exit:** clean baseline build and known-good regression fixtures; all failures attributable to a specific subsystem.

### WP1 — Windows title bar, caption text and border follow app theme

Implement from Section 1 of `AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`.

**Windows 11 Build 22000+:**
- Apply `DWMWA_BORDER_COLOR=34`, `DWMWA_CAPTION_COLOR=35`, and `DWMWA_TEXT_COLOR=36` from the resolved Dynamic Media theme palette.
- Convert `0xRRGGBB` palette values to Win32 `COLORREF` using `RGB(r,g,b)`; do not pass the packed value unchanged.
- Keep `DWMWA_USE_IMMERSIVE_DARK_MODE=20` and `DWMWA_SYSTEMBACKDROP_TYPE=38` independent.
- Apply through a shared helper to the main frame, Settings, toolbar customizer, dialogs and all other app-owned top-level windows, after creation and after theme changes.
- Reapply border state on activation changes; check HRESULTs and log bounded diagnostics without failing startup.

**Windows 10:**
- Do not promise arbitrary per-window caption matching using Windows 11-only DWM attributes.
- Choose either a fully tested custom non-client frame or an honest native-frame fallback. Prefer the native fallback unless exact Windows 10 matching is approved and all caption controls, resizing, Alt+Space, accessibility, DPI, Snap Layout, maximized work area and multi-monitor behavior can be preserved.
- Never use undocumented titlebar hacks or alter global Windows personalization.

**Acceptance:** all five presets and Custom theme on Windows 11; all app-owned top-level windows; readable caption text; activation transitions; backdrop modes; Windows 10 documented fallback or fully validated custom frame.

### WP2 — Reliable geometry-first baked model thumbnails

Implement from Section 2 of `AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`.

The normal workflow is **background thumbnail baking during folder preparation**, not opening a 3D viewer for every card:
- Keep a bounded worker pool, prioritizing visible/selected files and normal navigation. Keep rename/selection responsive while work is queued.
- Cache completed `.xpng` previews in `.Xcache/model-thumbs`; reuse them on later visits.
- Preserve user-supplied thumbnail overrides and current SQLite metadata contracts.
- Use per-file states, cancellation/generation tokens, atomic cache writes and useful diagnostics. Pause/defer work under memory pressure.
- Missing textures, materials, UVs, tangents, PBR data or external images must not prevent geometry preview.
- Improve glTF topology: TRIANGLES first; convert TRIANGLE_STRIP and TRIANGLE_FAN correctly; preserve line/point geometry for fallback.
- If triangles cannot be built but positions exist, render wire/edges/points/bounds. If no usable geometry exists, show a clear format icon and diagnostic rather than a blank/false-success preview.
- Cache quality tier and parser/renderer version. Do not cache failed parses as successful images.
- Test multi-mesh scenes, node transforms, instancing, sparse/quantized accessors, compressed geometry, malformed data, large models, cancellation, folder changes and cache invalidation. Add Draco/meshopt decoders only if fixture evidence shows they are required and dependency cost is justified.

**Acceptance:** valid readable geometry never disappears merely because appearance data is absent; thumbnail baking never blocks navigation/rename; cache is stable; cancellation and failures are safe.

### WP3 — Built-in | Blender thumbnail renderer selector and Windows Shell source

The model Inspector gets the requested simple two-way toggle: **Built-in | Blender**.
- Built-in is the default and uses Dynamic Media's neutral geometry renderer.
- Blender is an explicit alternative background thumbnail renderer. It must not launch an interactive Blender window during folder scanning.
- Persist a global default. A per-file override is optional only if it remains simple and cache identity can distinguish the renderer.
- Show clear states such as Blender not configured, importer unavailable, timeout or import failed. Never silently change the selected renderer.
- Renderer choice must not modify Windows file associations or global Shell settings.

Blender job behavior:
- Detect the configured executable/version and the required importer/operator before starting a bake.
- Reset to a clean scene, import geometry, skip texture loading/copying, assign a neutral matte material, fit full scene bounds, use deterministic camera/light settings and output a small PNG.
- Use a unique per-job temporary directory and safely passed arguments; do not interpolate raw paths into Python source.
- Validate output before caching; cancel/terminate child processes safely; use per-format time budgets.
- Initial recommendation: one background Blender process at a time, with the existing native worker pool independent and bounded.
- Cache renderer identity and version so Built-in and Blender images cannot collide.

Windows Shell is a separate opportunistic thumbnail source, not a third toggle position:
- Use existing Shell thumbnail APIs only to request a real thumbnail from an installed handler.
- Distinguish a real thumbnail from a generic class icon. A class icon is not a successful model preview.
- If no real Shell thumbnail is available, use the selected Built-in or Blender renderer.
- Never assume stock Windows has a 3D thumbnail provider for every model extension. Do not register a provider or alter file associations as part of this work.
- Keep Shell COM calls off the UI thread.

**Acceptance:** toggle works and persists; missing Blender/importer produces an honest diagnostic; Shell handler availability is probed; no UI stalls or unbounded processes; caches are renderer-specific.

### WP4 — Additional static format support

Use the researched format decision in `AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md`.

**Built-in through Assimp C API:**
- Add Assimp as a pinned dependency only after confirming exact port/version, license, importers, build features and runtime DLL requirements.
- Use `assimp/cimport.h` from a small C adapter; keep Dynamic Media's application target C17 and do not enable C++ in the app project.
- First add **3DS, 3MF and DAE/COLLADA** static geometry import to the existing rasterizer.
- Extract app-owned vertex/index/transform data; preserve hierarchy transforms, repeated instances and mesh ownership; release Assimp scene promptly.
- Ignore materials and textures for overview thumbnails. Triangulate as required but retain line/point data for fallbacks.
- Enforce file-size, allocation, vertex, triangle, hierarchy-depth and elapsed-time budgets. Keep network/external asset loading disabled.

**Blender path:**
- Extend background thumbnail imports for 3DS/3MF/DAE only when the matching extension is installed and the Blender version supports it.
- Use Blender's USD/USDZ importer first for **USD and USDZ**, explicitly set texture import to None.
- Blender core FBX and BVH importers may be used for relevant inspection tasks.
- Detect Blender version and extension availability; do not download/install add-ons at runtime.
- Blender 5 removed the core COLLADA importer; DAE must use Assimp or a compatible installed extension. 3DS and 3MF also require extension-aware handling on current Blender.
- Keep USD/USDZ out of the first native Assimp scope: Assimp's USD importer is experimental/off by default. A future OpenUSD helper is a separate, justified project, not a prerequisite for the first release.

**Maya ASCII (`.ma`) thumbnail support:**
- Maya ASCII files can have associated native 256×256 scene swatches stored as `.ma.swatch` files in the project `mayaSwatches` folder. When present, validate and use the sidecar image as the preferred lightweight thumbnail source; do not assume every `.ma` file has one or that it is current.
- Add an optional Maya batch-worker fallback for `.ma` scenes with no valid swatch. When Maya is installed and licensed on the machine, open the scene in an isolated temporary workspace and render a bounded, fixed-view thumbnail. Do not bundle or redistribute Autodesk Maya or require it for Dynamic Media to launch.
- Treat the Maya worker as an optional external importer. Detect executable/version availability; impose a process timeout, memory/file-size limits, cancellation and clean temporary-file cleanup. Return a clear “Maya unavailable/thumbnail unavailable” diagnostic when the worker cannot run.
- Maya scenes may contain MEL script nodes. Load scenes for thumbnail generation with script-node execution disabled (e.g. Python API `cmds.file(..., executeScriptNodes=False)`) and do not execute scene scripts, callbacks or arbitrary embedded commands. Keep texture/reference loading constrained to approved local paths; no network fetches.
- A lightweight `.ma` text parser may be used only as a low-fidelity last-resort preview path for explicitly supported primitive mesh data. Do not treat it as a complete Maya scene evaluator: references, procedural geometry, plugins, deformers, instancing and external assets can change the visible result. Label any such preview as approximate.
- Acceptance: test `.ma` with a native swatch, without a swatch, with missing references, script nodes, procedural/plugin-dependent content, malformed/truncated text, and Maya absent. Preserve rename/selection responsiveness while the worker runs.

**BVH static preview:** parse its hierarchy and offsets and bake a rest/reference-pose skeleton thumbnail. It is not a mesh file.

**Acceptance:** each extension has real test fixtures and a documented supported path; malformed/unsupported cases produce clear failure states; no format is declared supported based on filename extension alone.

### WP5 — Skeleton and animation metadata, thumbnails and opt-in playback

Keep animation separate from gallery rendering.

**FBX:**
- Retain ufbx. Add animation-stack/take enumeration, duration and bone hierarchy extraction using its documented animation evaluation APIs.
- Evaluate selected stacks correctly; do not manually interpolate raw FBX curves or ignore rotation order, pivots, pre/post rotations and layer composition.
- A file may contain multiple takes/actions; preserve their names and duration.

**BVH:**
- Add a small bounded hierarchy/motion reader or use Assimp C API if its data model fits the shared adapter.
- Validate hierarchy, OFFSET, CHANNELS, frame time, sample count and motion values.
- Account for Three.js BVHLoader's single-root limitation if that viewer route is used. Test multi-root input and report unsupported cases clearly.

**GLB/glTF:**
- Apply the same rig/clip capability detection and opt-in Presenter policy when supported skin/joint/animation data is available.
- Full GLB model viewing remains Windows Open With; do not build a duplicate internal full GLB viewer.

**Required if/else states:**
- No mesh and no skeleton: format icon + diagnostic.
- Mesh, no skeleton: ordinary neutral geometry thumbnail.
- Skeleton, no mesh, no clips: static rest/reference-pose bones thumbnail; playback unavailable.
- Skeleton with clips: static thumbnail by default; animation disabled until user opts in.
- One clip: select it automatically after opt-in.
- Multiple clips: show action dropdown after opt-in.
- Selected action thumbnail: optional deterministic representative pose (recommended midpoint), cached separately by action and sampled time.
- Never autoplay in gallery or normal preview. Playback is only available after enabling animation and opening Bone Presenter.

**Inspector controls:** show capability labels (Mesh, Skeleton, Clips: N); reveal animation controls only when supported; make disabled reasons clear. The animation checkbox is explicit opt-in.

**Acceptance:** rest-pose skeleton thumbnail, clip names/durations, correct action selection, no autoplay, cache separation, malformed skeleton safety, and FBX multiple-take fixtures.

### WP6 — Bone Presenter and optional fullscreen inspection

Two distinct experiences:

**Bone Presenter (normal animation preview):**
- Skeleton-only simple viewport.
- Basic orbit/pan/zoom, fit/reset view, play/pause, loop, speed and timeline scrub.
- Action dropdown for multiple clips.
- No material editing, texture controls or full DCC toolset.
- Only entered by explicit user action after animation opt-in.

**Full Preview lightbox (FBX/BVH only initially):**
- Add a separate fullscreen button in the Inspector.
- FBX: full mesh scene with skeleton overlay and animation playback.
- BVH: animated skeleton view.
- Escape closes; focus returns to Dynamic Media.
- Keep the helper optional and isolated.

**Recommended engine:** locally bundled Three.js (MIT) for FBXLoader, BVHLoader and animation clips/AnimationMixer, hosted in an optional WebView2 helper. No CDN or runtime network calls. Keep all assets bundled and version-pinned.
- Probe WebView2 runtime at runtime. It is commonly present on Windows 11 and many Windows 10 installs but not guaranteed on all LTSC/server/clean installations.
- Do not bundle the large fixed WebView2 runtime by default.
- If WebView2 is missing, offer an explicit Blender GUI fallback for FBX/BVH or report the feature unavailable. Do not block core app startup.
- Do not turn the helper into a general 3D editor or add a large suite of unrelated controls.

**GLB full preview:** use a Windows Open With/default association action. Do not add the FBX/BVH lightbox to GLB. The opt-in GLB Bone Presenter remains separate and is available only if rig/action metadata can be safely read.

**Acceptance:** FBX and BVH preview, playback, action switching, close/focus restoration, missing-runtime fallback, no CDN, bounded resource usage, and no effect on normal app startup.

### WP7 — Settings immediate repaint

Implement from Section 3 of `AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`.
- When palette/font settings change, invalidate and immediately repaint all affected child controls/descendants, not only the parent content panel.
- Use a shared helper with safe child enumeration and appropriate Win32 invalidation/update behavior. Avoid recursively destroying/recreating the Settings dialog.
- Ensure transparent/static text controls receive the new theme/font colours without requiring scroll, hover, click, resize or tab change.
- Keep the existing periodic timer only for genuinely dynamic status labels. Timer refresh and theme-change repaint are separate responsibilities.
- Avoid repaint storms and reentrant control recreation; repaint only affected window/control trees.
- Test Appearance and font changes across every Settings category, including transparent labels, buttons, edit fields, list controls, nested pages and open subpanels.

**Acceptance:** visible text/font changes immediately and consistently across all descendants without user input; status timer remains functional and does not recreate the dialog.

### WP8 — Integration, regression, documentation and release

- Integrate in small independently reviewable commits, in the order above. Avoid a monolithic untestable change.
- After each work package, update the relevant tests and status documents; after dependency changes update `docs/DEPENDENCIES.md`, CMake and runtime packaging together.
- Keep `AGENTS.md`, `docs/AI_HANDOVER.md`, `docs/AI_CHANGELOG.md`, `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` and the detailed handoffs synchronized.
- Preserve the existing Windows workflow and Ninja/MSVC/vcpkg approach. Do not redesign CI to make it green.
- Build from a clean Windows x64 Release directory; run all CTest suites; install; verify runtime DLLs; run `DynamicMedia.exe --self-check`; verify packaged docs/defaults; create and inspect the portable ZIP; upload the artifact.
- Perform actual Windows 10 and Windows 11 manual acceptance for theme, Settings repaint, Shell menu/provider behavior, rename while thumbnail baking, renderer switching, Blender importers, animation controls and viewer behavior.
- Verify the final artifact can start on a clean supported Windows machine without a developer environment. Optional Blender and WebView2 features must degrade gracefully if absent.
- Record exact commit SHA, workflow run URL, CTest count, artifact name/size and manual test results. Do not call release complete if any required gate is skipped or unverified.

## 4. Dependency and implementation choices (summary)

| Need | Preferred option | Reason / boundary |
|---|---|---|
| 3DS / 3MF / DAE static geometry | Assimp C API | Common importer layer, app remains C17 |
| USD / USDZ thumbnail | Blender background importer | Texture import can be disabled; avoids experimental Assimp USD importer |
| FBX skeleton/actions | Existing ufbx | Already integrated; animation stack/evaluation APIs |
| BVH skeleton/motion | Minimal bounded parser or Assimp C API | Motion-only data, not a mesh |
| Bone Presenter / FBX-BVH lightbox | Three.js, optional WebView2 helper | Existing FBX/BVH loaders and animation mixer |
| Full GLB model | Windows Open With | Avoid duplicating a general 3D viewer |
| Common Windows-supported thumbnails | Existing Windows Shell thumbnail API | Reuse installed providers only when they return real thumbnails |
| Ordinary gallery preview | Existing native neutral geometry rasterizer | Fast, cached, no texture dependency |

Do not add lib3mf unless fixture results show Assimp cannot meet the required geometry/transform behavior. Do not add OpenUSD to the main process as an exploratory dependency. Do not package Blender, Three.js runtime network dependencies or a fixed WebView2 runtime as mandatory components.

## 5. Required UI behavior summary

- Gallery: cached static thumbnails only; no animation autoplay.
- Model Inspector: two-position renderer toggle `Built-in | Blender`.
- Windows Shell: optional real-thumbnail source/fallback, not another toggle position.
- Animation Inspector: appears only when skeleton/clip metadata is available; animation opt-in starts off.
- Action selector: appears when multiple clips exist.
- Bone Presenter: simple skeleton animation view entered explicitly.
- Full Preview: separate fullscreen lightbox button for FBX/BVH only.
- GLB: full model goes through Open With; optional bone Presenter only if valid rig/action data exists.
- Rename and file selection must remain available while previews are baking.

## 6. Explicit exclusions

- No general-purpose 3D authoring, sculpting, rigging, material editing, texture painting or physics.
- No PBR/texture requirement for identification thumbnails or bone inspection.
- No animation playback in gallery cards or automatic background thumbnail baking.
- No mandatory Blender, WebView2 fixed runtime, OpenUSD or heavyweight rendering engine in the core app.
- No global Windows colour, registry personalization or file-association changes.
- No FTP transport work in this task.
- No Seamless-Cam changes or cross-repository code movement.
- No unrelated refactor or redesign while closing this scope.

## 7. Required documentation and handoff updates

During implementation:
- `AGENTS.md`: keep this final plan as the required top-level implementation contract.
- `docs/AI_HANDOVER.md`: keep the active task list and current blockers accurate.
- `docs/AI_CHANGELOG.md`: append chronological, factual implementation and test outcomes.
- `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`: mark each work package using the status vocabulary below and cite exact evidence.
- `docs/DEPENDENCIES.md`: record pinned versions, licenses, importers, runtime packaging and optional/required status.
- `docs/BUILD_DIAGNOSTICS.md`: record every failed Windows workflow with exact run/job/step/error and skipped downstream steps.
- Detailed handoffs: preserve format-specific source notes and acceptance cases; update stale recommendations when code changes.

At final closeout:
1. Mark every WP0–WP8 item implemented/tested/manual/release verified only where evidence exists.
2. List any intentionally unsupported file variants and their diagnostics; do not hide them.
3. Record the final Windows x64 artifact and its workflow.
4. State that Dynamic Media is complete and hand over control to the user for the next, separate Seamless-Cam task. Do not start that next project autonomously.

## 8. Status vocabulary and release gates

Use these exact distinctions:
- **Specified:** requirement and design documented.
- **Implemented:** source code exists.
- **Unit-tested:** relevant tests pass, naming platform and suite.
- **Windows-CI-verified:** Windows workflow passed all required compile, CTest, install, self-check and packaging steps.
- **Manually verified:** behavior exercised in the actual Windows desktop on the stated Windows version.
- **Release verified:** all required CI, package, runtime and manual acceptance gates passed.

The final Dynamic Media closeout requires:
- WP1 Windows 11 theme matching and documented/verified Windows 10 behavior.
- WP2–WP5 static formats, renderer selection, skeleton metadata and opt-in animation behavior according to the declared supported formats.
- WP6 Bone Presenter and FBX/BVH Full Preview behavior, with graceful optional-runtime fallback.
- WP7 immediate Settings repaint.
- Full Windows CI success and a valid uploaded Windows x64 artifact.
- Manual Windows 10/11 acceptance for the relevant features.
- All docs and dependency manifests synchronized.
- No open P0 issue, failing test, missing runtime dependency or unverified release packaging step.

If a lower-priority optional feature cannot be safely completed, explicitly record it as deferred and obtain the user's approval before declaring Dynamic Media complete or moving to Seamless-Cam.

## 9. Reference handoffs and technical sources

Detailed internal task documents:
- `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`
- `docs/AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md`

Research references are maintained in the advanced-format handoff, including Assimp C API/importer list, Blender 5.2 importer documentation, OpenUSD USDZ specification, ufbx animation docs, Three.js FBX/BVH loaders and animation system, Microsoft Shell thumbnail API and WebView2 deployment documentation. Re-check upstream compatibility/version details before pinning dependencies; do not rely on floating `master` behavior.
