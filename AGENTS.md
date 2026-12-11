# Dynamic Media Agent Instructions

These rules apply to AI coding agents, maintainers, and automated contributors working in this repository. Dynamic Media is a native Windows x64 media application written in strict ISO C17, with a separate React/Vite setup console.

## Required reading before work

Read the documents relevant to the task before editing:

- `AGENTS.md` — repository-wide rules
- `docs/AI_HANDOVER.md` — architecture, invariants, and current handover
- `docs/BUILD_AND_RELEASE.md` — local and CI build procedure
- `docs/DEPENDENCIES.md` — vcpkg ports and runtime packaging
- `docs/GUI_RETOUCHING.md` — Win32 C17 & web GUI layout, tokens, and retouching guide
- `docs/AI_CHANGELOG.md` — recorded implementation history
- `docs/BUILD_DIAGNOSTICS.md` — current and historical build failures
- `docs/DESKTOP_REDESIGN_IMPLEMENTATION.md` — source-audited desktop redesign and phased implementation contract
- `docs/SETTINGS_MENU_SPEC.md` — complete native Settings menu and persistence specification
- `docs/WORKFLOW_UPDATE_REQUEST.md` — narrow CI/package changes; preserve the existing workflow
- `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` — latest source audit, CI outcome, verified features, gaps and prioritized repairs
- `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md` — current AI Studio task contract for Windows title-bar/border palette mirroring, geometry-first model thumbnails, and immediate Settings child-control repaint
- `docs/AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md` — research-backed design for 3DS/3MF/DAE/USD/USDZ, Built-in/Blender/Shell thumbnail selection, skeleton thumbnails, opt-in FBX/BVH/GLB bone animation, and optional Three.js/WebView2 full preview

Inspect the actual source, CMake configuration, manifest, and workflow for the affected subsystem. Do not treat documentation as proof that a feature or build has been verified.

## Active AI Studio task — theme chrome, model thumbnails and Settings repaint

When working on the three open native UI tasks, use docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md as the implementation contract. Keep the work in three independently testable changesets:

1. **Windows shell theme mirroring:** Windows 11 DWM caption/border/text colours first; apply to every Dynamic Media top-level HWND. Decide and document whether Windows 10 uses a carefully tested custom non-client frame or an honest native-frame fallback. Never change global Windows personalization settings.
2. **3D file identification thumbnails:** geometry first, appearance optional. A missing texture/material must not hide a valid mesh. Add topology and format coverage only with fixtures; provide line/point/bounds fallback when vertex positions are available. Preserve immediate file selection/rename and custom thumbnail overrides.
3. **Settings repaint:** make the Settings dialogue repaint affected descendant controls immediately after palette/font changes; scrolling, hovering, clicking or resizing must not be required. Keep periodic status refresh separate from palette-change repaint.

Do not fold FTP transport into these tasks; it remains separately assigned. Do not mark the tasks complete based on documentation or CTest alone: record Windows CI and manual Windows 10/11 acceptance independently.

## Architecture boundaries

1. The native application under `native/` and its tests under `tests/` are strict ISO C17.
2. Keep `project(DynamicMedia ... LANGUAGES C)`, `CMAKE_C_STANDARD 17`, `CMAKE_C_STANDARD_REQUIRED ON`, and `CMAKE_C_EXTENSIONS OFF`. Do not add C++ as a fallback.
3. The `src/` React/Vite web console is a separate target; do not confuse a successful web build with a successful Windows native build.
4. Preserve the media-browser purpose: responsive file navigation, media previews, Windows shell integration, background thumbnail caching, and the SQLite-backed `.xcache` system.
5. Preserve existing cache/database contracts and user-scoped Explorer integration. Do not casually replace the storage design or widen registry changes beyond HKCU.

## Windows toolchain and generator rules

