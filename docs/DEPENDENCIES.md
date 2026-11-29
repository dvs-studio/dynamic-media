# Dependencies & Runtime Packaging — Dynamic Media

## Compiler and build standard
- Language: ISO C17 (`CMAKE_C_STANDARD 17`, `CMAKE_C_STANDARD_REQUIRED ON`, `CMAKE_C_EXTENSIONS OFF`, `project(... LANGUAGES C)`).
- Windows compiler: MSVC x64 initialized by the Visual Studio developer environment.
- Selected CI generator: Ninja, using the initialized MSVC compiler environment. This avoids requiring CMake to discover a Visual Studio IDE instance when the workflow only needs the MSVC command-line toolchain.
- No C++ fallback: C++ language support is intentionally omitted from `CMakeLists.txt`.

## vcpkg manifest
- Triplet: `x64-windows`
- Pinned baseline: `b4097dd14b05a86289e1eaa20387e09d16c7bb36`

| Port | Features | CMake discovery | Linked targets / variables | Purpose |
|---|---|---|---|---|
| ffmpeg | default-features: false, avcodec, avformat, swscale, swresample | find_package(FFMPEG REQUIRED) | FFMPEG_LIBRARIES | Video demuxing, decoding, BGRA scaling |
| libwebp | Default | find_package(WebP CONFIG REQUIRED) | WebP::webp, WebP::webpdemux | Static and animated WebP decoding |
| giflib | Default | find_package(GIF REQUIRED) | GIF::GIF | GIF frame compositing |
| libpng | Default | find_package(PNG REQUIRED) | PNG::PNG | PNG decoding and test generation |
| sqlite3 | Default | find_package(unofficial-sqlite3 CONFIG REQUIRED) | unofficial::sqlite3::sqlite3 | SQLite .xcache database |

The first CI run confirms that vcpkg completed installation of the declared dependencies. That does not prove CMake package discovery, native linking, or runtime packaging: configuration stopped at generator selection before those stages.

## Windows system libraries
These are Windows SDK libraries and should remain system dependencies, not be copied into the portable package:
- user32 — Win32 windowing, messaging, timers, IPC
- gdi32 — GDI rendering and font management
- comctl32 — Common Controls
- shell32 — shell dialogs, notifications, command-line parsing
- ole32 — COM initialization
- advapi32 — HKCU registry operations

## Runtime packaging strategy
1. InstallRequiredSystemLibraries installs MSVC runtime redistributables into the package root.
2. CMake installs third-party Release DLLs from the vcpkg installed triplet bin directory beside DynamicMedia.exe, without copying unrelated Windows system DLLs.
3. `resources/defaults.ini` is installed under `package/resources/`.
4. `docs/BUILD_AND_RELEASE.md` and `docs/DEPENDENCIES.md` are installed under `package/docs/`.
5. CI verifies required DLLs and runs the packaged executable self-check with PATH restricted to System32.

## Generator and cache compatibility

The workflow now uses Ninja after MSVC environment setup. The selected configuration is Release at configure time because Ninja is single-configuration:

```powershell
if (Test-Path build) { Remove-Item build -Recurse -Force }
cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=ninja -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Delete an existing build directory before changing generators; a CMake cache cannot be reused across different generators. The workflow correction is committed, but the new configuration and downstream stages still require successful Windows CI verification. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).
