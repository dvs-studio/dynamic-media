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

For the planned native UI/media changes, read DESKTOP_REDESIGN_IMPLEMENTATION.md, SETTINGS_MENU_SPEC.md and WORKFLOW_UPDATE_REQUEST.md.

Register new native tests through CMake add_test entries. The existing workflow CTest step already runs all registered tests; do not create a replacement workflow. Required coverage includes APNG versus still PNG, video probing and timestamps, five-second silent preview boundaries, stale worker rejection, folder navigation, QuickLook path quoting, settings persistence/reset and toolbar layout.

Update the CMake install rules to include the three new specifications and the relevant GUI/AI handover documents in package/docs. Continue installing resources/defaults.ini. Add only the focused package-content PowerShell check in WORKFLOW_UPDATE_REQUEST.md. Only assert new defaults values after the defaults loader and values are implemented together.

QuickLook remains optional and must not be required on CI. Preserve MSVC x64 + Ninja + vcpkg, the native C17 checks, executable self-check, ZIP packaging and existing artifact upload. A web-console build is not proof that the native application passed.