- The canonical native CI target is Windows x64 with MSVC 2022's C compiler, C17, CMake, Ninja, and the pinned vcpkg manifest/triplet.
- The workflow initializes the MSVC x64 compiler environment using `ilammy/msvc-dev-cmd@v1`. The presence of `cl.exe` does not prove that CMake can discover a Visual Studio IDE instance.
- **Use the Ninja generator in Windows CI.** The workflow correction is committed in [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d). Do not switch back to `Visual Studio 17 2022` unless the runner is explicitly verified to expose a discoverable Visual Studio instance.
- Ninja is single-configuration. Set `-DCMAKE_BUILD_TYPE=Release` at configure time.
- Delete the build directory before configuring with a different generator. CMake caches the selected generator in `CMakeCache.txt`.
- Keep `VCPKG_TARGET_TRIPLET=x64-windows`, the repository's `builtin-baseline`, and all declared dependency features synchronized with CMake discovery and linking.
- Do not change compiler, dependency, or vcpkg versions to silence a CMake generator-discovery error. Diagnose the exact failing layer first.

## Required build-failure investigation

For every failed GitHub Actions run:

1. Inspect the latest run metadata, failed job, step summaries, and complete job log.
2. Record the workflow URL/run ID, commit SHA, job ID, failing step, exact diagnostic, and toolchain facts in `docs/BUILD_DIAGNOSTICS.md`.
3. Classify the failure accurately: runner setup, compiler discovery, CMake configure, dependency resolution, C compilation, linking, tests, install, runtime self-check, or artifact packaging.
4. State which downstream steps were skipped. Never call a configure failure a C compiler error if no C source compilation began.
5. Propose and implement the smallest fix supported by the log. Distinguish an implemented change from one verified by a passing CI run.
6. Update `docs/BUILD_AND_RELEASE.md`, `docs/AI_HANDOVER.md`, `docs/DEPENDENCIES.md` when relevant, and `docs/AI_CHANGELOG.md`.
7. After implementing a fix, inspect the new workflow run and verify compilation, CTest, install, runtime self-check, archive creation, and artifact upload. Record actual results.

## Canonical Windows build

From a clean build directory, with MSVC initialized and vcpkg available:

```powershell
if (Test-Path build) {
  Remove-Item build -Recurse -Force
}

cmake -S . -B build `
  -G Ninja `
  -DCMAKE_MAKE_PROGRAM=ninja `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON `
  -DCMAKE_INSTALL_PREFIX="$PWD\package"

cmake --build build --parallel

$env:PATH = "$PWD\build\vcpkg_installed\x64-windows\bin;$env:PATH"
ctest --test-dir build --output-on-failure

cmake --install build --prefix package
```

Then verify the installed executable, required third-party DLLs, `resources/defaults.ini`, and `DynamicMedia.exe --self-check` with PATH restricted to Windows System32. Finally verify the portable ZIP artifact exists and is non-empty.

## Current CI status

