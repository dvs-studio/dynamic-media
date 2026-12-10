## New native regression target — 2026-12-10

The CTest suite now includes `test_model_geometry`, which creates local geometry-only fixtures and exercises binary STL, ASCII STL and ASCII PLY through the production model-thumbnail parser. Existing settings and navigation tests also include audio-loop persistence and the synthetic Quick Access history destination.

The Windows build remains MSVC x64 + Ninja + vcpkg. The source change must pass the existing Windows Actions workflow (including CTest, install, package verification and artifact upload) before being treated as build-verified.


# Build and Release Guide — Dynamic Media (Windows x64)

## Selected Windows CI build strategy

**Decision:** Use MSVC x64 with the Ninja CMake generator. The workflow initializes MSVC through `ilammy/msvc-dev-cmd@v1`, and Ninja is installed by the CMake setup action. Ninja avoids the Visual Studio IDE instance discovery failure seen in the first CI run while retaining the same Microsoft compiler and C17 target.

The workflow correction is committed in [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d). It is awaiting a fresh CI run; do not yet treat the native build as verified.

## Local Windows build

Prerequisites:
- Windows x64
- MSVC x64 developer-command environment
- CMake and Ninja on PATH
- Git and vcpkg, with `VCPKG_ROOT` set
- Repository vcpkg manifest and pinned baseline

From the repository root, in PowerShell:

```powershell
if (Test-Path "build") {
  Remove-Item "build" -Recurse -Force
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

Ninja is single-configuration, so select Release during configuration with `CMAKE_BUILD_TYPE`. Remove the build directory before switching generators because CMake caches the generator in its build tree.

## Original CI failure and correction

The first Windows run [#1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329) failed during CMake configuration with:

```text
CMake Error at CMakeLists.txt:3 (project):
  Generator
    Visual Studio 17 2022
  could not find any instance of Visual Studio.
