## 2026-12-14 — Standalone viewer final integration and Windows CI pass

- Kept viewport drag/drop active after the splash card disappears, allowing replacement model files to be dropped at any time.
- Isolated Edge full-preview launch in a dedicated temporary profile so `--allow-file-access-from-files` is applied even when the user's normal Edge browser is already running.
- Fixed the intermediate brace/scope and duplicate startup declaration issues in the new Edge profile launch code; Blender fallback remains reachable when Edge setup/launch is unavailable.
- Final commit [`6e51ea66c56bdfd4eae91e3e0afe784060af4269`](https://github.com/dvs-studio/dynamic-media/commit/6e51ea66c56bdfd4eae91e3e0afe784060af4269), Actions [run #142](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334): MSVC build, 6/6 CTest, install, runtime/self-check, viewer/package checks, JS syntax, portable ZIP and artifact upload all passed.
- Manual Edge/WebGL interactive testing is not represented by the CI result.

## 2026-12-14 — Replace decorative model lightbox with standalone 3D animation viewer

- Audited `resources/viewer/index.html`: it was a 2D canvas placeholder showing metadata only, not a 3D viewer.
- Embedded Three.js r128 and matching FBXLoader, BVHLoader, GLTFLoader, OrbitControls and NURBS utilities directly in the standalone HTML.
- Added local picker/drag-drop for FBX, BVH, GLB and glTF 2.0; model geometry, bones and animation clips; skeleton overlay, wireframe, orbit/pan/zoom, fit view, clip selector, paused-by-default playback, loop, speed and timeline scrub.
- Neutral texture placeholders are intentional; required Draco/Meshopt compression is not decoded, and the bundled BVH loader is single-root.
- Native Edge launch enables local file reads for FBX/BVH. Workflow validates viewer packaging, no CDN references and inline JS syntax. CI run #138 and manual desktop WebGL validation are pending.
- Commit: [`478f1fec`](https://github.com/dvs-studio/dynamic-media/commit/478f1fec10a17802a7a0f26a56bb74a887960ddd).

## 2026-12-14 — Final Windows CI repair and verified release pipeline

- **Run #135 diagnosis:** CMake configure and MSVC/Ninja build/link succeeded. One CTest case failed because `test_model_geometry` asserted the literal case-sensitive substring `Draco`, while the failure diagnostic only contained the extension token `KHR_draco_mesh_compression`.
- **Source correction:** Updated the required-compression diagnostics in `native/src/dm_model_thumb.c` to explicitly identify the “Draco extension” and “Meshopt extension”. Commit [`32fcae7663f147cceff36029db46daad88584d99`](https://github.com/dvs-studio/dynamic-media/commit/32fcae7663f147cceff36029db46daad88584d99).
- **Run #136 verification:** full MSVC x64 build/link passed; all six CTest suites passed; install, runtime DLL checks (including Assimp), packaged executable self-check, packaged docs/defaults checks, portable ZIP and artifact upload passed.
- The built-in reader still does not decode required Draco/Meshopt compressed geometry; it rejects it with actionable text and recommends the Blender renderer.
- Preserved the troubleshooting conversation in `docs/CONVERSATION_LOG.md` and synchronized `BUILD_DIAGNOSTICS.md` / `AI_HANDOVER.md`.
- Local clone attempt was blocked by DNS resolution for github.com; source and commit diff were inspected through GitHub repository APIs. No fresh local Windows build is claimed.

## 2026-12-12 — Post-Audit Native C17 Bug Fixes, Regression Tests & Doc Synchronization

- **Theme GDI Cache & Fonts (`dm_theme.c`, `dm_main.c`):** Included the existing `focus_ring`, `overlay_scrim`, and `compact_metrics` values in `compute_palette_hash()` so GDI caches rebuild reliably on palette/density edits. The subsequent MSVC audit found and removed a stale `selection_border` reference because `DmThemePalette` has no such field. Expanded `font_changed` in `host_apply_settings()` to recreate main-window fonts on preset, density, and custom font-name edits.
- **3D Model Bounds, N-gons, Explorer COM Provider & Bone Presenter (`dm_model_thumb.c`, `dm_thumb_provider.c`, `dm_bone_presenter.c`):** Transformed all 8 local AABB corners in `append_gltf_mesh_primitives()` under node matrices; added dynamic index buffer fallback in `load_ufbx_triangles()` for FBX n-gons with >44 indices; added `mdl_<hash>_r*.xpng` variant lookup to `dm_thumb_provider.c`; resolved relative `resources\viewer\index.html` fallback via `GetFullPathNameW` with drive-letter URI encoding and added `WM_DPICHANGED` + `VK_LEFT`/`VK_RIGHT` frame stepping in `dm_bone_presenter.c`.
- **Desktop Selection, Hover Audio, Live Sort & Dialogs (`dm_main.c`, `dm_dialogs.c`, `dm_audio_preview.c`):** Called `ensure_selected_model_info_loaded()` across mouse selection, Ctrl+click reveal, sort/filter, and post-open selection; added `TrackMouseEvent(TME_LEAVE)` + `WM_MOUSELEAVE` handling to stop hover audio and clear card hover state outside the window; resolved `WM_DM_PREVIEW_READY` and `WM_DM_VIDEO_BAKE_PROGRESS` entries by `file_path` when `entry_index` shifts during live sorting; guarded `WM_LBUTTONDBLCLK` over card overlay buttons; preserved focused child control ID across Settings rebuilds and added `WM_DPICHANGED` scaling in `dm_dialogs.c`; removed dead `GetMixFormat`/duplicate `IAudioClient_Initialize` retry in `dm_audio_preview.c`.
- **Regression Tests & Docs Sync (`tests/`, `docs/`):** Added custom-font / compact-metrics checks (`test_settings_and_layout.c`) and rotated/scaled glTF 8-corner AABB coverage (`test_model_geometry.c`); synchronized `docs/DEPENDENCIES.md` (`vcpkg.json` baseline/overrides, 9 packaged docs), `docs/BUILD_DIAGNOSTICS.md` (Runs #114/#115/#119), `docs/AI_HANDOVER.md`, and `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`.
- **Verification:** Pure-C17 suites (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) and non-Win32 syntax checks pass on Linux GCC `-std=c17 -Wall -Wextra -Werror -Wshadow` under both ASan/UBSan and `-O2 -DNDEBUG`. Windows MSVC x64 + Ninja + vcpkg CI (6/6 CTest, `--self-check`, portable ZIP) and manual Windows 10/11 desktop checks remain pending push.

## 2026-12-11 — WP1–WP8 Native Closeout Implementation (DWM Chrome, Settings Refresh, Geometry/Extended 3D, Skeleton & Bone Presenter)

- **WP1 & WP7 (DWM Chrome & Settings Live Repaint):** Extended `dm_theme.h/.c` with `dm_theme_compute_chrome_colors`, active/inactive border blending, caption contrast enforcement (>= 4.5:1), and `dm_theme_apply_window_chrome` (`DWMWA_USE_IMMERSIVE_DARK_MODE`, `DWMWA_CAPTION_COLOR`, `DWMWA_TEXT_COLOR`, `DWMWA_BORDER_COLOR`, graceful Windows 10 no-op). Wired across `dm_main.c` (`refresh_theme_and_fonts`, `WM_ACTIVATE`), `dm_dialogs.c` (`settings_invalidate_and_paint_tree` descendant repaint, font swap before `DeleteObject`, `0xD350` timer isolation, `WM_ACTIVATE`), `dm_splash.c`, and `dm_seq_export.c`.
- **WP2 & WP3 (Cache v2, Geometry-First 3D & Renderer Selection):** Bumped `DM_MODEL_THUMB_VERSION` to `2` in `dm_types.h` and `dm_db.h/.c` with `renderer_source`, `thumb_kind`, `action_index`, `sample_time_ms`, `diag_summary`, and `dm_db_is_model_thumb_fresh_ex()` (preserving `user_override`). Upgraded `dm_model_thumb.c` for glTF `TRIANGLE_STRIP`/`FAN`/`LINES`/`POINTS`/bounds + Draco/meshopt diagnostics, binary LE/BE + points PLY, strict `SIIGBF_THUMBNAILONLY` Windows Shell probing (`dm_shell_thumbs.c`), isolated Blender temp-job workers (`CreateSemaphoreW`), Settings `models.default_renderer` / `models.prefer_shell_thumbnail` (`dm_settings.c`, `defaults.ini`, `dm_dialogs.c`), and Inspector `[Built-in | Blender]` toggle (`dm_main.c`).
- **WP4, WP5 & WP6 (Extended Formats, Skeleton Inspection & Bone Presenter):** Added `.3ds`, `.3mf`, `.dae` (Assimp C API via `<assimp/cimport.h>` behind `DM_HAS_ASSIMP=1` in `vcpkg.json` + `CMakeLists.txt` + CI `*assimp*.dll`), `.usd`/`.usdz` (Blender worker / honest diagnostic), `.bvh` (hierarchies + FK evaluator), and 3-tier `.ma` (IFF `FOR4/TBHD` & PNG swatch -> isolated `mayapy.exe` with `executeScriptNodes=False` -> procedural approx). Created `dm_model_anim.h/.c` and `dm_bone_presenter.h/.c` + zero-network `resources/viewer/index.html`, exposing Inspector `Enable animation` opt-in (zero gallery autoplay), Clip selector, `Bake Pose` (`.xpng`), modal `Bone Presenter` (3D orbit/pan/zoom, scrubber, Play/Pause, Loop, Speed, Bake), and `Full Preview` / `Open With...`.
- **WP8 (Tests & Verification):** Expanded `test_settings_and_layout.c`, `test_paths_and_formats.c`, `test_db_and_xcache.c`, and `test_model_geometry.c`. On Linux, `test_settings_and_layout`, `test_navigation_quicklook`, `test_paths_and_formats`, and a standalone C17 `dm_model_anim` + `dm_bone_presenter` harness compiled and passed under `gcc -std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined`. Full MSVC x64 + Assimp + 6/6 CTest suites + `--self-check` + portable ZIP + manual Win32 desktop acceptance await the next GitHub push Windows CI run.

## 2026-12-11 — Follow-up regression fixes for Windows interactions

- Added `audio.preview_loop` to the persisted settings load-key list; it was previously written by settings save but omitted from load, causing the CTest regression and resetting the loop toggle on restart.
- Changed QuickLook Automatic resolution to prefer the generic QuickLook.exe host, with Bridge as a compatibility fallback. Added a non-video PSD path-handoff regression check.
- Expanded the QuickLook Space shortcut to work when focus is on a non-text child control inside Dynamic Media, while keeping Space available for text entry in address/search controls.
- Added `CMF_EXTENDEDVERBS` to the Windows Shell context-menu request so additional registered Explorer verbs can appear.
- Windows CI run 48588418722 exposed the missing audio-loop load key; source correction is committed in the follow-up and requires a fresh full Windows run.


## 2026-12-10 — Native open behaviour, Shell menu, audio Inspector, navigation and geometry fallback

- Changed gallery double-click and Enter to open through Windows' default file association; Space remains the generic QuickLook/Bridge path handoff.
- Added Windows Shell `IContextMenu` composition with a Dynamic Media submenu and an explicit Open with dialog.
- Added Inspector audio hover-delay, loop and manual Play/Stop controls. Added persisted `audio.preview_loop` setting and FFmpeg/WASAPI end-of-stream looping.
- Included the internal Quick Access home in navigation history and added a Windows Explorer Quick Access launcher.
- Added geometry-only binary/ASCII STL and ASCII PLY thumbnail parsing; the GLB/glTF, FBX and OBJ geometry paths continue to use neutral shading without requiring texture data.
- Added CTest fixtures for the new geometry formats, plus history and audio-loop setting regression checks.
- Added settings-dialog-local dynamic status refresh.
- Documented FTP as an AI Studio-owned feature and added a credential-safe cached-preview handoff contract. No FTP client or remote-streaming implementation is added to Dynamic Media.


## 2026-12-01 — Category navigation palette correction

- Category navigation rows now darken the unselected panel surface slightly and derive their subtle edge from the RGB palette value (not a Win32 BGR `COLORREF`). The selected row continues to use the accent, and both states honour the selected text-colour mode.

## 2026-12-01 — Keep compile-only verification current

- Isolated compile-only runs into their own concurrency group and made a newer compile-only commit replace an older queued/running compile-only attempt. Normal full build and pull-request concurrency remains unchanged. This prevents stale verification commits from blocking the latest source compile.

## 2026-12-01 — Compile-only dependency cache

- Added the same vcpkg binary-archive cache used by the full Windows build to the compile-only job. The job still skips CTest, install, packaging and runtime checks; it only configures and compiles/links `DynamicMedia`.

## 2026-12-01 — Compile-only finding: preserve audio elapsed telemetry

- The first compile-only run exposed one remaining reference to `elapsed` used only for the speaker-status elapsed-time display. The playback-duration break had been removed correctly, but its telemetry calculation was removed too.
- Restored the monotonic elapsed-time calculation for status reporting only. It is not compared against a duration limit and cannot stop playback. This correction is included in the latest `[compile-only]` commit for another Windows compile/link attempt.

## 2026-12-01 — Final panel-button surface consistency

- Applied the same subtly darkened, low-contrast rounded fill to gallery card overlay buttons (speaker, QuickLook and playback controls) as the main toolbar and Inspector actions. The inset outer padding remains transparent.
- The latest source snapshot is the one selected for the `[compile-only]` Windows job; the build target is `DynamicMedia` with `BUILD_TESTING=OFF`.

## 2026-12-01 — Final UI colour propagation and compile-only handoff

- Consolidated the Settings content-pane pointer handling into one `WM_LBUTTONDOWN` path, preserving both custom scrollbar interaction and Appearance preset swatch clicks.
- Corrected owner-draw handler routing for Settings child buttons, Settings footer buttons and Customize Toolbar buttons; category navigation now follows the selected text-colour mode instead of forcing an automatic foreground.
- Added a commit-message-selected Windows compile-only job. The verification commit uses `[compile-only]`, so GitHub Actions should skip CTest/package/runtime steps and compile/link only the `DynamicMedia` target with `BUILD_TESTING=OFF`.
- **Result:** waiting for the Windows compile-only workflow. Do not treat this as compiled until that job reports success.

## 2026-12-01 — Audio-to-EOF Hover Audition & Native UI Retuning\n\n- Removed the five-second audio audition limit from the FFmpeg/WASAPI audio service and its callers. Audio now plays until EOF or a hover/explicit stop; the separate five-second muted video-preview policy is unchanged.\n- Removed the audio duration preference and ignored its legacy key when loading old settings. The editable hover delay now defaults to 1500 ms (100–10000 ms). Audio is streamed from the original file; no playback cache is created.\n- Retuned settings controls to use the selected theme palette across their parent and child windows, including live text/icon colour changes. Rounded owner-drawn buttons now cover Settings, toolbar customization, the main toolbar, gallery overlays and Inspector actions.\n- Replaced the Settings content pane scrollbar with a palette-aware rounded scrollbar supporting wheel, page-click and thumb-drag interaction.\n- Added a compile-only Windows CI path selected by a `[compile-only]` commit-message tag. It configures with `BUILD_TESTING=OFF` and builds/links only `DynamicMedia`; it deliberately skips CTest, install, packaging and runtime self-check.\n- Verification result will be recorded after the compile-only GitHub Actions run completes. No Windows runtime or visual validation is claimed.\n\n
## 2026-12-01 — Full Visual Redesign (Sections 1–17), Header Alignment Audit & Linux C17 Verification
- **Visual System, Presets, Contrast & DWM Materials (`dm_theme.c/.h`, `dm_icons.c/.h`, `dm_splash.c/.h`, `resources/`)**:
  - Implemented 5 theme presets (`Graphite Studio`, `Arctic Slate`, `Carbon Cyan`, `Forest Night`, `Warm Sand`) + editable `Custom` palette (`surface_1`/`surface_2`/`surface_3`/`border`/`selection_bg`), WCAG auto text/icon contrast, 4 ClearType font profiles (`90–130%`), `DmThemeGdiCache`, documented DWM Solid/Mica/Acrylic/Tinted backdrop probing/fallback (`dwmapi`), local vector/PNG icon assets (`resources/icons/{source,16,20,24}/`), branding `.ico` (`resources/branding/`), and staged non-blocking `DmSplashState`.
- **Looping Previews, Resampler & Still Cache (`dm_preview_scheduler.c/.h`, `dm_resampler.c/.h`, `dm_still_preview.c/.h`, `dm_decoder.c`, `dm_db.c`, `dm_settings.c/.h`, `resources/defaults.ini`)**:
  - Implemented `Source` / `Loop` / `Infinite` / `Off` loop policy (infinite video repeats only the pre-decoded 5s muted segment without reopening FFmpeg), optional boundary blending, `Efficient` / `Balanced` (256px poster, 320px/15fps, 2 jobs, 96 MiB, 1280px selected still) / `High` / `Custom` profiles with pre-allocation memory reservation, true area/bilinear resampler (`resampler_ver = 2`) replacing nearest-neighbour `scale_bgra_bilinear()`, and 2-slot 32 MiB selected-still Inspector LRU caching.
- **Audio Hover Audition, OLE Bidirectional Drag/Drop & Explorer Reveal (`dm_audio_preview.c/.h`, `dm_dragdrop.c/.h`, `dm_drag_source.c/.h`, `dm_shell_actions.c/.h`, `dm_gallery_input.c/.h`, `dm_dialogs.c`, `dm_main.c`)**:
  - Added FFmpeg+WASAPI hover/click audition (`DM_MEDIA_AUDIO` only: 300 ms dwell, 5s cap, 30% volume, 100 ms fade) preserving muted video playback and waveform/VU focus animation.
  - Added inbound OLE `IDropTarget` (`Tree`/`Bookmarks`/`Gallery`/`Inspector`), outbound OLE `DoDragDrop` (`CF_HDROP` copy-only), and shared `explorer.exe /select` helper triggered via configurable `Ctrl+click` or right-click `Show in File Explorer`.
- **Win32 Header/API Alignment & Verification**:
  - Resolved header/call/field drift across `dm_types.h` (`DM_SPEAKER_LOADING`, `DM_SPEAKER_ERROR`), `dm_splash.c`, `dm_dialogs.c`, and `dm_main.c` (`194` `dm_*` prototypes, all struct members, and enum constants verified with zero mismatches via static audit).
  - Pure-C17 test executables (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) compiled cleanly with `gcc -std=c17 -Wall -Wextra -Werror` under both `-O2 -DNDEBUG` and `-g -O1 -fsanitize=address,undefined` and passed.
  - Validated `vcpkg.json`, 78-key `resources/defaults.ini`, and `resources/dynamic_media.rc` asset paths, plus React/Vite web console build & lint.
  - **Status:** Implemented and pure-C17 unit-tested on Linux; full Windows MSVC x64 + Ninja compilation, all 5 CTest suites (`test_db_and_xcache`, `test_decoder_smoke`), `--self-check`, packaging, and manual Win32 desktop verification await the next GitHub push.

## 2026-11-30 (post-#32) — P0/P1/P2 backlog completion: stills, audio waveform/VU, folder-local hidden .Xcache, Browse/DJV/Everything & expanded CTest
- **Decoder hardening (`native/src/dm_decoder.c/.h`, `dm_paths.c/.h`, `dm_types.h`)**:
  - Implemented `dm_decoder_diagnose_ffmpeg` and updated `decode_apng_or_png` so animated APNG gallery requests fail fast instead of faking a 1-frame poster when FFmpeg animation decode fails.
  - Hardened `decode_gif_file` bounds (`gif_image_count` cached before `DGifCloseFile()`, empty/zero-dim validation).
  - Added still-image support for `DM_MEDIA_JPEG` (`.jpg/.jpeg`), `DM_MEDIA_BMP` (`.bmp`), and `DM_MEDIA_TIFF` (`.tif/.tiff`) via FFmpeg (including `YUVJ*` pixel formats and `duration_ms = 0`).
  - Added `DM_MEDIA_AUDIO` (`.mp3,.wav,.flac,.ogg,.opus,.aac,.m4a,.wma,.aiff,.aif`) and non-baked 48-bin FFmpeg PCM sampler `dm_decode_audio_waveform` using `swr_alloc_set_opts2` + `AVChannelLayout`.
- **Folder-local hidden `.Xcache` (`native/src/dm_db.c/.h`, `dm_paths.c/.h`, `dm_ui_layout.c/.h`, `dm_main.c`)**:
  - Added `thumb_max_dim` column/migration and `dm_db_is_thumbnail_fresh`, plus `dm_resolve_folder_xcache_root` / `dm_mark_dir_hidden` (`FILE_ATTRIBUTE_HIDDEN`) opening writable media folder `.Xcache\xcache.db` with automatic fallback to app-level `.xcache` for non-writable/portable paths.
  - Added `dm_main.c` pre-hydration (skips re-baking unchanged folders), worker-thread DB handle isolation inside `thumb_worker_proc`, unconditional `.Xcache` filtering from tree/gallery, and non-overlapping `show_prep_banner` (`38px` `cards_top_offset`) displaying `Preparing folder .Xcache: X / Y [Cancel]` where clicking Cancel returns immediately to previous folder/Home without terminating already-started jobs.
- **Audio VU rendering & optional integrations (`dm_integrations.c/.h`, `dm_settings.c/.h`, `dm_dialogs.c`, `dm_main.c`, `resources/defaults.ini`)**:
  - Rendered lightweight 48-bin waveforms + hover/selected animated stereo L/R VU meters (`vu_phase` dirty-rect updates) and `MUTED` badge in gallery & Inspector without writing `.dmthumb` audio files.
  - Added toolbar commands `115..117` (`browse_location`, `djv`, `everything`), gallery right-click context menu, Inspector footer actions, Settings `QuickLook & Tools` (`djv_exe_path`, `everything_exe_path`), and `dm_djv_detect_image_sequence` confirmation prompt.
- **CTest, web console & docs (`tests/*.c`, `CMakeLists.txt`, `src/App.tsx`, `docs/*.md`, `AGENTS.md`)**:
  - Expanded all 5 CTest suites (`JPEG/BMP/TIFF/audio/.Xcache/malformed UNC`, DJV sequence & Everything/Browse CLI, `QuickLook & Tools` settings, `thumb_max_dim` + folder-local `.Xcache` purge isolation, embedded JPEG/BMP/raw-RGB24 TIFF + 16kHz PCM WAV waveform fixtures).
  - Updated `src/App.tsx` and documentation to reflect Run #32 green baseline (`457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`) and post-#32 completion.
- **Verification**:
  - Pure-C17 suites (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) compiled and passed on Linux under `gcc -std=c17 -Wall -Wextra -Werror` with both `-O2 -DNDEBUG` and `-g -O1 -fsanitize=address,undefined`.
  - Validated `vcpkg.json` and 54-key `resources/defaults.ini` schema via Python.
  - **Status:** Post-#32 additions are implemented and pure-C17 unit-tested on Linux; full MSVC x64 + Ninja compilation, all 5 CTest executables (`test_db_and_xcache`, `test_decoder_smoke`), `--self-check`, packaging, and manual Windows desktop checks remain pending the next GitHub push CI run.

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

### Remaining product validation

This run proves the Windows CI build/test/package path, not visual correctness on every Windows version, DPI scale or display. Manually verify Win32 navigation, resizing, toolbar overflow/customization, Settings persistence, animated preview timing, stale-worker rejection, QuickLook handoff and shutdown during background work. Audio waveform/VU, broader still-image format coverage, optional DJV/Everything/Browse Location integrations, and the folder-local hidden `.Xcache` requirement remain separate backlog items. Any later source/dependency/workflow change requires a new successful Windows run.


## 2026-11-29 — Run #25 repeats Windows CTest failures; repair queue audited
- Inspected Windows Actions Run [#25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650), commit `cb6625f94c38606130cce1d48e642b959da976ce`, job `141391697899`, and the complete job log.
- Confirmed MSVC/Ninja CMake configuration and native compilation/linking passed for the executable/core and all five CTest targets.
- CTest passed 2/5 and failed 3/5: unconditional POSIX absolute path assertion at `tests/test_paths_and_formats.c:170`; POSIX breadcrumb expectation at `tests/test_navigation_quicklook.c:95`; APNG gallery result not animated at `tests/test_decoder_smoke.c:289`.
- Compared Run #17's source commit to Run #25: the eight intervening commits modified Markdown documentation only. Run #25 repeats the same source/test failures; no source repair occurred between these runs.
- Confirmed source-level GIF use-after-free in `native/src/dm_decoder.c`: `gif->ImageCount` is read after `DGifCloseFile()`. Recommended caching metadata and computing `is_animated` before close, plus malformed-input cleanup tests.
- Classified Run #1 as the already-corrected Visual Studio generator-discovery failure; Runs #2–#13 and #18–#24 as concurrency cancellations; Runs #14–#16 as successful earlier revisions.
- Updated `AGENTS.md`, `docs/AI_HANDOVER.md`, `docs/BUILD_DIAGNOSTICS.md`, `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`, and `docs/BUILD_AND_RELEASE.md` with the exact findings, source-grounded fix recommendations, repair order and current CI truth.
- No C source, test, CMake, vcpkg manifest or workflow changes were made. No fixes are claimed as implemented.
- **Status:** native Windows compilation/link verified; CTest 2/5; install, runtime self-check, ZIP and artifact upload not verified.
 
## 2026-11-29 — Windows Run #17 compiled successfully; CTest exposed 3 failures
- Audited commit [`05bd6080036ba9018039c33f998a6e7cb7a39f1b`](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b) and Windows Actions [Run #17](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321).
- MSVC/Ninja compiled and linked `DynamicMedia.exe`, the native core/shared target and all five test executables.
- CTest result: **2/5 passed**. `test_settings_and_layout` and `test_db_and_xcache` passed. `test_paths_and_formats` and `test_navigation_quicklook` failed on POSIX-style path/breadcrumb assumptions in a Windows test run. `test_decoder_smoke` failed because the multi-frame APNG fixture was not decoded/reported as animated.
- Packaging and artifact upload were skipped after CTest failure. This run proves Windows compilation/linking, not release readiness.
- Source audit also found a GIF use-after-free: `dm_decoder.c` reads `gif->ImageCount` after `DGifCloseFile()`. Fix this before relying on GIF preview stability.
- Recorded missing audio waveform/VU visualization, JPEG/common still-image recognition, DJV, Everything Search, Browse Location, and the mismatch between current application-level cache placement and the requested folder-local hidden `.Xcache`.
- Added `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` as the current authoritative feature matrix, diagnosis and prioritized handoff.
- **Status:** source compiles on Windows; three test suites fail; no package/artifact verification. No source fixes were made in this audit.

# AI Changelog — Dynamic Media

## 2026-11-29 — Desktop redesign, Settings/Toolbar UI, APNG & 5s preview scheduler, QuickLook, expanded CTest & CI checks
- **Core modules (`native/include/` + `native/src/`)**:
  - `dm_types.h`: Added `DM_MEDIA_APNG`, `DM_MEDIA_FOLDER`, `DmSortKey`, `DmTileSize`, `DmRect`, `DmFrame.pts_ms`, `DmDecodedMedia.{loop_count, is_animated, has_audio_stream}`, `DmCardPreviewState`, `DmMediaEntry.{thumb_failed, preview}`, and 5s/15fps/320px/4-job/128MB gallery bounds.
  - `dm_paths.h` / `dm_paths.c`: Expanded `dm_is_video_candidate_ext` to 29 video candidate extensions (`mp4, m4v, mov, mkv, webm, avi, mpg, mpeg, mpe, mpv, m2v, ts, mts, m2ts, m2t, 3gp, 3g2, flv, f4v, wmv, asf, ogv, vob, mxf, divx, rm, rmvb, nut, y4m`), added `dm_probe_png_is_apng` (`acTL` `num_frames > 1` before `IDAT`), `dm_is_animatable_kind`, `dm_path_parent`, `dm_path_is_absolute`, `dm_str_contains_ci`, and `dm_resolve_defaults_ini_path`.
  - `dm_settings.h` / `dm_settings.c` + `resources/defaults.ini`: Implemented 3-tier settings precedence (built-in -> `resources/defaults.ini` -> SQLite `app_settings`), forced `gallery_preview_seconds=5` and `gallery_preview_muted=1`, command registry (`101..114, 199`), CSV toolbar serialization/validation, and category/all resets that preserve bookmarks and thumbnails.
  - `dm_decoder.h` / `dm_decoder.c`: Added `dm_probe_video_file`, `dm_decode_gallery_preview`, timestamp-driven silent FFmpeg decoding (using `AVRational ms_tb = { 1, 1000 }`), FFmpeg `apng` animated PNG decoding with still PNG `libpng` fallback, WebP/GIF loop and PTS timing, and `dm_decoder_format_versions`.
  - `dm_navigation.h` / `dm_navigation.c`: Added bounded `DmNavHistory`, drive/UNC/POSIX breadcrumb splitting, folder-first sorting, filtering, and path lookup.
  - `dm_quicklook.h` / `dm_quicklook.c`: Added `CommandLineToArgvW`-safe argument quoting, Auto -> `Bridge.exe` / `QuickLook.exe` resolution, absolute-path enforcement, auto-detection, and throttled `CreateProcessW` Spacebar invocation.
  - `dm_preview_scheduler.h` / `dm_preview_scheduler.c`: Implemented bounded job queue (4 jobs, 128 MB budget), selection-priority pop, 3-token stale worker rejection, and `dm_scheduler_step_card_playback` (videos hold final frame and never loop; fixed final-frame timing bug so last frame of a 5s preview renders its full duration before stopping at 5000ms).
  - `dm_ui_layout.h` / `dm_ui_layout.c`: Implemented unified DPI-aware geometry solver for title/command/location bars, toolbar overflow, collapsible/resizable nav & inspector panes, responsive gallery cards + `cards_top_offset`, status bar, and hit-testing.
  - `dm_dialogs.h` / `dm_dialogs.c`: Implemented native dark Win32 Settings window (11 categories) and drag-reorderable Customize Toolbar dialog (`GetOpenFileNameW` via `comdlg32`).
  - `dm_main.c`: Switched to double-buffered `WM_PAINT` + `WM_ERASEBKGND=1` with dirty-rect invalidation, handled `WM_SIZE` / `WM_DPICHANGED` / `WM_ACTIVATE` / `WM_SYSKEYDOWN` / `WM_KEYDOWN` (`Space`, `Alt+Left/Right/Up/Home`, `Ctrl+L`, `Ctrl+F`, `F5`, `Ctrl+,`), added folder tree + clickable breadcrumbs + editable address/search boxes + gallery folders + independent 5s silent previews.
- **CMake, CTest & Workflow (`CMakeLists.txt`, `tests/*.c`, `.github/workflows/windows-build.yml`)**:
  - Linked `comdlg32` to `dm_core`, registered `test_navigation_quicklook` and `test_settings_and_layout` alongside expanded `test_paths_and_formats`, `test_db_and_xcache`, and `test_decoder_smoke` (including synthetic stored-deflate APNG + `giflib` animated GIF89a fixtures).
  - Installed all 7 required docs under `package/docs/` and added the narrow `Verify packaged docs and gallery preview defaults` step in `.github/workflows/windows-build.yml` asserting `gallery_preview_seconds=5` and `gallery_preview_muted=1`.
- **Verification**:
  - Local Linux `gcc -std=c17 -Wall -Wextra -Werror`: `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` compiled and passed.
  - Python `json` / `configparser` validated `vcpkg.json` and `resources/defaults.ini`.
  - **Status:** Implemented locally and pure-C17 tests passed on Linux; Windows Win32/FFmpeg/SQLite compilation, `test_db_and_xcache`, `test_decoder_smoke`, `--self-check`, and ZIP packaging remain unverified until a fresh Windows GitHub Actions run completes.

## 2026-11-29 — Source-audited desktop redesign and Google AI Studio handoff specification
- Audited the native C17/Win32 source after reading AGENTS.md and the existing docs/*.md files.
- Recorded verified implementation gaps in docs/DESKTOP_REDESIGN_IMPLEMENTATION.md: full-window invalidation during preview animation, unbuffered direct painting, static gallery thumbnails with one inspector preview, one-level media-only directory enumeration, hard-coded toolbar geometry, missing Spacebar/resize handlers, stale preview-worker risk, restricted video extension recognition, still-only PNG decoding, and unused native settings persistence helpers.
- Added docs/SETTINGS_MENU_SPEC.md with the complete target native Settings menu, toolbar customization, QuickLook configuration, gallery preferences and SQLite persistence/default precedence.
- Added docs/WORKFLOW_UPDATE_REQUEST.md with a narrow additive CI/package request that preserves the existing MSVC + Ninja + vcpkg workflow and does not require QuickLook on CI.
- Updated AGENTS.md, docs/AI_HANDOVER.md, docs/GUI_RETOUCHING.md, docs/DEPENDENCIES.md and docs/BUILD_AND_RELEASE.md to guide Google AI Studio.
- **Status:** Documentation-only handoff. No native source or workflow YAML changed. No feature repair, build or CI verification is claimed.

## 2026-11-29 — Ninja RC flag guard, Release-safe CTest assertions, shutdown drain, & GUI retouching doc
- Fixed `CMakeLists.txt` `target_compile_options` to use `$<$<COMPILE_LANGUAGE:C>:...>` so Ninja + MSVC does not pass C compiler flags (`/W4 /utf-8 /std:c17`) to `rc.exe` when compiling `resources/dynamic_media.rc`.
- Replaced `assert()` in `tests/test_paths_and_formats.c`, `tests/test_db_and_xcache.c`, and `tests/test_decoder_smoke.c` with a Release-safe `DM_CHECK()` macro so CTest assertions execute under `-DCMAKE_BUILD_TYPE=Release` (`-DNDEBUG`).
- Normalized double-backslash PowerShell paths in `.github/workflows/windows-build.yml` and updated `src/App.tsx` pipeline stage descriptions to match Ninja + MSVC.
- Added `active_workers` tracking and graceful shutdown drain in `native/src/dm_main.c` prior to closing SQLite `xcache.db`, plus explicit `#include <wchar.h>`.
- Created `docs/GUI_RETOUCHING.md` and linked it from `AGENTS.md` and `docs/AI_HANDOVER.md` with full Win32 C17 UI tokens, layout geometry, control IDs, hit-testing contracts, and retouching recommendations.
- **Status:** Implemented locally and verified with Linux `gcc -std=c17` + `npm run build`/`lint`; awaiting Windows GitHub Actions run for CI verification.

## 2026-11-29 — Windows CI generator correction committed
- Chose the smallest repair supported by the first Actions log: retain MSVC x64 and switch the CMake generator from Visual Studio 17 2022 to Ninja.
- Updated `.github/workflows/windows-build.yml` in commit [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d).
- The workflow now verifies Ninja availability, removes the old build directory before configuration, sets the single-config Release build type, and uses Ninja-compatible build and CTest commands.
- Preserved the vcpkg manifest/baseline, x64-windows triplet, MSVC environment, C17-only project configuration, dependencies, test targets, install checks, runtime self-check, ZIP packaging, and artifact upload.
- Updated `AGENTS.md`, `docs/BUILD_DIAGNOSTICS.md`, `docs/BUILD_AND_RELEASE.md`, `docs/AI_HANDOVER.md`, and `docs/DEPENDENCIES.md` to make the decision and status clear to future agents.
- **Status:** workflow and documentation changes committed. A fresh Windows Actions run is still required; do not claim compilation, tests, installation, runtime validation, or artifact upload passed until logs confirm them.

## 2026-11-29 — Windows CI generator diagnosis
- Inspected the first Windows x64 GitHub Actions run and its full job log.
- Confirmed MSVC setup and `cl.exe` availability, CMake/Ninja setup, vcpkg setup, and successful installation of all declared dependencies.
- Diagnosed the failure as CMake being unable to discover a Visual Studio instance for the explicitly requested Visual Studio 17 2022 generator.
- Recorded the Ninja-generator correction and clean-build-directory requirement.
- **Status:** diagnosis is supported by the original log. See the entry above for the implemented workflow correction and outstanding CI verification.

## 2026-11-28 — Initial C17 Engine, Live Watcher, .xcache DB, & Windows CI/CD
- **Architecture**: Built native Win32 C17 application (native/src/dm_main.c + dm_core static library) enforcing strict ISO C17 with zero C++ fallback.
- **Media Decoders**: Integrated FFmpeg (avformat, avcodec, swscale), libwebp (WebPAnimDecoder via webpdemux), giflib (full GCE disposal/transparency compositing), and libpng (native/src/dm_decoder.c).
- **Low-Lag Live In-Place Reload**: Added overlapped ReadDirectoryChangesW directory watcher (native/src/dm_watcher.c) that invalidates changed .xcache entries and refreshes thumbnails/preview frames automatically.
- **SQLite .xcache & Bookmarks Homepage**: Implemented native/src/dm_db.c managing bookmarks, thumbnails, and app_settings tables in xcache.db, plus atomic dm_db_clear_all_thumbnails disk purge and VACUUM.
- **Windows Explorer Context Menu**: Implemented user-scoped HKCU shell verb registration (native/src/dm_shell.c) and --bookmark WM_COPYDATA IPC.
- **Build, Tests, & CI/CD**: Created vcpkg.json, root CMakeLists.txt, resources, three CTest suites in tests/, .github/workflows/windows-build.yml, AGENTS.md, and docs/*.
- **Companion Web Console**: Built interactive GitHub Export & CI/CD dashboard in src/App.tsx for previewing repository setup and architecture in AI Studio.


## 2026-11-30 — Native desktop visual redesign and continuous preview specification

- Audited the native desktop architecture and playback/theme/settings integration points at main commit ae6c40f9863b5aa06832a636e502c32e60ba1242.
- Added docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md covering infinite live preview loops, source-aware loop policy, five colour themes, editable palettes, automatic text contrast, typography, icon specifications, workspace hierarchy, startup preloader, modular C17 integration and acceptance tests.
- Confirmed video scheduler currently stops at the five-second muted preview segment; animated GIF/WebP/APNG uses a boolean loop setting and embedded loop metadata. Infinite video repeat is not implemented.
- Confirmed Appearance lacks a full palette editor, text contrast mode and font settings; native Settings uses fixed GDI brushes/text colours.
- No application source code, assets or workflow were changed. All new redesign features remain specified, not implemented or visually verified.


## 2026-11-30 — Drag/drop, audio hover, PNG quality, memory presets and material surfaces specification

- Extended `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` with a source-grounded drag/drop contract, audio-only hover playback, PNG resampling diagnosis and high-resolution selected still preview, quality/memory profiles, Mica/Acrylic surface settings, statistics/telemetry, font combination profiles, asset locations and C17 module integration points.
- Confirmed `scale_bgra_bilinear()` currently samples one source pixel per destination coordinate (nearest-neighbour), despite its name. Static PNG and poster APNG use this function. The default 256 px poster may also be enlarged in the inspector; the high-resolution selected-still path is specified.
- Confirmed audio files currently have waveform/VU display but no audio output service. Specified a dedicated FFmpeg/libswresample + WASAPI streaming path while preserving the existing visual focus animation and keeping video muted.
- Added recommended Balanced default: 256 px poster, 320 px preview, 15 fps, 2 workers and 96 MiB preview budget; clarified separate Efficient/High/Custom profiles and pre-allocation memory reservation.
- Added documented DWM material and OLE drag/drop references. No application source, generated icon/branding assets or build workflow changed; these features remain specified, not implemented.


## 2026-11-30 — Run #35 Windows decoder smoke failure recorded

- Recorded Run #35: CMake configuration and native build/link passed; CTest passed 4/5; `test_decoder_smoke` terminated with `0xc0000374` (`STATUS_HEAP_CORRUPTION`). Install, self-check and packaging were skipped; diagnostic artifact uploaded.
- Compared with Run #34: the intervening commit was documentation-only, so no application-source change explains the failure. Classified as unresolved intermittent/environment-sensitive heap failure pending reproduction and decoder ownership audit.


## 2026-11-30 — Run #36 Windows retest result recorded

- Run #36 passed MSVC/Ninja build, all 5/5 CTest suites including `test_decoder_smoke`, install, packaged runtime self-check, portable ZIP and artifact uploads.
- The Run #35 `0xc0000374` decoder smoke heap-corruption failure did not reproduce on the same application-source tree. Recorded as a successful retest, not a proven root-cause fix.


## 2026-11-30 — Outbound drag-and-drop and Explorer reveal specification

- Added Sections 16–17 to the visual redesign specification.
- Specified dragging original file locations from the gallery into compatible external Windows applications using OLE DoDragDrop, IDataObject and Unicode CF_HDROP; multi-file support, copy semantics, drag imagery, cancellation, COM lifetime and tests are included.
- Specified Ctrl+click and right-click Show in File Explorer, with one shared Shell helper, correct file selection/folder opening, configurable Ctrl+click semantics and original-path-only guarantees.
- Updated AGENTS.md, GUI_RETOUCHING.md and AI_HANDOVER.md so implementation agents treat both interactions as requirements, not optional polish.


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


## 2026-12-01 — Consolidated focus playback, audio hover, video bake controls and theme refresh requirements

- Re-audited dm_main.c, dm_preview_scheduler.c, dm_audio_preview.c, dm_settings.c/.h and current UI/settings documentation.
- Confirmed viewport-only preview membership, a 1–4 decode-worker clamp, memory-budgeted full-frame reservations, and no one-row-ahead WARM region. The worker clamp is not itself an active-card limit; the memory-retention model is an additional blocker for many simultaneously active cards.
- Specified HOT = every visible eligible animated card and WARM = one complete row below the viewport. No fixed four-card active-preview ceiling; bounded shared workers, compressed preview cache, small frame rings, fair scheduling and adaptive quality are required.
- Specified independent video.cache_fps (1–30; Balanced default 8) and video.cache_max_dim_px (128–1920; Balanced default 240 px max long edge), with named presets plus always-editable numeric controls. Existing live preview FPS/dimension and poster pixels remain independent.
- Corrected the current audio source facts: one FFmpeg/WASAPI stream, EOF-based playback, current 1500 ms default hover dwell. The requested responsive target is 300 ms default, configurable 100–2000 ms, 30% gain and 100 ms fade; video remains muted.
- Identified main-HWND-only invalidation in WM_THEMECHANGED / WM_SYSCOLORCHANGE as a strong lead for the theme repaint delay. Specified palette generation, child-dialog notification and immediate all-child redraw without relying on pointer movement.
- Documentation-only change. No native implementation, cache encoder, settings UI or regression tests are claimed as completed. See FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md.

## 2026-12-02 — Focus Playback, Compressed Video Cache, OLE Transfer, 3D Thumbnails, Sequence Export & README

- **Header & Core Alignment**: Restored `DM_MEDIA_MODEL`, `DM_MEDIA_OTHER`, `DmThumbSource`, `DmFocusTier`, `deferred`, `warm_tick_acc_ms`, and entry thumbnail metadata fields in `native/include/dm_types.h` plus `dm_composite_bgra_over_rgb`/`dm_composite_bgra_over_checkerboard` in `native/include/dm_resampler.h`; verified strict `-std=c17 -Wall -Wextra -Werror -fsyntax-only` across all 16 non-Win32/media modules and `third_party/ufbx/ufbx.c`.
- **Focus Tiers, Theme Refresh & Responsive Audio**: Implemented `HOT` viewport + one `WARM` row tiered scheduling (`dm_ui_card_focus_tier`, unlimited HOT+WARM queue with adaptive load scaling and `0.6x` WARM cadence in `dm_preview_scheduler.c`), immediate `apply_theme_refresh_transaction()` redraw across main and child dialogs, and `audio.hover_delay_ms = 300` ms default with one-time `settings.audio_delay_v2` `1500 -> 300` migration (`dm_settings.c`).
- **Whole-Folder Video Cache & Alpha-Clean Stills**: Implemented off-UI background compressed `.mkv` preview baking in `.Xcache/video-previews` with `video.cache_preset` / `video.cache_fps` / `video.cache_max_dim_px`, `video_previews` SQLite table + LRU eviction (`dm_video_cache.c`, `dm_db.c`), and backdrop alpha compositing for transparent PNGs (`dm_resampler.c`, `dm_main.c`).
- **Other Files & Real OLE File Transfer**: Implemented `DM_MEDIA_OTHER` classification (`dm_paths.c`), Windows Shell thumbnail/icon fallback (`dm_shell_thumbs.c`), removed the 256-item drop limit (`DM_SAFE_MAX_DROP_ITEMS = 65535`), added async `Copy`/`Move` (`Shift`) Explorer drops with conflict prompts and self-drop/`.Xcache` protection (`dm_dragdrop.c`), and outbound `Copy | Move` `CF_HDROP` drag (`dm_drag_source.c`).
- **3D Model Thumbnails, COM Provider & Sequence Export**: Added CPU 3D rasterizer (`dm_model_thumb.c` using vendored `cgltf` + `ufbx`), `.xpng` atomic IO, `model_thumbs` SQLite table preserving `user_override`, optional `DynamicMediaThumbProvider.dll` (`dm_thumb_provider.c` + `.def`), and FFmpeg image-sequence export (`dm_seq_export.c`) with natural sorting, gap/mixed-size inspection, Simplified/Manual dialogs, non-blocking progress/cancel window, and `.Xcache/jobs` atomic verification.
- **Build, Tests & README**: Updated `CMakeLists.txt` and `.github/workflows/windows-build.yml`, expanded all 5 test executables under `tests/`, verified pure-C17 suites (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) passing under GCC C17 ASan/UBSan on Linux, updated docs, and created root `README.md`. Windows MSVC x64 CI run and interactive desktop checks remain pending push.


## 2026-12-02 — Windows CI compile investigation

- Investigated failed Windows runs [#46851503373](https://github.com/dvs-studio/dynamic-media/actions/runs/46851503373) and [#46855038698](https://github.com/dvs-studio/dynamic-media/actions/runs/46855038698).
- Recorded the earlier header/type visibility failures and the later active MSVC failure in `dm_model_thumb.c`: invalid top-level `ufbx_load_opts.memory_limit` access (the correct fields are nested under `temp_allocator` / `result_allocator`), missing UTF-8 file helper declaration, and missing path-extension API.
- Follow-up source inspection against the pinned ufbx header and official reference corrected the allocator recommendation: use the nested allocator limits, not a top-level field and not removal of memory limits.
- Identified a further latent resampler mismatch in `dm_seq_export.c`: caller uses undeclared `dm_resample_bgra_hq` while the actual public API is `dm_resample_bgra_auto` with a different signature and return ownership.
- Added source-level repair order, Windows path/API tests, ufbx external-file safety guidance and full CI release gates to `docs/BUILD_DIAGNOSTICS.md` and `AGENTS.md`.
- **Documentation only:** no C source or CMake/workflow changes are claimed; latest Windows build remains failed pending implementation and a fresh successful CI run.

## 2026-12-03 — Windows MSVC Compile Regression Fixes (`C2039` / `C4013` / `C4457`)

- **Fixed `ufbx_load_opts` allocator limits & external file safety (`native/src/dm_model_thumb.c`)**: Replaced unsupported `opts.memory_limit` with `opts.temp_allocator.memory_limit = 64u * 1024u * 1024u` and `opts.result_allocator.memory_limit = 64u * 1024u * 1024u`, and set `opts.load_external_files = false`.
- **Exposed shared `dm_fopen_utf8` & implemented `dm_path_extension` (`native/include/dm_paths.h`, `native/src/dm_paths.c`, `native/src/dm_decoder.c`)**: Added `<stdio.h>` and public prototypes in `dm_paths.h`, exported `dm_fopen_utf8()`, removed duplicate static `dm_fopen_utf8()` in `dm_decoder.c`, and implemented `dm_path_extension()` ignoring parent directory dots, dotfiles, trailing dots, and trailing slashes.
- **Fixed resampler API & variable shadowing (`native/src/dm_seq_export.c`)**: Switched `render_frame_to_canvas_bgra()` from undeclared `dm_resample_bgra_hq()` + unused buffer allocation to `dm_resample_bgra_auto()` and renamed shadowing local `msg` to `browse_err`.
- **Tests & Audit (`tests/test_paths_and_formats.c`, docs)**: Added unit coverage for `dm_path_extension` and `dm_fopen_utf8`, verified zero undeclared `dm_*` calls across all 268 prototypes, verified Linux GCC `-std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined` across pure-C17 modules + 3 standalone CTest suites + `ufbx.c`/`dm_model_thumb.c` syntax checks, and updated diagnostics/handover docs (`BUILD_DIAGNOSTICS.md`, `AGENTS.md`, `AI_HANDOVER.md`, `IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`). Windows MSVC CI remains pending push.


## 2026-12-03 — Run #68 MSVC compile diagnosis and source repair

Investigated the latest Windows x64 workflow [Run #68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679), commit `88ba12bd7fb47e1606369804f2d12eec22854ebf`, job `144225661486`. MSVC/CMake/Ninja/vcpkg configuration passed; native C compilation failed. Corrected the shared media structures to match active UI/cache code (`DmCardPreviewState.focus_tier`; per-entry video-cache status and path), corrected `DmModelThumbRecord` access to its declared `cache_file` member, and removed a write through a const `DmSettings` pointer in the read-only Explorer settings-page builder. Renamed two shadowing local message buffers. This is a source repair awaiting a fresh Windows Actions result; CTest/install/runtime/package checks were skipped in Run #68. See `BUILD_DIAGNOSTICS.md`.


## 2026-12-03 — Run #78 Windows build and release pipeline verified

Run [#78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349), commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`, passed CMake/vcpkg configuration, MSVC native compile/link, all five CTest suites, install, runtime dependency verification, `DynamicMedia.exe --self-check`, packaged docs/defaults verification, portable ZIP creation, and artifact upload. Follow-up source/test repairs: added missing preview focus-tier and video-cache fields to shared structs; changed model thumbnail path lookup to `cache_file`; removed the const settings-page mutation; heap-allocated the large scheduler in the test; corrected LRU test expectations after lookup updates access time; and escaped backslashes in FFmpeg concat paths. Uploaded artifact `Dynamic-Media-Windows-x64` (10,741,193 bytes) and diagnostics `dynamic-media-ci-diagnostics-78` (7,706 bytes). Manual Windows UI/DPI/interaction acceptance remains outstanding.


## 2026-12-11 — AI Studio handoff: window theme, model preview and Settings repaint

- Added [AI Studio Theme, Model Preview & Settings Refresh Handoff](AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md) after source-auditing `dm_theme.c`, `dm_model_thumb.c`, and `dm_dialogs.c`.
- Documented missing Windows 11 DWM caption/border/text palette binding and the Windows 10 custom-frame limitation.
- Identified the Settings timer as present (1500 ms) but insufficient: it invalidates the content pane without explicitly forcing every affected child control to repaint.
- Documented geometry-first 3D preview gaps: current glTF path only accepts TRIANGLES; compression extensions need decoders; missing textures must not block geometry; non-triangle mesh shape fallback and better diagnostics are required.
- Added AI Studio coding order, regression corpus, acceptance checks and implementation-status boundaries. No native source changes are claimed in this documentation-only handoff.


## 2026-12-11 — AI Studio handoff clarified: Windows shell theme options

- Expanded `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md` with a Windows shell decision matrix: Windows 11 DWM caption/border/text palette binding (preferred), a fully custom non-client frame for exact Windows 10 matching (higher risk), or an explicitly documented native-frame fallback.
- Added implementation notes for COLORREF conversion, applying the palette to every top-level Dynamic Media HWND, activation-state border refresh, HRESULT fallback, and preserving native caption controls/accessibility.
- Added the three-task implementation contract to `AGENTS.md` and surfaced it at the top of `docs/AI_HANDOVER.md`. This remains documentation/handoff only; no native source fix is claimed.


## 2026-12-11 — 3D thumbnail baking clarified

- Clarified that model thumbnails are to be baked in the background during folder preparation with bounded concurrent workers, persisted in `.Xcache/model-thumbs` as `.xpng`, and reused on later visits; this is not an on-demand 3D viewer task.
- Defined the normal-render-then-geometry-fallback order, with wire/point/bounds fallback when triangle construction fails but positions remain readable.
- Audited current direct parser dispatch: GLB, glTF, FBX, OBJ, binary/ASCII STL, and ASCII PLY. Binary PLY and other listed CAD/scene formats are not direct-native support today. Optional configured Blender import fallback covers GLB/glTF/FBX/OBJ only.
- Explicitly recorded that the current native renderer itself is geometry-only (not full textured/PBR), while Blender is optional and disabled unless configured. This is a source-status distinction, not a claim that full appearance rendering is already available.


## 2026-12-11 — Expanded 3D format and bone-animation research handoff

- Added [AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md](AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md) with source-audited current support and format-specific recommendations for 3DS, 3MF, DAE, USD, USDZ and BVH.
- Recommended Assimp's C API as a possible strict-C17 adapter for static 3DS/3MF/DAE geometry; keep USD/USDZ on an optional Blender path initially because Assimp's USD importer is experimental and Blender 5 removed the core COLLADA importer.
- Specified an Inspector Built-in/Blender renderer toggle, with Windows Shell thumbnail retrieval treated as an independent optional installed-provider path.
- Defined separate static mesh/rest-skeleton thumbnails, explicit animation enablement, action selection, simple Bone Presenter, and an optional Three.js/WebView2 fullscreen FBX/BVH preview. GLB full preview remains Open With.
- **Documentation/research only:** no parser, dependency, native UI, animation playback or viewer implementation is claimed; no CI was run for this docs-only update.


## 2026-12-11 — Final Dynamic Media AI Studio execution plan consolidated

- Added [AI_STUDIO_FINAL_EXECUTION_PLAN.md](AI_STUDIO_FINAL_EXECUTION_PLAN.md) as the authoritative ordered coding and release contract, consolidating the Windows theme, geometry thumbnail, Settings repaint and advanced-format/animation handoffs.
- Defined work packages WP0–WP8: baseline/fixtures; DWM theme; geometry-first thumbnail bake; Built-in | Blender and Windows Shell source; Assimp/Blender format expansion; skeleton/action metadata; Bone Presenter and optional FBX/BVH fullscreen viewer; immediate Settings repaint; Windows CI/manual acceptance/release.
- Clarified dependency choices and boundaries: Assimp C API for initial 3DS/3MF/DAE geometry; Blender optional for USD/USDZ; ufbx for FBX animation; BVH reader; optional Three.js/WebView2 helper; GLB full preview through Open With.
- Made Dynamic Media release verification a prerequisite before moving to the separate Seamless-Cam project. FTP remains a separately assigned integration.
- Updated `AGENTS.md`, `docs/AI_HANDOVER.md` and `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` to point to the final plan and keep all remaining work explicitly open.
- **Documentation only:** no native source, dependency manifest, tests, CI workflow or runtime behavior changed in this update.

## 2026-12-16 — Presenter and Quick Access integration

- Expanded the standalone HTML presenter with the Replay project's Three.js r149 loader stack: FBX, BVH, GLB/glTF, OBJ/MTL, STL, PLY, 3DS, LWO and embedded Draco decoding.
- Preserved local/offline packaging and companion-file loading; restored imported materials/textures rather than globally replacing texture requests.
- Added explicit Turntable and Action Framing camera actions. Ordinary animation playback no longer changes camera framing.
- Routed the expanded format set through the HTML presenter in the native Full Preview launcher.
- Added collapsible Windows Places and Pinned Folders groups, with Windows Known Folder paths for Desktop, Documents, Downloads, Pictures, Music and Videos.
- Added themed HTML inspector scrollbars and updated CI checks for the executable application script and embedded loader presence.
- The manual animated XCache bake dialogue and batch queue remain unimplemented; Action Framing is the future bake-camera analysis facility only.
