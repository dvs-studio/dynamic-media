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

## Current verification status — 2026-11-29 (Run #17)

The latest Windows run is [#17](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321), on commit [`05bd6080036ba9018039c33f998a6e7cb7a39f1b`](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b).

- MSVC/Ninja compiled and linked `DynamicMedia.exe`, the native core/shared target and all five CTest executables.
- CTest passed **2/5**: `test_settings_and_layout` and `test_db_and_xcache`.
- CTest failed **3/5**: `test_paths_and_formats` and `test_navigation_quicklook` have POSIX path/breadcrumb assumptions in a Windows run; `test_decoder_smoke` reports the APNG fixture as not animated.
- Package/install/runtime self-check/ZIP/artifact stages were skipped because CTest failed.
- Source review found a GIF use-after-free in `native/src/dm_decoder.c`: `gif->ImageCount` is read after `DGifCloseFile()`.

The previous handover statement that the complete redesign requirements had been implemented is too broad. The source contains substantial UI/navigation/settings/scheduler/Quick Look work, but audio visualization, several shell integrations, some image-format coverage and the folder-local cache requirement remain incomplete. APNG is not verified and the GIF lifetime bug remains open.

See [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) for the detailed feature audit, exact test status, missing requirements and recommended repair sequence. Treat that document as the current status authority; source presence alone is not proof of working behavior.

## Required acceptance checks
- CMake configures using Ninja (`-DCMAKE_BUILD_TYPE=Release`, `-DBUILD_TESTING=ON`) and detects MSVC x64 (`cl.exe`).
- `dm_core`, `DynamicMedia.exe`, and all 5 CTest executables compile and link as strict ISO C17.
- `test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`, `test_db_and_xcache`, and `test_decoder_smoke` pass under CTest.
- Install contains `DynamicMedia.exe`, `resources/defaults.ini`, all 7 docs under `docs/`, MSVC runtime DLLs, and required vcpkg DLLs (`avcodec`, `avformat`, `avutil`, `swscale`, `swresample`, `webp`, `gif`, `png16`, `sqlite3`).
- `dumpbin /dependents` runs, packaged `DynamicMedia.exe --self-check` passes with PATH restricted to System32, and packaged `resources/defaults.ini` verifies `gallery_preview_seconds=5` and `gallery_preview_muted=1`.
- Portable `Dynamic-Media-Windows-x64.zip` is non-empty and uploaded as `Dynamic-Media-Windows-x64`.

Record actual results in `docs/AI_CHANGELOG.md` and `docs/BUILD_DIAGNOSTICS.md`. Never report a local-only or uncommitted fix as CI-verified.

## Desktop redesign handoff status

The native redesign is substantially implemented, but it is **not fully complete or release-verified**. Use the feature-by-feature status in [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md). In particular, do not describe APNG as working until its failing decoder test is fixed, do not describe audio visualization or DJV/Everything/Browse Location as implemented, and do not claim the folder-local `.Xcache` requirement is met by the current app-level cache location.



## Current priority

Fix the Windows test assumptions, APNG decoder path and GIF cleanup defect first. Re-run all five CTest suites before expanding features. See [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md).