Windows x64 Run [#32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125) passed 5/5 CTest suites on baseline `457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`, and Run [#36](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252) passed 5/5 on `ad2b8a97e79ffa8853b5e821e62cc15aaaf026ce`. Later feature additions encountered Windows MSVC compile regressions in Runs [#46851503373](https://github.com/dvs-studio/dynamic-media/actions/runs/46851503373) and [#46855038698](https://github.com/dvs-studio/dynamic-media/actions/runs/46855038698); source fixes for those compile errors and `C4013`/`C4457` warnings are now implemented locally (pure-C17 Linux tests passing) and await a fresh Windows CI run on push. Read [docs/BUILD_DIAGNOSTICS.md](docs/BUILD_DIAGNOSTICS.md) and [docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) before further work.

## Desktop UI, navigation and media-preview changes

- Before changing the native desktop UI or decoder, read `docs/DESKTOP_REDESIGN_IMPLEMENTATION.md`, `docs/SETTINGS_MENU_SPEC.md`, `docs/GUI_RETOUCHING.md` and the latest `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` after the general required documents.
- Treat the redesign brief as a source-audited target specification, not evidence that requested features already exist.
- Keep the native product strict C17/Win32. `src/App.tsx` is a separate React/Vite setup console, not a replacement desktop UI.
- Gallery previews must show only the first five seconds and remain muted. QuickLook is optional and receives the selected item's full absolute path through a verified compatible integration.
- Do not add unbounded per-file decode threads or repaint the whole window for every animation frame. Use bounded scheduling and dirty-rectangle painting.
- Preserve SQLite `.xcache`, bookmarks and HKCU-only Explorer integration.
- Follow `docs/WORKFLOW_UPDATE_REQUEST.md` for minimal CI additions. Do not rewrite the Windows workflow.

## Documentation discipline

- Update the relevant build and handover documents in the same change as significant build-system or dependency modifications.
- Keep `docs/AI_CHANGELOG.md` chronological and factual.
- Never claim successful compilation, tests, packaging, or runtime checks without corresponding logs.
- Preserve full, reproducible commands and exact paths; avoid vague instructions such as "fix the CMake setup."

## Latest implementation status

Run #32 verified the baseline native build, APNG zlib FFmpeg decode, GIF lifetime fix, and Windows path guards. Subsequent P0/P1/P2 backlog items (JPEG/BMP/TIFF stills, non-baked audio waveform & hover/selected L/R VU meter, folder-local hidden `.Xcache` with incremental bake & cancelable banner, and optional Browse Location / DJV / Everything Search integrations) are implemented and pure-C17 tested locally, awaiting Windows push CI and manual desktop verification. See Section 8 of `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`.


## Latest Windows CI audit — Run #25 (2026-11-29)

**Current status: NOT GREEN.** This section supersedes earlier wording that Run #17 was the latest CI result.

- Latest failed workflow: [Run #25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650)
- Run ID: `46276958650`
- Commit: [`cb6625f94c38606130cce1d48e642b959da976ce`](https://github.com/dvs-studio/dynamic-media/commit/cb6625f94c38606130cce1d48e642b959da976ce)
- Job: `Build Dynamic Media (Windows x64)`, job ID `141391697899`
- Toolchain: Windows runner, MSVC x64, CMake + Ninja, vcpkg `x64-windows`.
- CMake configuration: passed.
- Native compilation/link: passed for `DynamicMedia.exe`, `dm_core`, and all five CTest executables.
- CTest: **2/5 passed, 3/5 failed**.
- Install, packaged runtime self-check, ZIP creation and artifact upload: skipped after CTest returned exit code 1.

Run #17 (commit `05bd6080036ba9018039c33f998a6e7cb7a39f1b`) failed with the same three CTest assertions. A GitHub compare of #17's source commit to #25 shows that the eight intervening commits changed Markdown documentation only; no native source, tests, CMake, vcpkg manifest or workflow code changed. Run #25 therefore reproduces the existing source/test failures rather than introducing a new compiler regression.

### Run history classification

- **Run #1** failed during CMake configuration because the workflow selected `Visual Studio 17 2022`, which could not discover a Visual Studio IDE instance. MSVC setup and `cl.exe` were available; C compilation never started. The MSVC + Ninja correction is already implemented.
- **Runs #2–#13** were cancelled while successive commits were pushed under the workflow's `concurrency.cancel-in-progress: true` policy. These are not independent source/build failures.
- **Runs #14–#16** completed successfully on their respective commits. They predate the redesign/test additions in #17 and do not verify the current source tree.
- **Run #17** failed CTest after successful native compile/link.
- **Runs #18–#24** were cancelled as later documentation commits superseded earlier runs under the same concurrency group. These are not separate test failures.
- **Run #25** failed the same three CTest assertions as #17.

### Exact CTest failures and source-grounded recommendations

#### 1. Windows path assertion — `tests/test_paths_and_formats.c:170`

Observed assertion:
```c
DM_CHECK(dm_path_is_absolute("/tmp/clip.mp4"));
```

The test applies POSIX absolute-path semantics unconditionally. The implementation in `native/src/dm_paths.c:356-365` intentionally returns false for a single-leading-slash path on Windows; it accepts drive-rooted paths and UNC paths. This is a test portability defect, not evidence that Windows absolute-path handling should be loosened.

**Recommended fix:** guard the POSIX `/tmp/clip.mp4` expectation with `#ifndef _WIN32`. Keep and expand Windows cases for drive-rooted paths, UNC paths, drive roots, mixed separators after normalization, relative paths, empty paths and malformed/incomplete UNC paths. Do not treat a POSIX path as a Windows absolute path merely to satisfy the test.

#### 2. Breadcrumb assertion — `tests/test_navigation_quicklook.c:95`

Observed assertion:
```c
DM_CHECK(dm_nav_split_breadcrumbs("/home/artist/clips", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
DM_CHECK(ccount == 4);
```

The Windows normalizer converts forward slashes to backslashes. A single-leading-backslash path is not the POSIX root form handled by the breadcrumb splitter, so the expected POSIX root + three segments is not valid in this Windows test run. The drive-root and UNC tests immediately above this assertion are the correct Windows coverage and should remain.

**Recommended fix:** compile the POSIX breadcrumb assertions only on non-Windows platforms. Keep Windows drive-root and UNC tests unconditional in Windows CI. Add assertions for each Windows breadcrumb's label and full path, including the drive root and UNC share root, not just the final count.

#### 3. APNG animated preview — `tests/test_decoder_smoke.c:289`

Observed assertion:
```c
DM_CHECK(media.is_animated);
```

The test has already written a synthetic two-frame APNG, passed `dm_probe_png_is_apng()`, and returned successfully from `dm_decode_gallery_preview()`; the returned media is not marked animated. The current `decode_apng_or_png()` path attempts `decode_ffmpeg_stream()`, accepts it only if more than one frame is returned, then silently falls back to a still PNG poster and sets `is_animated=false`. The CI log does not reveal whether FFmpeg failed to open the APNG, found no usable video stream/decoder, decoded only one frame, or returned a malformed/unsupported fixture.

**Recommended investigation and fix:**
1. Make the failing test print `kind`, `frame_count`, `is_animated`, `codec_label`, APNG `acTL` frame/loop counts, and whether FFmpeg open, stream-info, decoder selection, codec open, packet read and frame receive succeeded. Use `av_strerror` for FFmpeg error codes; do not rely on a generic boolean assertion.
2. Independently validate the synthetic fixture: PNG signature, IHDR, acTL before IDAT, exact frame count, monotonically correct APNG sequence numbers, fcTL/fdAT lengths, zlib payloads, CRCs, and IEND. Add a known-good APNG fixture from an independent encoder if feasible.
3. Instrument the FFmpeg path to report the selected input format, stream codec ID/name, decoder name, decoded frame count and frame PTS. Confirm the Windows vcpkg FFmpeg build includes the APNG demuxer/decoder; the manifest currently enables avcodec/avformat/core/swresample/swscale, but CI logs alone do not prove the APNG decoder was selected.
4. Preserve still-PNG decoding for ordinary PNG and explicit one-frame thumbnail requests. For a gallery request on a file already identified as animated APNG, do not silently report a successful animated preview when the animation decoder failed; return an explicit preview failure or a clearly surfaced poster-only fallback state.
5. Add tests for a valid two-frame APNG (two distinct decoded frames and positive timing), still PNG, one-frame poster request, malformed chunk/CRC, truncated animation, and missing decoder. Verify the fallback policy for each.
6. Do not mark APNG support complete until the Windows test proves at least two decoded frames with valid timing.

#### 4. Confirmed GIF use-after-free — `native/src/dm_decoder.c:537-550`

Source review confirms this order:
- `loop_count` is extracted while the GIF object is alive.
- `DGifCloseFile(gif, &gif_err)` releases the GIF object.
- The result assignment then reads `gif->ImageCount` to compute `out->is_animated`.

**Recommended fix:** copy `gif->ImageCount` into a local before close and compute `is_animated` before `DGifCloseFile()`. Never dereference `gif` after close. Preserve the existing decoded-frame count check, and audit every early-return path so the GIF handle and file are each closed exactly once. Add valid two-frame, one-frame, truncated and corrupt GIF tests. Run under an available memory checker/AddressSanitizer build where supported.

### Required repair order

1. Correct the two platform-conditional test expectations; retain explicit Windows drive/UNC coverage.
2. Add APNG diagnostic output and establish whether the fixture or FFmpeg stream/decode path is responsible. Fix the actual cause, not the assertion threshold or test expectation.
3. Fix the confirmed GIF use-after-free and add malformed-input cleanup tests.
4. Run the focused tests first:
   - `ctest --test-dir build -R test_paths_and_formats --output-on-failure`
   - `ctest --test-dir build -R test_navigation_quicklook --output-on-failure`
   - `ctest --test-dir build -R test_decoder_smoke --output-on-failure`
5. Run all five CTest suites on Windows MSVC/Ninja, then verify install, DLL dependencies, `--self-check`, packaged docs/defaults, portable ZIP and artifact upload.
6. Only then update the status to Windows-CI-verified or release-verified.

### UI and product requirements that remain separate from this CI repair

Do not use a green unit-test result as proof of visual desktop quality. After the CI blockers are fixed, manually verify the native Win32 workspace at common DPI scales and window sizes: navigation/inspector resizing, toolbar overflow and customization, settings persistence after restart, gallery preview pacing/muting, selection changes while preview jobs are queued, Quick Look handoff, and shutdown while background work is active. Keep these manual checks separate from CTest claims.

The previously recorded product gaps remain open until implemented and verified: audio waveform/VU visualization, JPEG/common still-image support, optional DJV/Everything/Browse Location actions, and the decision on folder-local hidden `.Xcache` versus the current application-level SQLite cache. Do not silently change cache ownership or migrate user data as part of the CI fix.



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

Run #32 proved the baseline Windows CI build/test/package path (`457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`). With P0/P1/P2 backlog items now implemented on top of that baseline, push to trigger a fresh Windows CI build (verifying all 5 expanded CTest suites including `test_db_and_xcache` and `test_decoder_smoke`) and manually verify Win32 navigation, resizing, toolbar overflow/customization, Settings persistence, animated preview timing, audio waveform/VU updates, folder-local `.Xcache` preparation/Cancel, DJV sequence prompt, QuickLook handoff, and shutdown during background work.


## Professional visual redesign and infinite live-preview loop

Before changing native appearance, playback looping, icons, splash/loading UI or settings presentation, read docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md in full. It is a source-audited specification based on main commit ae6c40f9863b5aa06832a636e502c32e60ba1242.

Key invariants: work on native Win32/C17 under native/; src/App.tsx is only the separate setup console. Preserve bounded scheduling, decoded-frame reuse, dirty-rectangle painting, five-second muted video segment, cache and navigation contracts. Infinite video preview repeats the already-decoded five-second segment; it does not decode the full source or reopen FFmpeg on each loop. Add five semantic theme presets, editable colours and automatic text contrast by default. Use local generated icons with tooltips/accessibility names. Add a non-blocking splash/preloader using real progress. “Code injection” means modular source integration only; never use runtime process/DLL injection or API hooking. Implement in phases with C17 tests.


## 2026-11-30 — Interaction, media quality and material extension

Read `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` Sections 14–15 before implementing drag/drop, audio hover playback, PNG sharpness, preview quality/memory presets or Mica/Acrylic. Source audit confirms static PNG poster scaling currently calls `scale_bgra_bilinear()`, whose implementation is nearest-neighbour; the inspector can reuse a 256 px cached poster. Audio currently has waveform/VU visuals but no playback service. Preserve the existing focus animation, five-second muted video preview, bounded scheduler, cache and native C17 architecture. Implement OLE `IDropTarget`, FFmpeg+WASAPI audio preview, a true resampler and selected-still preview in separate modules. Material support must use documented DWM APIs with solid fallback; no undocumented runtime injection or blur hacks.


## Windows CI follow-up — Run #35 (2026-11-30)

Run [#35](https://github.com/dvs-studio/dynamic-media/actions/runs/46455126031) configured and built the native application successfully, but CTest passed only 4/5 suites. `test_decoder_smoke` exited with `0xc0000374` (`STATUS_HEAP_CORRUPTION`); install, runtime self-check and packaging were skipped. The other four CTest suites passed. Run #34 on the immediately preceding application-source revision passed 5/5. The commits between those runs changed documentation only, so this is currently an intermittent/unexplained decoder-smoke heap failure, not a demonstrated code regression from the redesign docs. Treat Windows CI as not green until reproduced and fixed or convincingly isolated. Inspect the diagnostic artifact and decoder test cleanup/ownership, then repeat the new Run #36 before making status claims. See `docs/BUILD_DIAGNOSTICS.md`.


## Windows CI retest — Run #36 (2026-11-30)

[Run #36](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252) passed CMake, MSVC/Ninja build, all 5/5 CTest suites (including `test_decoder_smoke`), install, packaged `--self-check`, portable ZIP creation and both artifact uploads on the same application-source tree as Run #35. The `0xc0000374` heap-corruption failure from Run #35 did not reproduce on this rerun. Keep Run #35 as a historical unresolved/intermittent anomaly; one passing rerun is evidence of non-reproduction, not proof of root cause or fix. Latest docs-only commit may have another CI run queued; check its status before making a fresh build claim.


## Additional Windows Shell interaction requirements — drag files out and reveal in Explorer

The redesign specification explicitly requires outbound drag-and-drop as well as inbound drops. Users must drag one or multiple selected media files from the gallery into compatible external Windows applications. Implement native OLE DoDragDrop with an IDataObject advertising original Unicode filesystem paths through CF_HDROP; default to copy/reference semantics and never move or delete originals. Keep the data object and path storage alive for the full drag session, support cancellation and multi-selection, and avoid holding decoder resources during the OLE loop.

Also add Ctrl+click on a media card to reveal its original location in Windows Explorer and a right-click Show in File Explorer command. Both call one shared Shell helper, select files in their containing folder, open folders directly, handle Unicode/UNC paths and stale paths, and never reveal thumbnail/cache paths. Since Ctrl+click commonly means multi-select, make it configurable and exclude explicit card controls. Full details and acceptance criteria are in docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md, Sections 16–17.


## Latest visual redesign & alignment status (2026-12-01)

Sections 1–17 of `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` (looping policy, 5 presets + Custom palette, WCAG auto contrast, font profiles, DWM Solid/Mica/Acrylic/Tinted materials, generated icons/branding/splash, true area/bilinear still resampler + 32 MiB selected-still LRU, WASAPI audio hover audition, inbound/outbound OLE drag-and-drop, and shared Explorer reveal) are now implemented across `native/`, `resources/`, and `tests/`. Static header/call/field audit passed across all 194 `dm_*` prototypes with zero mismatches, and pure-C17 tests (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) pass on Linux under `gcc -std=c17 -Wall -Wextra -Werror` (`-O2 -DNDEBUG` and `-fsanitize=address,undefined`). Windows MSVC x64 CI (`test_db_and_xcache`, `test_decoder_smoke`, `--self-check`, packaging) and manual Win32 verification await the next GitHub push.



## 2026-12-01 audio and UI implementation update

For current audio-to-EOF hover playback, settings-panel theme propagation, rounded button and custom scrollbar behaviour, read [docs/AUDIO_HOVER_AND_UI_RETUNING.md](docs/AUDIO_HOVER_AND_UI_RETUNING.md). Audio playback has no duration cap or playback cache; the editable hover delay defaults to 1500 ms.


## Whole-folder video cache and focus playback contract — 2026-12-01

- Read docs/VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md before changing video preview scheduling, video cache baking, FFmpeg preview encoding, .Xcache metadata or Gallery & Playback settings.
- Folder-wide baking must create a compact encoded preview cache for every supported video in the active folder, including off-screen entries. Scrolling must not cancel the bake queue.
- Live playback is viewport-focused: every video card intersecting the gallery viewport with a valid cache must animate; cards outside the viewport must not continue decoding/rendering.
- Existing concurrent_jobs 1–4 is worker concurrency, not an allowed limit of four active visible loops. Use bounded shared workers and time-sliced per-card streaming; never spawn one thread per card.
- Existing thumb_worker_proc currently bakes poster thumbnails, not encoded video clips. dm_save_thumb_cache_file writes raw BGRA poster bytes. Do not call that a compressed video cache.
- Keep the existing five-second muted preview segment by default. Add distinct editable video_cache_fps (recommended default 8, range 1–30) and codec-aware compression quality settings; do not overload target_fps.
- Prefer the most compact encoder actually available in the linked FFmpeg build (AV1 first where supported, then tested fallbacks). Do not assume optional encoders exist or download runtime codecs.
- This is a required product change, not yet source-implemented. Update tests and status docs before claiming completion.


## 2026-12-01 — Focus playback, audio hover, video baking and immediate theme refresh

Before modifying preview scheduling, audio audition, video caching or theme propagation, read [docs/FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](docs/FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md). It is the current consolidated source-audited contract and supersedes older conflicting descriptions of audio duration, visible-card limits and preview baking.

Non-negotiable implementation rules:
- Animate every eligible card intersecting the gallery viewport plus one complete warm row immediately below it. Do not impose a four-card active-preview ceiling.
- Keep decode/bake worker concurrency bounded; never create one thread per card. Use streaming frame buffers and adaptive scheduling rather than retaining full five-second raw frame sets for every card.
- Bake every eligible video in the active folder independently of scroll position into a validated compressed, muted five-second preview cache.
- Add independent persisted video-cache FPS and maximum long-edge pixel controls alongside named presets. Do not reuse gallery.target_fps, gallery.max_preview_dim or cache.thumb_max_dim.
- Audio hover audition is DM_MEDIA_AUDIO-only, one stream, responsive dwell, EOF-based; video remains muted.
- Theme changes must refresh all child HWNDs/dialogs immediately. Never rely on WM_MOUSEMOVE, hover, resize or a later timer to reveal the selected palette.
- Keep all native implementation in strict ISO C17/Win32. Update tests, defaults.ini, settings migration, diagnostics, AI_HANDOVER.md, IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md and AI_CHANGELOG.md with the source change.
- Documentation/specification commits must not be described as feature implementation. Compile-only CI is not full test/package verification; manual UI behavior requires Windows validation.

## 2026-12-01 — Remaining media workflow completion

For final media compatibility work, agents MUST read:
- [Media compatibility, drag transfer and 3D thumbnails](docs/MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md)
- [AI skills and external reference repositories](docs/AI_SKILLS_AND_EXTERNAL_REFERENCE_REPOS.md)
- [Copy-ready finalization prompt](.github/prompts/dm-media-finalization.prompt.md)

These documents cover exact DJV Open With, PNG alpha compositing, Show other files and Shell thumbnail/icon fallback, real OLE copy/move, Shift navigation, 3D model thumbnails/.xpng/custom per-model PNG, Explorer thumbnail-provider isolation, and no-active-card-ceiling HOT/WARM preview continuity. They are specifications only; do not report features implemented until native source and verification are complete.

## 2026-12-01 — Image sequence video export requirements

Agents must read docs/IMAGE_SEQUENCE_TO_VIDEO_SPEC.md. Add a right-click Render Image Sequence to Video command, sequence review, Simplified Preset and Manual dialogs, Auto-size and Ignore source-size differences, runtime-verified codecs, background FFmpeg encoding with a persistent loader/progress/cancel, output probing and atomic finalization. Keep the UI responsive and source frames untouched. Do not claim implementation from this documentation.


## Windows compile regression guard — model thumbnail and resampler APIs (2026-12-02)

- Read the latest section in `docs/BUILD_DIAGNOSTICS.md` before editing the native build.
- The pinned vendored ufbx `ufbx_load_opts` has no top-level `memory_limit`; the supported limits are `opts.temp_allocator.memory_limit` and `opts.result_allocator.memory_limit` through `ufbx_allocator_opts`. Set deliberate per-allocator budgets and document that they are not an aggregate cap. Never use `opts.memory_limit`.
- `dm_paths.c` currently owns a static UTF-8 fopen helper named `dm_paths_fopen_utf8`. Do not call an undeclared `dm_fopen_utf8`; expose the shared helper in `dm_paths.h` or provide a local implementation with a correct prototype and Windows UTF-8 conversion.
- `dm_path_extension` is not currently part of the `dm_paths.h/.c` API. Add and test it or extract the extension from a basename safely; do not leave C4013 implicit declarations.
- `dm_resampler.h` exposes `dm_resample_bgra_auto(src, sw, sh, dw, dh)`, returning an allocated buffer. It does not expose `dm_resample_bgra_hq`. Do not call the missing six-argument symbol; match the existing ownership/signature or implement a real HQ API.
- Treat every MSVC C4013 warning as a defect, not harmless noise. Verify declarations, definitions, signatures and allocation ownership before compiling.
- For model thumbnail generation, avoid implicitly loading external FBX/OBJ files unless required; if required, constrain the ufbx open callback to the model directory.
- Do not report CI green until build, CTest, install, self-check and portable packaging all pass on the current main commit.
- **2026-12-03 repair status:** All five items from Run `#46855038698` (`ufbx` `temp_allocator`/`result_allocator` limits + `load_external_files = false`, shared `dm_fopen_utf8`, `dm_path_extension` + tests, `dm_resample_bgra_auto` call/ownership, and `seq_progress_proc` shadowing fix) are now implemented locally with zero remaining undeclared `dm_*` calls across `native/` and `tests/`. Windows MSVC CI verification remains pending push.


## Latest Windows compile repair — Run #68 (2026-12-03)

Run [#68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679) passed CMake/vcpkg configuration but failed MSVC compilation due to source/header drift. The current repair adds `DmCardPreviewState.focus_tier`, adds the per-entry video-cache status/path fields to `DmMediaEntry`, uses `DmModelThumbRecord.cache_file` rather than nonexistent `xpng_file`, and removes a write through the const settings pointer in the Explorer settings-page builder. Two shadowing locals were renamed. These changes are pushed to `main` but await a fresh Windows CI run. Inspect `docs/BUILD_DIAGNOSTICS.md`; do not claim compilation or downstream tests/package checks pass until the new run proves them.


## Verified Windows build — Run #78 (2026-12-03)

The latest Windows x64 CI run [#78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349), commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`, passed CMake/vcpkg configuration, native MSVC compilation/link, all five CTest suites, install, runtime dependency verification, `--self-check`, packaged docs/defaults, portable ZIP creation, and artifact upload. The run validates the source/header repair and the follow-up scheduler-stack, LRU-test, and FFmpeg concat escaping corrections. Portable artifact: `Dynamic-Media-Windows-x64`. Do not confuse CI verification with manual Windows desktop/DPI/user acceptance. Detailed evidence is in `docs/BUILD_DIAGNOSTICS.md`.

## Active AI Studio extension — expanded 3D formats and bone preview

Use `docs/AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md` as the implementation recommendation after reading the existing theme/model-thumbnail/Settings handoff. Keep the main app strict C17. Evaluate Assimp's C API for 3DS/3MF/DAE; use Blender as an opt-in renderer for USD/USDZ and supported extension imports; treat Windows Shell thumbnails as optional installed-provider results. Keep static thumbnails separate from explicit opt-in skeleton/animation Presenter and optional fullscreen FBX/BVH inspection. GLB full preview remains Open With. This is a research handoff, not implemented functionality; do not add dependencies, viewer code, or claims of format support without separate source changes and tests.
