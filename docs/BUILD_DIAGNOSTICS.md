# Windows CI Build Diagnostics — Dynamic Media

**Current status:** Workflow correction committed; awaiting a fresh Windows CI run  
**Last inspected:** 2026-11-29  
**Branch:** `main`

## Failed run

- **Workflow:** Dynamic Media - Windows Build
- **Run:** [GitHub Actions run #1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329)
- **Run ID:** `46256502329`
- **Commit under test:** `5ce048b9a79506292ea4855e10e0dba3882303ee`
- **Job:** Build Dynamic Media (Windows x64)
- **Job ID:** `141326202724`
- **Failed step:** `Configure project` (step 8)

## Exact failure

```text
CMake Error at CMakeLists.txt:3 (project):
  Generator

    Visual Studio 17 2022

  could not find any instance of Visual Studio.

-- Configuring incomplete, errors occurred!
```

The workflow had explicitly selected `-G "Visual Studio 17 2022" -A x64`.

## Diagnosis

This was a CMake generator / Visual Studio instance discovery failure during configuration. It was not a C17 source compilation error or linker failure.

The run established that:
- Checkout and MSVC developer environment initialization succeeded.
- `cl.exe` was available and reported MSVC compiler version `19.52.37029` for x64.
- CMake 4.5.1 and Ninja were installed.
- vcpkg setup completed and all declared dependencies installed successfully (approximately 19 minutes).
- CMake then failed because it could not discover a Visual Studio instance for the explicitly requested Visual Studio generator.

Having `cl.exe` on PATH does not guarantee CMake can discover a Visual Studio IDE instance. The workflow only needs the MSVC command-line compiler environment, which is already initialized by `ilammy/msvc-dev-cmd@v1`.

## Decision and implemented correction

**Decision:** Keep MSVC and the strict ISO C17 project, but use Ninja as the CMake generator in Windows CI. This is the smallest change that directly addresses the observed failure without changing the compiler or dependencies.

**Implemented:** Commit [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d) updates `.github/workflows/windows-build.yml`:

- Replaces the Visual Studio generator and `-A x64` with `-G Ninja`.
- Explicitly selects `ninja` as the CMake make program.
- Removes any existing `build/` directory before configuring, avoiding a cached generator mismatch.
- Sets `CMAKE_BUILD_TYPE=Release`, because Ninja is single-configuration.
- Verifies `ninja --version` before configuration.
- Uses standard Ninja build and CTest commands without multi-configuration flags.
- Preserves MSVC x64 initialization, vcpkg toolchain, x64-windows triplet, pinned manifest baseline, dependency declarations, C17 project settings, tests, install, runtime self-check, archive, and artifact upload.

No C or CMake source code was changed as part of the original `ec75d1d` generator correction.

### Follow-up pre-run hardening (2026-11-29)

Before re-running Windows CI with Ninja + Release, inspecting the codebase against Ninja single-config rules uncovered four additional issues that are now fixed locally:

1. **Ninja `rc.exe` flag leak (`CMakeLists.txt`)**: `target_compile_options(... /W4 /utf-8 /std:c17)` without `$<$<COMPILE_LANGUAGE:C>:...>` can pass C flags to `rc.exe` under Ninja when compiling `resources/dynamic_media.rc`. Fixed by wrapping compiler flags in `$<$<COMPILE_LANGUAGE:C>:...>`.
2. **Release `NDEBUG` stripping `assert()` (`tests/*.c`)**: Because Ninja uses `-DCMAKE_BUILD_TYPE=Release`, `NDEBUG` disables standard `assert()` calls in CTest binaries. Replaced `assert()` with a Release-safe `DM_CHECK()` macro in all three test executables.
3. **PowerShell double backslashes (`.github/workflows/windows-build.yml`)**: Normalized `\\` to `\` inside PowerShell `run:` blocks while keeping Ninja, `Remove-Item build`, and all verification checks intact.
4. **Worker thread shutdown drain (`native/src/dm_main.c`)**: Added `active_workers` tracking so background thumbnail/preview threads finish before closing `xcache.db`, plus explicit `#include <wchar.h>`.

## Verification still required

The workflow change is committed, but it is **not considered fixed until a new GitHub Actions run completes**. Verify:

1. CMake configures with Ninja and identifies MSVC as the C compiler.
2. `dm_core`, `DynamicMedia.exe`, and all three test executables compile and link.
3. These CTest cases pass:
   - `test_paths_and_formats`
   - `test_db_and_xcache`
   - `test_decoder_smoke`
4. `cmake --install` creates the expected package, including `DynamicMedia.exe`, `resources/defaults.ini`, documentation, and required runtime DLLs.
5. `dumpbin /dependents` completes and packaged `DynamicMedia.exe --self-check` succeeds with PATH restricted to System32.
6. `Dynamic-Media-Windows-x64.zip` is non-empty and the GitHub Actions artifact upload succeeds.

If configuration now succeeds but a later stage fails, record that as a distinct failure. Do not assume the generator change proves compilation, tests, linking, or packaging.

## Previous run: skipped stages

The original run failed at configuration. Build, tests, install, executable/DLL verification, runtime self-check, archive creation, and artifact upload were skipped. It provides no evidence about whether the native C source compiles or links.

## Secondary observation: dependency installation duration

The original run spent approximately 19 minutes installing vcpkg dependencies, and the installation completed successfully. This was not the cause of failure. Retain the declared FFmpeg, WebP, GIF, PNG, and SQLite dependencies; the existing binary cache should improve subsequent runs when warm.

## Status language

Use these exact distinctions in future updates:
- **Diagnosed:** root cause is supported by the original log.
- **Implemented:** Ninja generator correction is committed as `ec75d1d`.
- **CI-verified:** only after the new run passes all required build, test, install, runtime, archive, and upload checks.


## Latest Windows run: #17 — compilation succeeded, CTest failed

- **Run:** [46271425321](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321)
- **Commit:** [`05bd6080036ba9018039c33f998a6e7cb7a39f1b`](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b)
- **Toolchain:** Windows MSVC + Ninja.
- **Compile/link:** `DynamicMedia.exe`, native core/shared target and all five test executables compiled/linked successfully.
- **CTest:** 2/5 passed; `test_settings_and_layout` and `test_db_and_xcache` passed. Three failed as detailed below.

### Failure A — `test_paths_and_formats`

The test expects a POSIX-style `/tmp/clip.mp4` path to be absolute. The target is Windows-native and the path helper's absolute-path semantics are drive/UNC based. Recommendation: make the test's expectations platform-aware; retain explicit Windows drive-root and UNC coverage. Do not weaken Windows production path validation to accommodate a POSIX fixture.

### Failure B — `test_navigation_quicklook`

The breadcrumb test expects four segments for `/home/artist/clips`, another POSIX-style assumption in a Windows build. Recommendation: add Windows drive and UNC breadcrumb tests and compile/run POSIX-specific assertions only on POSIX.

### Failure C — `test_decoder_smoke`

The synthetic multi-frame APNG fixture is not returned as animated. Recommendation: verify fixture validity and `acTL` frame-count parsing, then inspect FFmpeg APNG demuxer/decoder availability and decoded frame count. Preserve the still-PNG fallback. Do not mark APNG complete until the test proves multiple frames and timing.

### Additional source-audit defect — GIF object lifetime

`native/src/dm_decoder.c` reads `gif->ImageCount` after `DGifCloseFile()`. The GIF object has already been released. Capture image count and other required metadata before closing, and ensure all cleanup paths close the decoder exactly once. Add valid/truncated/corrupt GIF regression cases.

### Downstream steps

CTest failure caused package/install, packaged executable self-check, ZIP creation and artifact upload to be skipped. The run proves successful Windows compilation/linking only; it is not a passing CI run and not a release verification.

See [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) for the feature audit and prioritized remediation plan.
