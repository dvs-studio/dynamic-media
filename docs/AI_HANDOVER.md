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

## Current verification status — 2026-11-29

The original Windows CI run [#1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329) failed during CMake configuration because the Visual Studio 17 2022 generator could not discover a Visual Studio IDE instance. No native C compilation occurred in that run.

Subsequent implementation completed locally (awaiting fresh Windows GitHub Actions run):
- Implemented the full desktop redesign across `native/include/` and `native/src/` (`dm_settings`, `dm_navigation`, `dm_quicklook`, `dm_preview_scheduler`, `dm_ui_layout`, `dm_dialogs`), expanded `dm_paths.c` (29 video candidate extensions + APNG `acTL` detection), timestamp-driven 5s silent FFmpeg + APNG decoding in `dm_decoder.c`, double-buffered dirty-rect Win32 UI + folder tree + breadcrumbs + Spacebar QuickLook in `dm_main.c`, and synchronized `resources/defaults.ini`.
- Updated `CMakeLists.txt` (`comdlg32`, 5 CTest targets, 7 installed docs under `package/docs/`) and added the narrow `Verify packaged docs and gallery preview defaults` step to `.github/workflows/windows-build.yml`.
- Verified pure-C17 modules locally with `gcc -std=c17 -O2 -DNDEBUG -Wall -Wextra -Werror`: `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` passed on Linux. Web console (`src/App.tsx`) build/lint verified separately.

**These changes remain unverified on Windows CI** because the Linux sandbox lacks MSVC, Win32 SDK headers, FFmpeg, libwebp, giflib, libpng, and sqlite3. A fresh `windows-latest` GitHub Actions run must pass all compilation, CTest, packaging, self-check, and ZIP checks before claiming Windows success. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).

## Required acceptance checks
- CMake configures using Ninja (`-DCMAKE_BUILD_TYPE=Release`, `-DBUILD_TESTING=ON`) and detects MSVC x64 (`cl.exe`).
- `dm_core`, `DynamicMedia.exe`, and all 5 CTest executables compile and link as strict ISO C17.
- `test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`, `test_db_and_xcache`, and `test_decoder_smoke` pass under CTest.
- Install contains `DynamicMedia.exe`, `resources/defaults.ini`, all 7 docs under `docs/`, MSVC runtime DLLs, and required vcpkg DLLs (`avcodec`, `avformat`, `avutil`, `swscale`, `swresample`, `webp`, `gif`, `png16`, `sqlite3`).
- `dumpbin /dependents` runs, packaged `DynamicMedia.exe --self-check` passes with PATH restricted to System32, and packaged `resources/defaults.ini` verifies `gallery_preview_seconds=5` and `gallery_preview_muted=1`.
- Portable `Dynamic-Media-Windows-x64.zip` is non-empty and uploaded as `Dynamic-Media-Windows-x64`.

Record actual results in `docs/AI_CHANGELOG.md` and `docs/BUILD_DIAGNOSTICS.md`. Never report a local-only or uncommitted fix as CI-verified.

## Desktop redesign handoff status

All requirements specified in `DESKTOP_REDESIGN_IMPLEMENTATION.md`, `SETTINGS_MENU_SPEC.md`, and `WORKFLOW_UPDATE_REQUEST.md` have now been implemented in strict C17 source and tests:
- Double-buffered `WM_PAINT` + `WM_ERASEBKGND` returning `1` with dirty-rect invalidation for card/inspector preview ticks.
- Responsive command bar (`DM_CMD_*`), collapsible/resizable left folder tree and right inspector, clickable breadcrumbs, editable address/search bar, `DM_MEDIA_FOLDER` navigation, and keyboard shortcuts (`Space`, `Alt+Left/Right/Up/Home`, `Ctrl+L`, `Ctrl+F`, `F5`, `Ctrl+,`).
- Bounded 4-job / 128 MB preview scheduler enforcing silent 5-second first-segment video playback (`DM_GALLERY_PREVIEW_MAX_MS = 5000`) and loop-controlled animated GIF/WebP/APNG cards.
- 3-tier `DmSettings` (`defaults.ini` + SQLite `app_settings`) + native 11-category Settings window + drag-reorderable Customize Toolbar dialog.
- Optional external `QuickLook.exe` / `Bridge.exe` Spacebar handoff with safe `CommandLineToArgvW` quoting and zero CI bundling.

Future contributors must inspect actual source files and Windows CI logs rather than relying solely on documentation. Keep strict C17, `.xcache` invariants, and HKCU-only Explorer integration intact.

