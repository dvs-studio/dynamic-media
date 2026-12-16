## Final standalone viewer verification — 2026-12-14

<badge not included> **Windows CI green:** [Run #142](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334) on final source commit [`6e51ea66c56bdfd4eae91e3e0afe784060af4269`](https://github.com/dvs-studio/dynamic-media/commit/6e51ea66c56bdfd4eae91e3e0afe784060af4269).

- Full MSVC x64 + Ninja configure/build: passed.
- CTest: 6/6 passed.
- Install, runtime DLL checks and packaged `DynamicMedia.exe --self-check`: passed.
- Installed standalone viewer checks: file exists, complete embedded bundle, loader identifiers present, no CDN includes and inline JavaScript passes `node --check`.
- Portable Windows ZIP and diagnostics artifacts uploaded.
- Final hardening: viewport remains a drag/drop target after a model is loaded; native Edge uses an isolated temporary profile with `--allow-file-access-from-files`, ensuring local model/companion-buffer reads are enabled even when the user's regular Edge session is already running.
- Intermediate run #140 exposed an incomplete brace edit in the Edge profile launch block; final source corrected the scope and duplicate startup declarations. Run #142 verifies the corrected revision end-to-end.
- **Manual GPU/WebGL interaction is still required.** CI validates JS syntax/package integrity and native pipeline, not live interactive rendering across exporter variants.

Artifact: [Dynamic-Media-Windows-x64.zip](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334/artifacts/16774426149). Viewer: [`resources/viewer/index.html`](https://github.com/dvs-studio/dynamic-media/blob/main/resources/viewer/index.html). Standalone guide: [`VIEWER_STANDALONE.md`](VIEWER_STANDALONE.md).

## Standalone 3D viewer repair — 2026-12-14

- Replaced the old metadata-only placeholder at `resources/viewer/index.html` with a single-file offline WebGL viewer. The former file drew a decorative 2D grid/ellipse and had no model parser, 3D scene, skeleton display or animation player.
- Embedded Three.js r128 and matching FBXLoader, BVHLoader, GLTFLoader, OrbitControls, NURBSUtils and NURBSCurve scripts. No CDN, separate JS file, npm install or runtime network access is required.
- Supports local open/drop for FBX, BVH, GLB and glTF 2.0; multi-select glTF companion files for external buffers. Dynamic Media's FBX/BVH launch now includes Edge's `--allow-file-access-from-files` flag for local model/sibling buffer reads.
- Added a WebGL viewport, orbit/pan/zoom, fit view, mesh/vertex/bone/clip counters, skeleton overlay, wireframe, grid/axes, clip selection, paused-by-default Play/Pause, loop, speed and timeline scrubbing.
- Textures are intentionally replaced with neutral pixels; this viewer is for geometry/rig/motion testing, not PBR. Required Draco/Meshopt compressed glTF is not decoded; bundled BVHLoader is single-root.
- Windows package CI now validates viewer presence/size, embedded loader identifiers, no remote CDN includes and inline JS syntax via Node `--check`.
- Source commit: [`478f1fec`](https://github.com/dvs-studio/dynamic-media/commit/478f1fec10a17802a7a0f26a56bb74a887960ddd). Windows run #138 is the first full build/test/package verification of this change; manual Edge/WebGL runtime checks remain necessary.

## Latest verified Windows build handover — 2026-12-14

<badge not included> Latest main commit: `32fcae7663f147cceff36029db46daad88584d99`.

- **Windows Actions run #136 passed completely:** https://github.com/dvs-studio/dynamic-media/actions/runs/49276524129
- MSVC x64/Ninja configure + full build/link: passed.
- CTest: 6/6 passed.
- Install, Assimp/runtime DLL checks, packaged executable self-check, docs/defaults checks, portable ZIP and artifact uploads: all passed.
- Previous run #135 built successfully but failed one `test_model_geometry` assertion due to case-sensitive diagnostic wording. Commit `32fcae7663f147cceff36029db46daad88584d99` corrected the text to name “the Draco extension” and “the Meshopt extension”; run #136 verified it.
- Required Draco/Meshopt compression is still not decoded by the built-in reader. It is rejected explicitly; Blender is the documented fallback.
- Run history and cancellations are classified in [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).
- Current user/assistant troubleshooting exchange and result are preserved in [CONVERSATION_LOG.md](CONVERSATION_LOG.md).
- Local clone was attempted but GitHub DNS resolution was unavailable in the execution environment; source/workflow/diff were reviewed through GitHub APIs. Do not claim local Windows compilation.
- Manual Windows desktop interaction/DPI testing remains outstanding.

Continue with product/UI work only after reading [AGENTS.md](../AGENTS.md), [BUILD_AND_RELEASE.md](BUILD_AND_RELEASE.md), [DEPENDENCIES.md](DEPENDENCIES.md), [GUI_RETOUCHING.md](GUI_RETOUCHING.md), and [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).

---

## Latest repair handover — 2026-12-13

- vcpkg/Assimp/Minizip configuration now succeeds and native build completed in run #124. The prior remaining issues were two independent source/test defects.
- MSVC C2039: `dm_theme.c` referenced missing `DmThemePalette.selection_border`; removed the stale hash reference in `7a3e4b6`.
- CTest 6/6: Draco test fixture declared a required extension but still provided ordinary uncompressed POSITION geometry and no primitive-level Draco extension. Added early rejection of required Draco/meshopt in `dm_model_thumb.c` (`17cb0d5`) and a compressed-only extension fixture with explicit diagnostic assertions (`0ebc56d`).
- Current combined Windows verification is run [#128](https://github.com/dvs-studio/dynamic-media/actions/runs/49097958363). Await all six CTest suites, install/runtime/self-check, portable archive and artifact upload before marking green.
- Do not claim that a compile-only success proves model import coverage. Keep the Draco rejection test distinct from actual Draco decoding; actual decoding remains unsupported by the built-in cgltf reader and should route users to the Blender renderer.

---

## Follow-up to dependency repair — 2026-12-13

The first manifest repair commit `16dd04044c9d9679eb662fc65e49b82d3333e8a7` corrected the `kubazip 0.3.7` archive-hash failure by moving to the registry commit that updated kubazip to `0.3.15#1`. Its Windows run [#115](https://github.com/dvs-studio/dynamic-media/actions/runs/49054134495) passed kubazip installation but then failed while configuring the pinned Assimp 6.0.4 port: Assimp expected CMake target `unofficial::minizip::minizip`, while the newer baseline had resolved Minizip 1.4 with a changed target contract.

The manifest was therefore refined in commit `09a0d7ccca8cbfaef0ff397810142371c3a28705` to add explicit override `minizip 1.3.1#1`, retaining compatibility with the current Assimp 6.0.4#2 pin. It continues to pin the existing direct FFmpeg, WebP, GIF, PNG and SQLite versions rather than taking an uncontrolled upgrade. No native application source has been changed in this dependency repair.

**Current verification:** Windows run [#119](https://github.com/dvs-studio/dynamic-media/actions/runs/49054416327), commit `09a0d7ccca8cbfaef0ff397810142371c3a28705`, is the workflow for the Minizip override. It was still in progress at the time of this document update. Do not mark the dependency repair verified until this run reaches a terminal result and its configure, build, six CTest tests, install/self-check, portable archive and artifact upload steps are inspected. If another vcpkg target/version incompatibility appears, continue pinning the incompatible transitive dependency rather than removing checksum verification or weakening Assimp integration.

---

# Current handover — 2026-12-13

## Current handover — 2026-12-13

- Latest Windows run #114 fails before C17 compilation because vcpkg's pinned `kubazip 0.3.7` source archive no longer matches its expected hash.
- A candidate targeted dependency repair is now in `vcpkg.json`: corrected registry baseline `504152f3f2a9fc3290c4214d05ff641be2c9b4c1`, `kubazip 0.3.15#1`, and explicit overrides preserving the currently used direct library versions.
- The dependency change is not verified until a new Windows run passes configure, compile, six CTest tests, runtime self-check and packaging.
- Do not claim a Dynamic Media source regression from run #114; the compiler was never reached. Keep all work in this repository separate from Seamless-Cam.

---

## Final AI Studio execution handoff — Dynamic Media closeout

The authoritative coding and release contract is [AI_STUDIO_FINAL_EXECUTION_PLAN.md](AI_STUDIO_FINAL_EXECUTION_PLAN.md). It consolidates all outstanding Dynamic Media work into ordered work packages and release gates. Read it before making further changes.

Detailed technical references:
- [AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md](AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md) — Windows titlebar/caption/border theme, geometry-first thumbnail reliability, Settings immediate repaint.
- [AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md](AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md) — 3DS/3MF/DAE/USD/USDZ/BVH, Assimp/Blender/Shell strategy, skeleton thumbnails, FBX/BVH/GLB animation, Bone Presenter and optional fullscreen preview.

### Remaining implementation sequence

1. Establish a clean baseline, regression fixtures and current Windows CI status.
2. Implement Windows 11 DWM palette matching for every app-owned top-level window; choose and validate Windows 10 custom-frame or native-frame fallback.
3. Finish reliable geometry-first background thumbnail baking, topology handling, diagnostics, cache/cancellation and override preservation.
4. Add the Inspector Built-in | Blender renderer toggle; probe Windows Shell only as an optional real-thumbnail source.
5. Add Assimp-backed 3DS/3MF/DAE static geometry and Blender-backed USD/USDZ thumbnails; document exact importer limitations.
6. Add FBX/BVH/GLB skeleton and action metadata, bones-only static thumbnails and explicit animation opt-in/action selection.
7. Add simple Bone Presenter and optional Three.js/WebView2 fullscreen FBX/BVH preview; GLB full model remains Open With.
8. Fix immediate Settings descendant repaint after theme/font changes.
9. Pass full Windows CI, real Windows 10/11 acceptance, install/runtime/package checks and final artifact upload; synchronize all docs.

**Project boundary:** Do not begin Seamless-Cam while Dynamic Media has open release gates. Once Dynamic Media passes Windows CI and manual Windows 10/11 acceptance, stop in this repository and wait for the user's separate Seamless-Cam instruction. Do not cross-edit or combine the two repositories.

**FTP boundary:** FTP networking remains separately assigned and is not part of this closeout plan. Follow `docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`; do not embed credentials in URIs, command lines, logs or cache metadata.

**Status (2026-12-11):** Work Packages **WP1–WP7** and **WP8** source/test additions are **Implemented** across `native/`, `tests/`, `resources/`, `vcpkg.json`, `CMakeLists.txt`, and `.github/workflows/windows-build.yml`. Pure-C17 tests (`test_settings_and_layout`, `test_navigation_quicklook`, `test_paths_and_formats`) and a Linux C17 `dm_model_anim` + `dm_bone_presenter` check compile and pass under `gcc -std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined` on Linux. Full Windows MSVC x64 + Ninja + vcpkg (`assimp`) compilation, 6/6 CTest targets, `--self-check`, portable ZIP packaging, and manual Windows 10/11 desktop acceptance remain **Awaiting Windows CI / Pending manual Windows verification**.

## Active native engineering update — 2026-12-10

The current source change covers Windows shell handoff, audio audition controls, navigation history, model geometry fallback and settings-panel refresh:

- Gallery double-click and Enter use `ShellExecuteW(..., "open", ...)` for the Windows default association. Space remains the QuickLook/Bridge action and receives the selected full file path for any non-folder media kind.
- Right-click composes a native Shell `IContextMenu` (including `IContextMenu2/3` menu-message forwarding) and a Dynamic Media submenu. The app submenu includes an explicit Open with dialog.
- The Inspector audio controls expose hover delay, loop and manual Play/Stop. Loop is a persisted `audio.preview_loop` setting applied to the FFmpeg/WASAPI service; delay changes reschedule a pending hover dwell.
- Internal `__HOME__` is a real navigation-history destination. The Navigation pane also provides a Windows Quick Access launcher.
- Existing glTF/GLB and ufbx FBX/OBJ loaders remain geometry-first and do not require texture extraction. The new parser adds binary/ASCII STL and ASCII PLY geometry-only thumbnails.
- A 1.5-second settings-window timer updates only dynamic page labels/content; it does not recreate the dialog or restart/reload the main app.
- New CTest coverage exercises ASCII STL, binary STL, ASCII PLY, Quick Access history and audio-loop setting persistence.

**FTP boundary:** Dynamic Media does not implement FTP transport. AI Studio owns FTP connection/authentication, Explorer transfer integration, directory listing, stream sampling and preview-cache creation. The integration contract is in `docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`. Pass a credential-free remote URI plus opaque connection reference or, preferably, a local preview-cache path and metadata. Never place FTP credentials in a URI, command line or log.

**Verification status:** source updates and CTest additions are prepared. Do not mark the Windows build or tests successful until the post-change Windows Actions run completes successfully. Physical Windows Shell menu, file-association and audio-device behaviour still require manual acceptance.


# AI Handover Guide — Dynamic Media

## Repository layout and dual-target structure
- Native C17 Windows application: `native/`, `resources/`, `tests/`, `CMakeLists.txt`, and `vcpkg.json`. Windows x64 CI builds and packages this target.
- Web setup console: `src/`, `index.html`, `package.json`, and `vite.config.ts`. This is a separate React/Vite target; passing its npm checks does not verify the native Windows executable.

## Core engineering rules
1. Keep the native project strict ISO C17: `project(DynamicMedia VERSION 1.0.0 LANGUAGES C)`, `CMAKE_C_STANDARD 17`, required standard, and extensions disabled. Never add C++ as a fallback.
2. Keep `vcpkg.json`, CMake package discovery, linked targets, and runtime DLL packaging synchronized. Verify ports/features against vcpkg before adding dependencies.
3. Preserve SQLite .xcache tracking. Clearing thumbnails must not leave orphan files or stale rows.
4. Keep Explorer shell integration scoped to HKCU.
5. Preserve the Windows-native media workspace architecture and keep the web setup console separate.
6. Read [AGENTS.md](../AGENTS.md), [BUILD_AND_RELEASE.md](BUILD_AND_RELEASE.md), [DEPENDENCIES.md](DEPENDENCIES.md), [GUI_RETOUCHING.md](GUI_RETOUCHING.md), and [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) before build-system or UI changes.

## Selected Windows build strategy

**Use MSVC x64 + Ninja.** The workflow initializes the MSVC command-line environment with `ilammy/msvc-dev-cmd@v1`; CMake's Visual Studio generator failed because it could not discover a Visual Studio IDE instance even though `cl.exe` was available. Ninja uses the initialized compiler environment without that IDE discovery requirement.

The correction is committed in [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d). The workflow removes the old build directory, configures with `-G Ninja` and `-DCMAKE_BUILD_TYPE=Release`, and retains the existing vcpkg toolchain and x64-windows triplet. Do not revert to the Visual Studio generator unless the runner is explicitly verified to expose a discoverable Visual Studio instance.

## GUI Architecture & Retouching

See [GUI_RETOUCHING.md](GUI_RETOUCHING.md) for the implemented Win32 C17 unified layout geometry (`dm_ui_layout.c`), dark double-buffered rendering (`dm_main.c`), command registry (`101..114, 199`), native 11-category Settings window and Customize Toolbar dialog (`dm_dialogs.c`), independent 5-second muted gallery preview scheduler (`dm_preview_scheduler.c`), QuickLook Spacebar handoff (`dm_quicklook.c`), and `WM_APP` worker rules.

## Current verification status — 2026-11-29 (Run #25)

The latest Windows run is [#25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650), on documentation commit [`cb6625f94c38606130cce1d48e642b959da976ce`](https://github.com/dvs-studio/dynamic-media/commit/cb6625f94c38606130cce1d48e642b959da976ce). The native source tree is unchanged from Run #17's commit `05bd6080036ba9018039c33f998a6e7cb7a39f1b`.

- MSVC/Ninja configuration and native compilation/link succeeded for `DynamicMedia.exe`, `dm_core`, and all five CTest executables.
- CTest passed **2/5**: `test_settings_and_layout` and `test_db_and_xcache`.
- CTest failed **3/5**: Windows path semantics in `test_paths_and_formats` (line 170), POSIX breadcrumb expectations in `test_navigation_quicklook` (line 95), and animated APNG output in `test_decoder_smoke` (line 289).
- Install, packaged runtime self-check, ZIP and artifact upload were skipped.
- The GIF decoder has a separate confirmed use-after-free: `gif->ImageCount` is read after `DGifCloseFile()`.

Run #17 had the same three CTest failures. Runs #18–#24 were cancelled by the workflow's concurrency policy during rapid documentation commits; they are not separate code failures. Runs #14–#16 completed successfully on earlier commits, but do not verify the current source baseline.

The exact assertions, source locations, APNG investigation checklist and GIF fix recommendation are in [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md). The prioritized product gaps and manual UI verification plan remain in [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md). Do not call the current branch CI-green or release-ready.
 
## Required acceptance checks
- CMake configures using Ninja (`-DCMAKE_BUILD_TYPE=Release`, `-DBUILD_TESTING=ON`) and detects MSVC x64 (`cl.exe`).
- `dm_core`, `DynamicMedia.exe`, and all 5 CTest executables compile and link as strict ISO C17.
- `test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`, `test_db_and_xcache`, and `test_decoder_smoke` pass under CTest.
- Install contains `DynamicMedia.exe`, `resources/defaults.ini`, all 7 docs under `docs/`, MSVC runtime DLLs, and required vcpkg DLLs (`avcodec`, `avformat`, `avutil`, `swscale`, `swresample`, `webp`, `gif`, `png16`, `sqlite3`).
- `dumpbin /dependents` runs, packaged `DynamicMedia.exe --self-check` passes with PATH restricted to System32, and packaged `resources/defaults.ini` verifies `gallery_preview_seconds=5` and `gallery_preview_muted=1`.
- Portable `Dynamic-Media-Windows-x64.zip` is non-empty and uploaded as `Dynamic-Media-Windows-x64`.

Record actual results in `docs/AI_CHANGELOG.md` and `docs/BUILD_DIAGNOSTICS.md`. Never report a local-only or uncommitted fix as CI-verified.

## Desktop redesign handoff status

The native redesign is substantially implemented. Windows CI build, test and portable packaging are verified on Run #32, but the product is **not fully feature-complete or manually release-validated**. Use the feature-by-feature status in [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md). In particular, do not describe APNG as working until its failing decoder test is fixed, do not describe audio visualization or DJV/Everything/Browse Location as implemented, and do not claim the folder-local `.Xcache` requirement is met by the current app-level cache location.



## Current priority

CI repairs for Windows path tests, APNG decoder availability and GIF cleanup are verified by Run #32. Do not repeat those fixes without new evidence. Next work should address the outstanding product/UI items in [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md), with manual Windows validation kept separate from CI claims.


## Latest repair instructions — Run #25

The immediate code-repair queue and evidence-backed recommendations are in [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md), under **Latest Windows CI audit — Run #25**. Fix the platform-conditional test assertions, diagnose APNG with FFmpeg stage/frame diagnostics, and fix the GIF post-close dereference before adding features. Keep C17, MSVC/Ninja, vcpkg baseline, cache/database contracts and HKCU-only Explorer integration unchanged.



## Verified Windows CI — Run #32 (2026-11-30)

**Current status: Windows x64 CI GREEN for the exact commit below.** This section supersedes earlier pending/failing Run #25 repair queues; those remain historical evidence.

- Run: [Windows x64 Run #32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125), ID `46396132125`.
- Verified commit: `457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`.
- Toolchain: MSVC x64 + Ninja + vcpkg, strict ISO C17.
- CMake configure and native application compile/link: passed.
- All five CTest executables: passed (5/5).
- Install, runtime dependency/self-check, packaged docs/defaults verification, portable ZIP creation and artifact upload: passed.
- Diagnostic artifact: `dynamic-media-ci-diagnostics-32`.
- Portable Windows artifact: `Dynamic-Media-Windows-x64`.

### Repairs validated by Run #32

1. **Windows path tests:** POSIX-only `/tmp/clip.mp4` and `/home/artist/clips` assertions are guarded out on Windows. Drive-root and UNC path coverage remains active; production Windows path semantics were not weakened.
2. **APNG decoder availability:** the vcpkg FFmpeg manifest enables the `zlib` feature. The pinned FFmpeg port disables autodetection; enabling zlib builds/registers the APNG decoder. Earlier diagnostics showed the APNG demuxer and video stream existed but the decoder was missing. Run #32 passes the synthetic two-frame APNG smoke test.
3. **APNG stream selection and diagnostics:** APNG decoding can select the APNG video stream, including an attached-picture stream where appropriate. Failure diagnostics report demuxer, stream, codec and decoder details.
4. **GIF object lifetime:** `gif->ImageCount` is cached while the giflib handle is alive and used after `DGifCloseFile()`; the closed handle is not dereferenced.
5. **CI reporting:** the workflow emits a job summary and uploads a diagnostic bundle alongside the portable application ZIP.

### Remaining product validation & post-#32 updates (2026-11-30)

Run #32 proved the baseline Windows CI build/test/package path (`457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`), not visual correctness across every Windows DPI scale/display.

Since Run #32, all P0/P1/P2 backlog items have been **implemented** in `native/`, `resources/defaults.ini`, `CMakeLists.txt`, `src/App.tsx`, and `tests/` (see [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md)):
- P0 hardening: `dm_decoder_diagnose_ffmpeg`, APNG fail-fast on broken animated decode, GIF bounds/lifetime hardening.
- P1 formats & audio: `DM_MEDIA_JPEG`, `DM_MEDIA_BMP`, `DM_MEDIA_TIFF` stills, non-baked 48-bin audio waveform (`DM_MEDIA_AUDIO`) with hover/selected animated L/R VU meter.
- P1 cache ownership: folder-local hidden `.Xcache` (`<folder>\.Xcache\xcache.db`, pre-checked for unchanged `thumb_max_dim`/mtime/size, non-overlapping `Preparing folder .Xcache: X / Y [Cancel]` banner, app-level fallback for unwritable/portable paths).
- P2 optional tools: `dm_integrations.c/.h` for Browse Location, DJV image-sequence detection/prompt/launch, and Everything Search (`djv_exe_path`, `everything_exe_path`).

**Verification status:** Pure-C17 tests (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) pass locally on Linux (`gcc -std=c17 -Wall -Wextra -Werror`, both `-O2 -DNDEBUG` and `-g -O1 -fsanitize=address,undefined`). Push the repository to trigger a fresh Windows GitHub Actions run verifying MSVC x64 compilation, all 5 CTest suites (`test_db_and_xcache`, `test_decoder_smoke`), `--self-check`, and ZIP packaging, then manually test Win32 resizing, toolbar overflow/customization, `.Xcache` cancel/revisit, audio VU animation, DJV sequence prompt, QuickLook handoff, and worker shutdown.


## 2026-11-30 — Visual redesign and continuous preview handover

See docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md for the source-audited brief based on main commit ae6c40f9863b5aa06832a636e502c32e60ba1242. It covers Infinite live preview looping, five theme presets, editable palette, automatic text contrast, typography, generated icons, workspace hierarchy and staged startup preloader.

Current findings: dm_scheduler_step_card_playback currently stops video at the five-second preview boundary; GIF/WebP/APNG uses loop_animated_images plus embedded loop_count. The gallery timer already uses clamped elapsed time and dirty-rectangle invalidation. Appearance offers Dark/System/Light and five accents but no complete palette editor, text contrast or font controls. Settings uses fixed GDI brushes/text colours. Toolbar already supports icon-only mode and overflow. Existing .Xcache preparation banner is the base for loading feedback.

Status: specification only. No source implementation of infinite video loop, theme engine, icon assets or startup splash is included in this documentation update. Keep CI and manual verification status separate.


## 2026-11-30 — Drag/drop, audio hover, PNG quality and materials handover

The full requirements are in Sections 14–15 of `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md`.

New source-audited findings: static PNG and one-frame APNG pass through `decode_png_file()`; `scale_bgra_bilinear()` actually performs nearest-neighbour sampling; poster thumbnails default to 256 px; static items can use that poster in the larger inspector because the animated preview scheduler is not used for stills. The main UI's final GDI fit uses HALFTONE, but this cannot restore detail already lost in the decoder or poster cache. Bump a resampler version and regenerate stale posters, then add a selected-still high-resolution path rather than making all cached posters huge.

Audio currently produces an in-memory waveform and VU animation only. No audio output service was found. Preserve the focus animation and add a separate hover-only audio stream for `DM_MEDIA_AUDIO`; one stream, 300 ms dwell, 5 s sample cap, modest app gain and stop/fade on leave. Video and all non-audio media remain silent.

New requirements also include non-destructive OLE drag/drop from Explorer; Efficient/Balanced/High/Custom memory profiles; Mica main-window material and Acrylic transient surfaces using documented DWM APIs with a solid fallback; and a full font-combination selector. These are specification only, not implemented source features.


## Windows CI caution — Run #35

Run #35 built the executable but `test_decoder_smoke` terminated with `0xc0000374` (`STATUS_HEAP_CORRUPTION`); four other suites passed and downstream package steps were skipped. Run #34 had passed on the same application-source tree, because the intervening commit changed docs only. Do not assume the new redesign specification caused the crash. Inspect the diagnostic artifact, isolate the decoder smoke case, audit all partial decode cleanup paths and confirm the result of Run #36. Current Windows CI status is not green until the crash is resolved or conclusively explained.


## Run #36 result

The retest on the same application-source tree passed 5/5 CTest suites, packaged self-check and portable ZIP upload. The Run #35 `test_decoder_smoke` heap-corruption exception (`0xc0000374`) did not reproduce. It remains a historical unexplained anomaly rather than a confirmed repair. Continue to monitor decoder smoke stability on subsequent source commits.


## New interaction requirements: outbound drag and Explorer reveal

Implement both drag directions. In addition to accepting files dropped into Dynamic Media, allow gallery selections to be dragged out into compatible external Windows applications using native OLE DoDragDrop, an IDataObject and Unicode CF_HDROP paths. Default to copy/reference semantics; never move or delete originals. Preserve multi-selection and cancellation.

Add Ctrl+click on a file card to reveal its original file in Windows Explorer, plus a right-click Show in File Explorer command. Both invoke one shared Shell helper. Ctrl+click must be configurable because it conflicts with common multi-select expectations; explicit card controls must not trigger it. Folder items open directly; files are selected in their containing directory. Never reveal cache/thumbnail paths.

See docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md, Sections 16–17, for native API guidance, code placement, edge cases and acceptance tests.


## 2026-12-01 — Full Visual Redesign, Audio Audition, Still Resampling, DWM Materials & Shell Drag/Reveal Implementation

Sections 1–17 of `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` are now **implemented** in strict ISO C17 across `native/`, `resources/`, `CMakeLists.txt`, and `tests/`, and a full static Win32 header/API/struct/enum alignment audit has been completed:

- **Theme, Material & Typography Engine (`dm_theme.c/.h`, `dm_dialogs.c`)**: 5 semantic presets + editable `Custom` palette hex fields, WCAG contrast auto-foreground selection, 4 font profiles (90–130% scale), `DmThemeGdiCache`, and DWM Solid/Mica/Acrylic/Tinted backdrop application (`dwmapi` + solid fallback).
- **Icons, Branding & Splash (`dm_icons.c/.h`, `dm_splash.c/.h`, `resources/`)**: Vector icon registry paired with generated 16/20/24 px PNGs & app `.ico`, plus non-blocking staged splash UI.
- **Resampler & High-Res Still Preview (`dm_resampler.c/.h`, `dm_still_preview.c/.h`, `dm_decoder.c`, `dm_db.c`)**: Replaced nearest-neighbour `scale_bgra_bilinear()` with true area/bilinear resampling (`resampler_ver = 2`) and added 2-slot 32 MiB Inspector high-res still LRU caching.
- **Audio Hover Audition & Looping Budgets (`dm_audio_preview.c/.h`, `dm_preview_scheduler.c/.h`, `dm_settings.c/.h`)**: Added FFmpeg+WASAPI hover/click audition (`DM_MEDIA_AUDIO` only; 300 ms dwell, 5 s cap, 30% default gain, 100 ms fade) while keeping video previews strictly 5 s muted (`Source`/`Loop`/`Infinite`/`Off`, Efficient/Balanced/High/Custom memory budgets).
- **Bidirectional OLE Drag & Drop + Shared Explorer Reveal (`dm_dragdrop.c/.h`, `dm_drag_source.c/.h`, `dm_shell_actions.c/.h`, `dm_gallery_input.c/.h`)**: Inbound drop zones + outbound `DoDragDrop` copy-only `CF_HDROP` + shared `explorer.exe /select` (`Ctrl+click` toggle & right-click `Show in File Explorer`).
- **Header Alignment & Linux Verification**: Fixed Win32 call/field alignment in `dm_types.h`, `dm_splash.c`, `dm_dialogs.c`, and `dm_main.c` (194 `dm_*` prototypes & all struct fields verified cleanly). Pure-C17 tests (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) pass on Linux under `gcc -std=c17 -Wall -Wextra -Werror` (`-O2 -DNDEBUG` and `-fsanitize=address,undefined`). Windows MSVC x64 CI (`test_db_and_xcache`, `test_decoder_smoke`, `--self-check`, packaging) and manual Win32 testing remain **pending** next GitHub push.



## 2026-12-01 — Audio audition and native UI retuning

The audio preview contract is now EOF-based rather than a five-second sample. `audio.hover_delay_ms` defaults to 1500 ms and is editable from Settings → Gallery & Playback. The Settings dialog and Customize Toolbar controls have palette-aware foreground/surface painting, rounded owner-drawn push buttons, and a custom Settings content scrollbar. See [AUDIO_HOVER_AND_UI_RETUNING.md](AUDIO_HOVER_AND_UI_RETUNING.md) for exact behaviour and validation boundaries.


## 2026-12-01 — Whole-folder compressed video preview cache gap

Source audit confirmed that the current folder preparation worker iterates all entries but only creates still poster thumbnails (and audio waveforms). The poster cache writer stores a header plus raw BGRA pixels; it is not compressed video. Live video previews are a separate path: pump_visible_previews queues visible animatable cards, dm_decode_gallery_preview samples the existing five-second muted segment into raw in-memory frames, and DmPreviewScheduler limits simultaneous decode jobs to 1–4 plus a memory budget.

This means the current program does not persist a compressed loop-preview clip for every video in the folder. The 1–4 setting is decode worker concurrency, not a valid fixed limit on visible animation loops. The required correction is documented in docs/VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md:

- Bake one compact muted preview clip for every supported video in the active folder, including off-screen entries; scrolling must not cancel the bake.
- Keep live playback viewport-focused: every visible video card should animate; off-screen cards stop decoding and release transient buffers.
- Use bounded shared workers/time-sliced streaming rather than one thread per card or a four-card active-loop ceiling.
- Add separate custom video_cache_fps (default 8, range 1–30), output dimension, codec-aware high-compression quality, cache validation, progress/cancel and LRU cleanup.
- Prefer AV1 only when actually available in the linked FFmpeg build, with tested fallbacks. Do not assume an optional encoder exists.
- Preserve the existing five-second muted gallery preview contract by default; the cache stores that segment for every video, not a transcode of each full source file.

**Status:** documentation/specification only. No Dynamic Media C source, Settings UI, FFmpeg encoder pipeline, cache schema or tests were changed in this commit. Do not mark the feature implemented until source and acceptance tests are complete.


## 2026-12-01 — Superseding handover: focus playback, audio hover, cache bake controls and theme refresh

Read [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md) before touching these systems. This addendum supersedes conflicting earlier statements in this file and older sections of the visual/preview documents.

Source-audited current state:
- pump_visible_previews currently considers only cards for which dm_ui_card_is_visible is true. There is no next-row warm-focus region.
- dm_scheduler_set_limits clamps worker concurrency to 1–4; dm_scheduler_pop_next also checks reserved/current decoded-frame memory. These are worker/memory constraints, not a legitimate four-card animation limit. The current full-frame reservation approach must be redesigned for many active cards.
- Audio hover uses ID_TIMER_AUDIO_DWELL and FFmpeg/WASAPI, one stream. Current default delay is 1500 ms, while the current service plays to EOF. The requested responsiveness target is 300 ms default; retain configurability and stop/fade on leave. Never unmute video.
- Existing gallery.target_fps and gallery.max_preview_dim are live preview controls; cache.thumb_max_dim is poster size. New video.cache_fps and video.cache_max_dim_px must be independent persisted settings.
- The current folder preparation path does not yet create a compressed video preview for every source video.
- WM_THEMECHANGED / WM_SYSCOLORCHANGE currently refresh the palette and invalidate the main HWND, but do not explicitly guarantee immediate redraw of every child HWND. Trace the settings-apply path and use a central theme-generation transaction with all-child invalidation/redraw.

Implementation order: (1) settings and theme refresh; (2) HOT viewport + one-row WARM scheduler with no active-card count ceiling; (3) compressed folder-wide video cache baker and independent FPS/pixel controls; (4) audio dwell polish; (5) automated + full Windows CI + manual desktop validation. Keep background bake work lower priority than interactive HOT/WARM playback. See the consolidated spec for detailed data model, lifecycle, failure handling and acceptance tests.

**Verification boundary:** this addendum and the linked spec are documentation only. No claim is made that the new scheduler, cache baker, bake controls or immediate theme propagation have been implemented by this commit.

## 2026-12-01 — Final media completion handover links

The current source-audited finalization scope and copy-ready AI prompt are:
- [MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md](MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md)
- [AI_SKILLS_AND_EXTERNAL_REFERENCE_REPOS.md](AI_SKILLS_AND_EXTERNAL_REFERENCE_REPOS.md)
- [dm-media-finalization.prompt.md](../.github/prompts/dm-media-finalization.prompt.md)

Read them alongside the earlier focus/baking/theme specification. This update is documentation/handover only. Do not assume the DJV, PNG, Shell, file-transfer or 3D-model features have been implemented merely because requirements and prompts are now committed.

## Image sequence to video export handover

See [IMAGE_SEQUENCE_TO_VIDEO_SPEC.md](IMAGE_SEQUENCE_TO_VIDEO_SPEC.md) for the complete right-click workflow, sequence detection, simplified presets, manual encoding controls, Auto-size/Ignore source-size differences, FFmpeg API/process architecture, non-blocking loader, progress/cancel, atomic output and tests. Existing FFmpeg decode linkage does not prove encoder availability. This is a specification until source implementation and Windows verification are complete.

---

## 2026-12-02 — Full Media, Transfer, 3D Thumbnails, Sequence Export & README Handover

All native C17 feature modules and test expansions requested in the handover specifications have been implemented and aligned across `native/`, `tests/`, `CMakeLists.txt`, `.github/workflows/windows-build.yml`, and root `/README.md`:

- **Headers aligned & audited**: restored full `DmMediaKind` (`DM_MEDIA_MODEL`, `DM_MEDIA_OTHER`), `DmThumbSource`, `DmFocusTier`, `DmCardPreviewState.deferred` / `warm_tick_acc_ms`, `DmMediaEntry` thumbnail metadata fields in `native/include/dm_types.h`, and compositor declarations (`dm_composite_bgra_over_rgb`, `dm_composite_bgra_over_checkerboard`) in `native/include/dm_resampler.h`. All 16 non-Win32/media modules + `third_party/ufbx/ufbx.c` pass strict `gcc -std=c17 -Wall -Wextra -Werror -fsyntax-only`.
- **Native modules added/updated**: `dm_shell_thumbs.c/.h`, `dm_video_cache.c/.h`, `dm_model_thumb.c/.h`, `dm_seq_export.c/.h`, `dm_thumb_provider.c` + `.def`, updated `dm_dragdrop.c` (removed artificial 256-item cap, async Copy/Move worker + conflict modal), `dm_drag_source.c` (`CF_HDROP` copy+move), `dm_preview_scheduler.c` (`HOT`+`WARM` multi-row queue + 0.6x WARM cadence), `dm_ui_layout.c`, `dm_db.c`, `dm_settings.c`, `dm_dialogs.c`, and `dm_main.c`.
- **Tests expanded (`tests/*.c`)**:
  - `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` compile and pass on Linux with `-std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined`.
  - `test_db_and_xcache` and `test_decoder_smoke` expanded with `video_previews` LRU, `model_thumbs` override preservation, transparent PNG alpha compositing, `dm_video_cache` checks, synthetic OBJ & GLB `.xpng` renders, and `dm_seq_export` planner checks (await Windows CI linking FFmpeg/libpng/sqlite3).
- **Remaining action on push**: trigger Windows x64 CI (`windows-build.yml`) to verify MSVC 2022 + Ninja build, 5/5 CTest pass, `DynamicMediaThumbProvider.dll` + `DynamicMedia.exe --self-check`, and manually verify Win32 desktop interactions.

---

## 2026-12-03 — Windows MSVC Compile Regression Repairs (Runs #46851503373 & #46855038698)

- **Resolved `C2039` (`native/src/dm_model_thumb.c`)**: Replaced non-existent `opts.memory_limit` with `opts.temp_allocator.memory_limit = 64u * 1024u * 1024u` and `opts.result_allocator.memory_limit = 64u * 1024u * 1024u` (independent per-allocator caps), and disabled implicit external file reads (`opts.load_external_files = false`) for safe thumbnail parsing.
- **Resolved `C4013` / `C4047` (`native/include/dm_paths.h`, `native/src/dm_paths.c`, `native/src/dm_decoder.c`)**: Exposed shared `dm_fopen_utf8()` (removing private duplicate in `dm_decoder.c`) and implemented `dm_path_extension()` with leading-dot return and edge-case safety.
- **Resolved latent `C4013` & `C4457` (`native/src/dm_seq_export.c`)**: Replaced `dm_resample_bgra_hq()` + unused buffer with `dm_resample_bgra_auto()` and renamed shadowing local `msg` to `browse_err`.
- **Audit & Testing**: Verified zero remaining undeclared `dm_*` calls across all 268 prototypes; added `dm_path_extension` and `dm_fopen_utf8` coverage in `tests/test_paths_and_formats.c`; confirmed `test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`, and `ufbx.c` / `dm_model_thumb.c` syntax pass cleanly under GCC `-std=c17 -Wall -Wextra -Werror` (`-fsanitize=address,undefined`). Windows MSVC CI run remains pending push.


## Latest native Windows build status — Run #68 (2026-12-03)

The latest Windows workflow [#68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679) passed CMake and vcpkg configuration, then failed during MSVC native C compilation. The failure was source/header drift: `DmCardPreviewState` lacked `focus_tier`; `DmMediaEntry` lacked video-cache ready/failed/path state; `DmModelThumbRecord` uses `cache_file`, not `xpng_file`; and the Explorer settings-page builder wrote through a const settings pointer. Those source issues have been corrected on `main`, along with two local variable shadow warnings. The repair has not yet been validated by a new Windows run. CTest, install, self-check and portable package steps were skipped on Run #68. See `BUILD_DIAGNOSTICS.md` for exact diagnostics and acceptance checks.


## Verified Windows CI — Run #78 (2026-12-03)

The current Windows x64 build pipeline is green for commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`: [Run #78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349). CMake/vcpkg configuration, native MSVC compile/link, all five CTest suites, install, runtime dependency verification, executable self-check, packaged docs/defaults, portable ZIP and artifact upload all passed. The repairs include synchronizing shared preview/media structs with active code, using `DmModelThumbRecord.cache_file`, removing the const settings mutation, heap-allocating the large test scheduler, correcting the LRU test's expected victim, and escaping backslashes in FFmpeg concat paths. Artifact: `Dynamic-Media-Windows-x64`. Manual desktop visual/DPI and interaction validation remains separate.

## 2026-12-16 Presenter integration update

The HTML 3D presenter was expanded using the matching Three.js r149 runtime and UMD loaders reused from dvs-studio/replay. It supports FBX, BVH, GLB/glTF, OBJ/MTL, STL, PLY, 3DS and LWO in an offline one-file bundle, including the bundled Draco decoder. Normal animation playback and clip switching leave the camera where the user placed it. Turntable camera rotation and explicit 48-sample Action Framing analysis are separate manual controls. Action Framing computes animated pose bounds and follows them smoothly; it is not itself an XCache bake.

Native Full Preview routes the newly supported formats through the HTML presenter before external fallbacks. The navigation tree mirrors Windows Known Folders (Desktop, Documents, Downloads, Pictures, Music and Videos) under a collapsible Windows Places group; pinned user bookmarks are grouped separately and can be collapsed.

Remaining follow-on: implement the planned manual Animated Preview/XCache bake dialogue and batch directory queue with safe replacement semantics, then connect completed frame captures to the gallery cache. Validate interactive GPU rendering and representative files manually in addition to CI.
