# Windows CI Build Diagnostics — Dynamic Media

**Current status:** Open — root cause confirmed; workflow correction proposed, not yet applied or CI-verified  
**Last inspected:** 2026-11-29  
**Branch:** `main`

## Failed run

- **Workflow:** Dynamic Media - Windows Build
- **Run:** [GitHub Actions run #1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329)
- **Run ID:** `46256502329`
- **Commit:** `5ce048b9a79506292ea4855e10e0dba3882303ee` (`feat: scaffold Dynamic Media React application`)
- **Job:** Build Dynamic Media (Windows x64)
- **Job ID:** `141326202724`
- **Failed step:** `Configure project` (step 8)
- **Workflow file:** `.github/workflows/windows-build.yml`
- **CMake file:** `CMakeLists.txt`, project declaration at line 3

## Exact failure

The job log reports:

```text
CMake Error at CMakeLists.txt:3 (project):
  Generator

    Visual Studio 17 2022

  could not find any instance of Visual Studio.

-- Configuring incomplete, errors occurred!
```

The workflow's configure command explicitly selects:

```powershell
-G "Visual Studio 17 2022"
-A x64
```

## Root cause classification

This is a **CMake generator / Visual Studio instance discovery failure during CMake configuration**. It is not yet a C17 compiler error, linker error, or application-source compile failure.

The log establishes the following:

- The runner checked out the repository successfully.
- The MSVC environment setup step completed successfully.
- The compiler verification step invoked `cl.exe`, which reported Microsoft C/C++ Optimizing Compiler version `19.52.37029` for x64.
- CMake 4.5.1 and Ninja were installed by the CMake setup action.
- The vcpkg environment and pinned baseline handling completed.
- vcpkg reports: `All requested installations completed successfully in: 19 min`.
- CMake then rejected the requested `Visual Studio 17 2022` generator because it could not find a Visual Studio instance.

The presence of `cl.exe` in PATH is not the same as CMake being able to discover a Visual Studio installation for the Visual Studio project generator. The current workflow initializes the compiler environment through `ilammy/msvc-dev-cmd@v1`, but then asks CMake to discover a Visual Studio IDE instance independently. That combination is brittle on this runner.

## Proposed minimal correction

Use the Ninja generator with the already-initialized MSVC compiler environment. The workflow's CMake setup step already installs Ninja and adds it to PATH, and the MSVC setup step makes the x64 compiler environment available. Ninja does not require CMake to discover a Visual Studio IDE instance.

Replace the current configure command in `.github/workflows/windows-build.yml`:

```powershell
cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON `
  -DCMAKE_INSTALL_PREFIX="${{ github.workspace }}\\package"
```

with:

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
  -DCMAKE_INSTALL_PREFIX="${{ github.workspace }}\\package"
```

Keep the existing MSVC environment setup, vcpkg manifest/baseline, triplet, CMake toolchain file, and strict C17 settings. Do not change `project(... LANGUAGES C)` to C++, and do not change the dependency versions to work around this generator error.

### Why delete the build directory?

CMake stores the selected generator in `CMakeCache.txt`. If an existing build tree was configured with the Visual Studio generator, attempting to reuse it with Ninja will produce a generator-mismatch error. Deleting `build/` before configuration guarantees a clean generator selection. This is safe for the CI workspace, where build outputs are disposable.

### Ninja configuration notes

Ninja is a single-configuration generator. Keep `-DCMAKE_BUILD_TYPE=Release` at configure time. Existing `cmake --build build --config Release` and `ctest -C Release` commands are accepted by CMake/CTest but the Release configuration is selected by `CMAKE_BUILD_TYPE` for Ninja. They may be simplified to `cmake --build build --parallel` and `ctest --test-dir build --output-on-failure`.

## What did not run

The workflow job's step summary shows:

| Step | Result |
|---|---|
| Checkout, MSVC setup, CMake setup, vcpkg setup, configuration verification | Passed |
| Configure project | Failed |
| Build application | Skipped |
| Run automated tests | Skipped |
| Install application | Skipped |
| Verify executable, DLLs, and self-check | Skipped |
| Create portable release archive | Skipped |
| Upload Windows build artifact | Skipped |

Therefore this run provides no evidence that the C17 translation units compile, link, or pass tests. It also provides no release executable or ZIP artifact.

## Follow-up verification after applying the workflow correction

1. Trigger the Windows workflow on the updated commit.
2. Confirm CMake identifies the C compiler as MSVC and successfully generates a Ninja build.
3. Confirm `dm_core`, `DynamicMedia.exe`, and all three test executables compile and link.
4. Confirm all CTest cases pass:
   - `test_paths_and_formats`
   - `test_db_and_xcache`
   - `test_decoder_smoke`
5. Confirm `cmake --install` creates `package/DynamicMedia.exe`, `package/resources/defaults.ini`, documentation, MSVC runtime files, and the required vcpkg runtime DLLs.
6. Confirm `dumpbin /dependents` and packaged `DynamicMedia.exe --self-check` succeed with PATH restricted to `%SystemRoot%\\System32;%SystemRoot%`.
7. Confirm `Dynamic-Media-Windows-x64.zip` is non-empty and the GitHub Actions artifact upload succeeds.

If Ninja configuration then reveals a separate missing CMake package, target, compiler, or linker issue, record it as a new diagnostic. Do not assume the generator correction proves the entire application builds.

## Secondary observation: dependency installation duration

The log reports approximately 19 minutes for vcpkg dependency installation on this first run. This is not the failure cause: all requested installations completed. The workflow's binary cache should help subsequent runs, but the first-run cost is expected when the cache is cold. Do not remove required FFmpeg/WebP/GIF/PNG/SQLite dependencies merely to shorten this run.

## Scope and truthfulness

This report records the diagnosis and proposed workflow change. It does **not** change `.github/workflows/windows-build.yml` or application source code. Do not mark the issue resolved until the Ninja-based workflow completes compilation, tests, installation, runtime self-check, and artifact upload successfully.
