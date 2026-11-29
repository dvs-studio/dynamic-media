# AI Handover Guide — Dynamic Media

## Repository layout and dual-target structure
- Native C17 Windows application: native/, resources/, tests/, CMakeLists.txt, and vcpkg.json. Windows x64 CI builds and packages this target.
- Web setup console: src/, index.html, package.json, and vite.config.ts. This is a separate React/Vite target; passing its npm checks does not verify the native Windows executable.

## Core engineering rules
1. Keep the native project strict ISO C17: project(DynamicMedia VERSION 1.0.0 LANGUAGES C), CMAKE_C_STANDARD 17, required standard, and extensions disabled. Never add C++ as a fallback.
2. Keep vcpkg.json, CMake package discovery, linked targets, and runtime DLL packaging synchronized. Verify ports/features against vcpkg before adding dependencies.
3. Preserve SQLite .xcache tracking. Clearing thumbnails must not leave orphan files or stale rows.
4. Keep Explorer shell integration scoped to HKCU.
5. Preserve the Windows-native media workspace architecture and keep the web setup console separate.
6. Read [AGENTS.md](../AGENTS.md), [BUILD_AND_RELEASE.md](BUILD_AND_RELEASE.md), [DEPENDENCIES.md](DEPENDENCIES.md), and [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) before build-system changes.

## Windows build toolchain
The GitHub Actions workflow initializes MSVC x64 using ilammy/msvc-dev-cmd@v1. The log proved cl.exe is available, but CMake could not discover a Visual Studio IDE instance for the explicitly selected Visual Studio 17 2022 generator.
Use Ninja with the initialized MSVC environment in CI. Ninja is already installed by the CMake setup action. Configure a clean build tree with -G Ninja, -DCMAKE_MAKE_PROGRAM=ninja, -DCMAKE_BUILD_TYPE=Release, the existing vcpkg toolchain, and x64-windows triplet. Remove build/ before switching generators because CMake caches the generator selection.

## Current verification status — 2026-11-29
The first Windows CI run [#1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329) failed at CMake configuration: the Visual Studio 17 2022 generator could not find any instance of Visual Studio.
MSVC setup, compiler availability, CMake setup, vcpkg setup, and all declared dependency installations succeeded. The run did not reach C compilation. Build, CTest, install, runtime self-check, release ZIP creation, and artifact upload were skipped.
The Ninja change is a proposed remedy only. The workflow has not yet been modified and a new successful CI run is required before claiming the native app compiles or packages. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) for the full diagnosis and verification checklist.

## Required acceptance checks after the fix
- CMake configures using Ninja and detects MSVC as the C compiler.
- dm_core, DynamicMedia.exe, and all three test targets compile and link.
- test_paths_and_formats, test_db_and_xcache, and test_decoder_smoke pass under CTest.
- Install contains the executable, defaults resource, docs, MSVC runtime and required vcpkg DLLs.
- dumpbin /dependents completes and packaged DynamicMedia.exe --self-check succeeds with PATH restricted to System32.
- The portable ZIP is non-empty and is uploaded as Dynamic-Media-Windows-x64.
Record actual results in docs/AI_CHANGELOG.md and docs/BUILD_DIAGNOSTICS.md. Do not report a proposed fix as a verified fix.
