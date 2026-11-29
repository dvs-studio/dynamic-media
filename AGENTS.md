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

Inspect the actual source, CMake configuration, manifest, and workflow for the affected subsystem. Do not treat documentation as proof that a feature or build has been verified.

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

The Ninja workflow has now reached native compilation. Windows Run [#17](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321) compiled and linked the native targets, but CTest passed only 2/5; three suites failed and packaging/artifact upload were skipped. Read [docs/BUILD_DIAGNOSTICS.md](docs/BUILD_DIAGNOSTICS.md) and [docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) before further work.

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

Do not describe the redesign as fully complete. Run #17 compiled successfully but failed CTest 3/5; APNG remains broken/unverified and the GIF path has a use-after-free. Audio visualization, DJV, Everything Search, Browse Location, expanded still-image coverage and the requested folder-local `.Xcache` behavior remain open. Follow the prioritized plan in `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md`.
