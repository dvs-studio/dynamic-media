# Build and Release Guide — Dynamic Media (Windows x64)

## Windows CI generator

The Windows workflow initializes the MSVC x64 compiler environment through ilammy/msvc-dev-cmd@v1. It also installs CMake and Ninja. The native CI configuration should use Ninja rather than asking CMake to discover a Visual Studio IDE instance.

From a clean build directory:

    if (Test-Path build) { Remove-Item build -Recurse -Force }
    cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=ninja -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_INSTALL_PREFIX="$PWD\package"
    cmake --build build --parallel
    $env:PATH = "$PWD\build\vcpkg_installed\x64-windows\bin;$env:PATH"
    ctest --test-dir build --output-on-failure
    cmake --install build --prefix package

Ninja is single-configuration, so set CMAKE_BUILD_TYPE=Release at configure time. Delete the build directory when changing generators because CMake caches the generator selection.

## Current CI blocker — 2026-11-29

The first Windows workflow run [#1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329) failed at Configure project. CMake reported:

    CMake Error at CMakeLists.txt:3 (project):
      Generator
        Visual Studio 17 2022
      could not find any instance of Visual Studio.

The log confirms MSVC setup succeeded and cl.exe reported version 19.52.37029 for x64. CMake 4.5.1 and Ninja were installed. vcpkg completed all requested dependency installations in approximately 19 minutes. CMake then failed because the workflow explicitly requested the Visual Studio 2022 generator, which it could not discover.

This is a CMake generator-discovery/configuration failure, not a C17 compile failure. No C source compilation began. The proposed correction is -G Ninja using the existing MSVC environment. Keep the strict C17 project definition and current vcpkg manifest/triplet.

**The workflow file has not yet been changed and this proposal has not been CI-verified.** Build, tests, installation, runtime self-check, archive creation, and artifact upload were skipped. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) for the exact run/job identifiers and verification checklist.

## Local prerequisites

- MSVC x64 compiler environment
- CMake 3.21+ and Ninja on PATH
- Git and vcpkg with VCPKG_ROOT set
- Dependencies declared in vcpkg.json

Initialize the MSVC x64 developer environment before invoking CMake/Ninja. Do not select the Visual Studio CMake generator unless CMake can discover the Visual Studio instance.

## Runtime data and Explorer integration

- .xcache database: %LOCALAPPDATA%\DynamicMedia\.xcache\xcache.db, or ./.xcache/ beside the executable when portable.flag is present.
- Clear thumbnails with the Clear .xcache command or DynamicMedia.exe --clear-cache.
- Explorer context-menu integration must remain scoped to HKCU.