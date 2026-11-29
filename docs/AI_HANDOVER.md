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

See [GUI_RETOUCHING.md](GUI_RETOUCHING.md) for full Win32 C17 coordinates, color/font tokens, control IDs (`ID_BTN_HOME`, `ID_BTN_ADD_BOOKMARK`, `ID_BTN_TOGGLE_SHELL`, `ID_BTN_CLEAR_CACHE`, `ID_BTN_PLAY_PAUSE`, `ID_BTN_REFRESH_FOLDER`), hit-testing geometry, `WM_APP` threading rules, and recommended UI retouches (double-buffered `WM_PAINT`, dark `BS_OWNERDRAW` buttons, DPI scaling).

## Current verification status — 2026-11-29

The first Windows CI run [#1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329) failed during configuration because the Visual Studio 17 2022 generator could not find a Visual Studio instance. MSVC setup, compiler availability, CMake setup, vcpkg setup, and all declared dependency installations succeeded. The run did not reach C compilation; build, CTest, install, runtime self-check, release ZIP creation, and artifact upload were skipped.

Follow-up pre-run hardening fixes implemented locally (awaiting Windows CI push/run):
- Guarded `/W4 /utf-8 /std:c17` in `CMakeLists.txt` with `$<$<COMPILE_LANGUAGE:C>:...>` so Ninja does not pass C flags to `rc.exe` when compiling `resources/dynamic_media.rc`.
- Replaced `assert()` in all three `tests/*.c` files with Release-safe `DM_CHECK()` so `CMAKE_BUILD_TYPE=Release` (`-DNDEBUG`) actually runs and verifies all CTest assertions.
- Normalized double-backslash PowerShell paths in `.github/workflows/windows-build.yml` and synced `src/App.tsx` CI stage descriptions with Ninja + MSVC.
- Added `active_workers` shutdown drain in `native/src/dm_main.c` before closing SQLite `xcache.db`.

**These fixes are implemented but not yet CI-verified.** A fresh Actions run must complete every downstream stage before anyone reports the native application as built and packaged. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).

## Required acceptance checks
- CMake configures using Ninja and detects MSVC as the C compiler.
- `dm_core`, `DynamicMedia.exe`, and all three test targets compile and link.
- `test_paths_and_formats`, `test_db_and_xcache`, and `test_decoder_smoke` pass under CTest.
- Install contains the executable, defaults resource, docs, MSVC runtime and required vcpkg DLLs.
- `dumpbin /dependents` completes and packaged `DynamicMedia.exe --self-check` succeeds with PATH restricted to System32.
- The portable ZIP is non-empty and is uploaded as `Dynamic-Media-Windows-x64`.

Record actual results in `docs/AI_CHANGELOG.md` and `docs/BUILD_DIAGNOSTICS.md`. Never report a proposed or merely committed fix as CI-verified.


## Desktop application redesign handoff

Before native UI, navigation, toolbar, QuickLook, settings, or gallery-preview changes, Google AI Studio must read these three documents after the existing required documents:

1. DESKTOP_REDESIGN_IMPLEMENTATION.md — verified source findings, intended desktop layout, navigation, five-second muted gallery preview, QuickLook handoff, media-format requirements, phased implementation and acceptance checklist.
2. SETTINGS_MENU_SPEC.md — complete native Settings categories, toolbar customization, defaults and SQLite persistence contract.
3. WORKFLOW_UPDATE_REQUEST.md — exact minimal CI/package changes. Preserve the current workflow architecture.

Important source-audited facts at the baseline:
- The desktop is native Win32 C17. The React/Vite console is a separate project target.
- The current paint path has no back buffer, and preview animation invalidates the entire window.
- The gallery uses static thumbnails and one selected-item inspector preview.
- Folder enumeration skips subfolders. There is no Spacebar shortcut handler or WM_SIZE layout handler.
- GIF and WebP animation decoding exist. The PNG decoder returns one frame, so APNG animation is not implemented.
- Current video discovery is a short extension whitelist. FFmpeg decoding is silent but uses an average frame delay instead of presentation timestamps.
- SQLite settings helpers exist, but the native main window does not call them. Installed defaults.ini is not loaded by the current main window.

These findings describe the recorded audit baseline, not proof of future behavior. Re-check latest source before changing it. Keep C17 strict, implement in small tested stages, preserve bookmarks/.xcache/HKCU Explorer integration and update this handover plus AI_CHANGELOG.md with actual status.