```

The log showed successful MSVC setup and `cl.exe` availability (version 19.52.37029), successful CMake/Ninja setup, and successful installation of all declared vcpkg dependencies. The failure occurred because the workflow requested CMake's Visual Studio generator, which could not discover a Visual Studio instance. No native C source compilation began.

The workflow now selects Ninja and keeps the initialized MSVC compiler environment. It also starts from a clean build directory and uses Ninja-compatible build/test commands. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).

**Verification status:** Workflow change committed; a fresh Windows Actions run must still pass compilation, tests, installation, runtime self-check, ZIP creation, and artifact upload before the build is declared successful.

## Runtime data and Explorer integration

- .xcache database: `%LOCALAPPDATA%\DynamicMedia\.xcache\xcache.db`, or `./.xcache/` beside the executable when `portable.flag` is present.
- Clear thumbnails with the Clear .xcache command or `DynamicMedia.exe --clear-cache`.
- Explorer context-menu integration must remain scoped to HKCU.


## Desktop redesign tests and portable handoff documents

All 5 CTest executables are registered in `CMakeLists.txt`:
- `test_paths_and_formats`: 29 video candidate extensions, non-video exclusions, APNG (`acTL` `num_frames > 1`) vs still PNG probe, parent/absolute path helpers.
- `test_navigation_quicklook`: bounded `DmNavHistory`, Windows/UNC/POSIX breadcrumb splitting, sorting/filtering, `CommandLineToArgvW`-safe QuickLook quoting, Auto -> `Bridge.exe` preference, relative-path rejection.
- `test_settings_and_layout`: 3-tier settings precedence, forced 5s silent preview bounds (`gallery_preview_seconds=5`, `gallery_preview_muted=1`), category/all resets, toolbar CSV validation, DPI scaling (96/144/192 DPI), overflow, card hit-testing, and bounded preview scheduler limits/timing.
- `test_db_and_xcache`: SQLite `app_settings` round-trip, reset isolation preserving bookmarks/thumbnails, cache purge preserving bookmarks/settings.
- `test_decoder_smoke`: still PNG, synthetic 2-frame stored-deflate APNG fixture, `giflib`-generated 2-frame animated GIF89a fixture, and corrupt video rejection.

`CMakeLists.txt` installs `resources/defaults.ini` and all 7 documentation files under `package/docs/` (`DESKTOP_REDESIGN_IMPLEMENTATION.md`, `SETTINGS_MENU_SPEC.md`, `WORKFLOW_UPDATE_REQUEST.md`, `GUI_RETOUCHING.md`, `AI_HANDOVER.md`, `BUILD_AND_RELEASE.md`, `DEPENDENCIES.md`). `.github/workflows/windows-build.yml` includes the narrow `Verify packaged docs and gallery preview defaults` check verifying those packaged files and `gallery_preview_seconds=5` / `gallery_preview_muted=1`.

QuickLook (`QuickLook.exe` / `Bridge.exe`) remains an optional external user-installed utility and is never bundled or required on CI. Existing MSVC x64 + Ninja + vcpkg settings, `--self-check`, ZIP packaging (`Dynamic-Media-Windows-x64.zip`), and artifact upload remain intact. Native Windows compilation is verified on Runs #17 and #25, but only 2/5 CTest suites pass; install, self-check, ZIP and artifact stages remain unverified because CTest stops the workflow.



## Latest Windows verification — Run #17 (2026-11-29)

[Run #17](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321), commit [`05bd6080036ba9018039c33f998a6e7cb7a39f1b`](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b), successfully compiled and linked the native executable/core and all five test executables with MSVC/Ninja. CTest passed 2/5 and failed 3/5 (`test_paths_and_formats`, `test_navigation_quicklook`, `test_decoder_smoke`). Packaging and artifact upload were skipped. Therefore Windows compilation is verified for this revision, but tests and release packaging are not.

The first two failures appear to be POSIX path/breadcrumb expectations running in Windows CI; correct the tests conditionally and add Windows drive/UNC coverage. The decoder failure is an APNG multi-frame decode failure and needs a real decoder-path repair. A separate source audit found a GIF use-after-free after `DGifCloseFile()`. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) and [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md).


## Latest Windows build status — Run #25 (2026-11-29)

[Run #25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650) on commit `cb6625f94c38606130cce1d48e642b959da976ce` repeated Run #17's three CTest failures. Configuration and native compile/link passed; CTest passed 2/5 and failed 3/5. The intervening commits were documentation-only, so no source repair had been attempted between the two failing runs.

Do not interpret this as a regression in the Ninja generator or MSVC compiler. The remaining work is:
- Correct POSIX-only assertions in `test_paths_and_formats.c` and `test_navigation_quicklook.c` with platform guards.
- Diagnose the APNG decoder/fixture using FFmpeg stage and decoded-frame diagnostics.
- Fix the GIF use-after-free in `dm_decoder.c` by computing animation metadata before `DGifCloseFile()`.

The detailed findings and exact source lines are in [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md). Re-run the full Windows workflow after fixes and require all five tests, install, packaged self-check, DLL verification, docs/defaults check, ZIP and artifact upload to pass.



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


## Compile-only verification path

For a native source change that needs compilation verification without running the product test suite, use `[compile-only]` in the pushed commit message. The Windows workflow skips its normal build/test/package job and runs a dedicated MSVC x64 configuration with `BUILD_TESTING=OFF`, then compiles and links only the `DynamicMedia` target. This path does not run CTest, installation, package checks, archive creation or runtime self-check. Ordinary commits and pull requests retain the full Windows CI path.


## Latest Windows native compile status — Run #68 (2026-12-03)

[Run #68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679) used Windows x64 MSVC + Ninja + vcpkg. CMake configuration passed; native compilation failed on stale/missing members and a const settings mutation. The source repair is now committed to `main`: shared preview/media structs match the active scheduler and video-cache code, model thumbnail path lookup uses `cache_file`, and the read-only Explorer settings page no longer mutates its const settings view. The run skipped CTest, install, self-check and portable ZIP/artifact creation. A fresh run after the repair must pass all of those stages before release readiness can be claimed. Detailed diagnostics: [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).


## Verified Windows release pipeline — Run #78 (2026-12-03)

[Run #78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349), commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`, passed the complete Windows x64 CI pipeline: MSVC/Ninja compile, all five CTest suites, install, runtime dependency/self-check, packaged docs/defaults verification, portable ZIP creation and artifact upload. The uploaded portable artifact is `Dynamic-Media-Windows-x64`. This is CI build/package verification, not a substitute for manual desktop, DPI, display, Explorer integration and real-media acceptance testing. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).
