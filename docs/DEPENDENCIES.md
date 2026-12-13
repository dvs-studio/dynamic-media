# Dependencies & Runtime Packaging — Dynamic Media

## Compiler and build standard
- Language: ISO C17 (`CMAKE_C_STANDARD 17`, `CMAKE_C_STANDARD_REQUIRED ON`, `CMAKE_C_EXTENSIONS OFF`, `project(... LANGUAGES C)`).
- Windows compiler: MSVC x64 initialized by the Visual Studio developer environment.
- Selected CI generator: Ninja, using the initialized MSVC compiler environment. This avoids requiring CMake to discover a Visual Studio IDE instance when the workflow only needs the MSVC command-line toolchain.
- No C++ fallback: C++ language support is intentionally omitted from `CMakeLists.txt`.

## vcpkg manifest
- Triplet: `x64-windows`
- Pinned baseline: `504152f3f2a9fc3290c4214d05ff641be2c9b4c1`

| Port | Features | CMake discovery | Linked targets / variables | Purpose |
|---|---|---|---|---|
| ffmpeg | default-features: false, avcodec, avformat, swscale, swresample, zlib | find_package(FFMPEG REQUIRED) | FFMPEG_LIBRARIES | Video demuxing, decoding, BGRA scaling |
| libwebp | Default | find_package(WebP CONFIG REQUIRED) | WebP::webp, WebP::webpdemux | Static and animated WebP decoding |
| giflib | Default | find_package(GIF REQUIRED) | GIF::GIF | GIF frame compositing |
| libpng | Default | find_package(PNG REQUIRED) | PNG::PNG | PNG decoding and test generation |
| sqlite3 | Default | find_package(unofficial-sqlite3 CONFIG REQUIRED) | unofficial::sqlite3::sqlite3 | SQLite .xcache database |
| assimp | Default (`x64-windows`) | find_package(assimp CONFIG REQUIRED) | assimp::assimp (`DM_HAS_ASSIMP=1`) | C API (`<assimp/cimport.h>`) static `.3ds`/`.3mf`/`.dae` mesh import |

Explicit `"overrides"` pinned in `vcpkg.json` (preserving ABI/target compatibility under the updated registry baseline):

| Package | Version | Port Version | Reason |
|---|---|---|---|
| assimp | `6.0.4` | `2` | Retain pinned Assimp C API / transitive build compatibility |
| ffmpeg | `8.1.1` | `1` | Retain pinned FFmpeg decode/scale ABI |
| giflib | `6.1.3` | `0` | Retain pinned GIF decoder ABI |
| kubazip | `0.3.15` | `1` | Supersedes broken `0.3.7` upstream tarball hash |
| libpng | `1.6.58` | `0` | Retain pinned PNG decoder ABI |
| libwebp | `1.6.0` | `2` | Retain pinned WebP decoder ABI |
| minizip | `1.3.1` | `1` | Preserve `unofficial::minizip::minizip` CMake target expected by Assimp `6.0.4#2` |
| sqlite3 | `3.53.1` | `2` | Retain pinned SQLite `.xcache` ABI |

The FFmpeg vcpkg port is configured with --disable-autodetect. Its zlib feature explicitly adds --enable-zlib; omitting that feature adds --disable-zlib. The APNG decoder depends on this support. Run #31 diagnosed the demuxer/stream as present but the APNG decoder as missing. The manifest was corrected to enable zlib, and [Windows Run #32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125) passed the multi-frame APNG smoke test. Keep zlib enabled; do not remove it as an apparently unused dependency. `*assimp*.dll` is verified alongside FFmpeg/libpng/sqlite3 DLLs in the portable Windows package step.

## Windows system libraries
These are Windows SDK libraries and should remain system dependencies, not be copied into the portable package:
- user32 — Win32 windowing, messaging, timers, IPC
- gdi32 — GDI double-buffered rendering, DIB blitting, and font management
- comctl32 — Common Controls (`SysTreeView32`, DPI/Visual Styles)
- comdlg32 — File selection dialogs (`GetOpenFileNameW` for external QuickLook binary)
- shell32 — shell dialogs, notifications, `SHBrowseForFolderW`, command-line parsing
- ole32 — COM initialization
- advapi32 — HKCU registry operations

## Runtime packaging strategy
1. `InstallRequiredSystemLibraries` installs MSVC runtime redistributables into the package root.
2. CMake installs third-party Release DLLs from the vcpkg installed triplet bin directory beside `DynamicMedia.exe`, without copying unrelated Windows system DLLs.
3. `resources/defaults.ini` is installed under `package/resources/` with verified `gallery_preview_seconds=5` and `gallery_preview_muted=1`.
4. All 9 runtime-packaged docs (`DESKTOP_REDESIGN_IMPLEMENTATION.md`, `SETTINGS_MENU_SPEC.md`, `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md`, `WORKFLOW_UPDATE_REQUEST.md`, `GUI_RETOUCHING.md`, `AI_HANDOVER.md`, `BUILD_AND_RELEASE.md`, `DEPENDENCIES.md`, `AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`) are installed under `package/docs/`.
5. CI verifies required DLLs, packaged docs, `defaults.ini` gallery preview defaults, and runs the packaged executable `--self-check` with PATH restricted to System32.

## Generator and cache compatibility

The workflow now uses Ninja after MSVC environment setup. The selected configuration is Release at configure time because Ninja is single-configuration:

```powershell
if (Test-Path build) { Remove-Item build -Recurse -Force }
cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=ninja -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Delete an existing build directory before changing generators; a CMake cache cannot be reused across different generators. The workflow correction and package verification step are committed, while full Windows compilation and CTest results remain pending Windows CI verification. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md).

## APNG, expanded video discovery and optional QuickLook

- **APNG (`DM_MEDIA_APNG`)**: `dm_probe_png_is_apng` inspects PNG chunks for `acTL` (`num_frames > 1`) before `IDAT`. Animated APNG streams decode through the FFmpeg `apng` demuxer/decoder (`dm_decoder.c`) with presentation timestamps (`pts_ms`), while still PNGs use `libpng` (`DM_MEDIA_PNG`). `test_decoder_smoke` generates an in-test stored-deflate APNG fixture to exercise this path on Windows CI without adding an external APNG port.
- **Expanded Video Discovery & Probing**: `dm_paths.c` recognizes 29 candidate video extensions and `dm_probe_video_file` (`dm_decoder.c`) probes actual stream metadata via `avformat_open_input` / `avformat_find_stream_info` so audio-only or unsupported containers are never misclassified as video. Gallery previews decode silently up to `DM_GALLERY_PREVIEW_MAX_MS` (`5000` ms) with presentation-timestamp frame pacing (`AVRational ms_tb = { 1, 1000 }`).
- **Optional QuickLook (`dm_quicklook.c`)**: QuickLook is an optional external application, not a Dynamic Media build dependency and is never bundled or fetched in CI. Follows the official QuickLook file-manager integration specification:
  - https://github.com/QL-Win/QuickLook
  - https://github.com/QL-Win/QuickLook/wiki/Develop,-build-and-integrate#integrating-with-file-managers
  `dm_quicklook.c` supports configurable `Bridge.exe` / `QuickLook.exe` paths, prefers `Bridge.exe` under `Auto`, quotes file paths strictly for Windows `CommandLineToArgvW`, and passes only full absolute paths on Spacebar or toolbar invocation.



## Dependency and decoder status correction — 2026-11-29

The Windows Run #17 result means APNG decoding must not be treated as verified: `test_decoder_smoke` failed to recognize/decode the synthetic multi-frame APNG fixture as animated. First confirm the existing FFmpeg build's APNG demuxer/decoder behavior. Add a new dependency only if the shipped FFmpeg path cannot be made reliable and only after documenting licensing, vcpkg port, CMake target and runtime DLL implications.

A separate source audit found that the GIF path reads `gif->ImageCount` after `DGifCloseFile()`; this is an object-lifetime defect, not a missing dependency. Fix ownership/cleanup in source and add regression tests before considering GIF stable.

No new external dependency is recommended for the missing audio visualization or optional DJV/Everything integrations until their exact lightweight interface requirements are designed. QuickLook and DJV/Everything should remain optional user-installed integrations, not required CI dependencies.

## Verified APNG dependency — Windows CI Run #32 (2026-11-30)

The `ffmpeg` vcpkg feature list includes `zlib` alongside `avcodec`, `avformat`, `swscale` and `swresample`. This is required because the pinned FFmpeg port disables autodetection and conditionally builds APNG decoding with zlib support. The previous failure was a missing decoder registration, not a corrupt project path. Run #32 passed the two-frame APNG smoke test and all five CTest suites. Preserve this feature and keep the APNG regression test.

## Image sequence video export

FFmpeg is already a native dependency for decode/probe; in-process sequence encoding uses linked `libavformat`, `libavcodec`, `libswscale`, and `libswresample` with runtime capability probing (`dm_seq_probe_capabilities`) so only actually available muxers/encoders are offered. Encoding runs off the UI thread with `.Xcache/jobs` atomic staging and post-encode decode verification (`dm_seq_verify_output`).

## 3D Model Thumbnails, Shell Provider & Additional System Libraries (2026-12-02)

- **Vendored pure-C parsers (`third_party/`)**:
  - `third_party/cgltf/cgltf.h` (v1.15, MIT license): parses `.glb` and `.gltf` 2.0 scenes with strict asset URI path-containment (`dm_model_is_uri_safe`) and bounded geometry caps (`DM_MODEL_MAX_VERTICES`, `DM_MODEL_MAX_TRIANGLES`, `DM_MODEL_MAX_FILE_BYTES`).
  - `third_party/ufbx/ufbx.c/.h` (MIT / Unlicense): compiled as strict ISO C17 inside `dm_core` (with target-local warning suppression `-w` / `/w` on `ufbx.c` only) to parse `.fbx` and `.obj` meshes for CPU studio rasterization into cached `.xpng` thumbnails (`dm_model_thumb.c`).
- **Additional Win32 system libraries**:
  - `dwmapi`, `uxtheme` — documented DWM Solid/Mica/Acrylic/Tinted window attributes and Win32 visual styles.
  - `avrt` — MMCSS audio preview thread scheduling (`dm_audio_preview.c`).
  - `uuid` — COM GUID definitions for `IDropTarget`, `IDataObject`, `IThumbnailProvider`, and `IInitializeWithStream`.
  - `DynamicMediaThumbProvider.dll` (`native/src/dm_thumb_provider.c` + `.def`) additionally links `PNG::PNG`, `shlwapi`, `ole32`, `propsys`, and `uuid` and is installed beside `DynamicMedia.exe` in the portable package for optional HKCU-scoped Explorer `.xpng` thumbnail previews.
- **Install docs list (`CMakeLists.txt`)**: keeps the 9 runtime-packaged docs (`DESKTOP_REDESIGN_IMPLEMENTATION.md`, `SETTINGS_MENU_SPEC.md`, `WORKFLOW_UPDATE_REQUEST.md`, `GUI_RETOUCHING.md`, `AI_HANDOVER.md`, `BUILD_AND_RELEASE.md`, `DEPENDENCIES.md`, `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md`, `AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`) synchronized alongside `resources/` (`defaults.ini`, `icons/`, `branding/`, `viewer/`) and `DynamicMediaThumbProvider.dll`.
