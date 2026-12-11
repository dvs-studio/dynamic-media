## Native Windows Closeout Implementation (WP1–WP8) — 2026-12-11

Implemented across `native/`, `tests/`, `resources/`, `vcpkg.json`, `CMakeLists.txt`, and `.github/workflows/windows-build.yml`:
- **Windows 11/10 DWM Chrome & Live Settings Repaint (`dm_theme.c`, `dm_dialogs.c`, `dm_main.c`)**: Palette-derived caption, title text (>= 4.5:1 WCAG contrast), and active/inactive border colors applied via `dwmapi` on window create, `WM_ACTIVATE`, and live theme switches across Main, Splash, Sequence Export, Conflict, and Settings windows, with Windows 10 native fallback and recursive descendant font/brush invalidation + `0xD350` status timer isolation.
- **Geometry-First 3D Thumbnails & Cache v2 (`dm_model_thumb.c`, `dm_db.c`, `dm_paths.c`)**: Upgraded `DM_MODEL_THUMB_VERSION = 2` cache tracking (`renderer_source`, `thumb_kind`, `action_index`, `sample_time_ms`, `diag_summary`, `user_override` preservation), full glTF/GLB (`TRIANGLES`/`STRIP`/`FAN`/`LINES`/`POINTS`/bounds + Draco/meshopt diagnostics + URI containment), ASCII & binary little/big-endian & points-only PLY, Assimp C API (`assimp::assimp`, `DM_HAS_ASSIMP`) for `.3ds`/`.3mf`/`.dae`, Blender worker for `.usd`/`.usdz`, safe 3-tier `.ma` (swatch PNG/IFF -> isolated `mayapy.exe` -> procedural zero-eval approx), and `.bvh` skeleton reference stills.
- **Built-in | Blender Toggle, Shell Probe & Settings (`dm_settings.c`, `dm_shell_thumbs.c`, `dm_dialogs.c`, `dm_main.c`)**: Inspector `[Built-in | Blender]` per-file override toggle, `models.default_renderer` & `models.prefer_shell_thumbnail` settings with strict `SIIGBF_THUMBNAILONLY` real-thumbnail probing (no icon fallback), and isolated temp-job Blender execution.
- **Skeleton Inspection, Explicit Animation Opt-in & Bone Presenter (`dm_model_anim.c`, `dm_bone_presenter.c`, `resources/viewer/index.html`)**: FBX/glTF/BVH skeleton/clip inspection and FK pose evaluation, zero gallery autoplay, Inspector `Enable animation` opt-in + Clip picker + `Bake Pose` (`.xpng`), modal Win32 `Bone Presenter` (3D orbit/pan/zoom, Play/Pause, Loop, Speed, timeline scrubber, Bake Pose), and zero-network `Full Preview` / `Open With...` dispatch.
- **Verification Status**: Pure-C17 test suites (`test_settings_and_layout`, `test_navigation_quicklook`, `test_paths_and_formats`) and a Linux C17 `dm_model_anim` + `dm_bone_presenter` check compile and pass under `gcc -std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined` on Linux. Full MSVC x64 + Ninja + vcpkg (`assimp`) compilation, all 6 CTest targets (`test_model_geometry`, `test_db_and_xcache`, `test_decoder_smoke`), `--self-check`, packaging, and manual Windows 10/11 desktop acceptance await the next GitHub Actions Windows push run.

## Native Windows follow-up — 2026-12-11

The Windows interaction update now also:
- Prefers the main QuickLook.exe host in Automatic mode, using Bridge only as a fallback, and passes non-video paths through the same generic QuickLook handoff.
- Routes Spacebar QuickLook from any non-text child focus inside the app, while preserving normal typing in the address and search fields.
- Requests extended Windows Shell context-menu verbs in addition to the standard verbs.
- Fixes audio-loop persistence by including `audio.preview_loop` in the settings store's load-key list. The inspector's loop and hover-delay settings now survive application restart as well as applying during the current session.

The current branch is awaiting a fresh Windows Actions run after this follow-up. FTP remains an AI Studio-owned integration; Dynamic Media does not implement FTP networking or streaming.


## Native Windows interaction and media-preview update — 2026-12-10

The current native engineering change adds the following behaviours (Windows CI is the acceptance gate for this batch):

- **Double-click / Enter:** open selected files with the Windows default file association. Folders continue to navigate inside Dynamic Media.
- **Space:** send the selected non-folder file path to QuickLook/Bridge, independent of the app's media-kind classification. QuickLook's own installed plugins determine which formats it can render.
- **Right-click:** compose the real Windows Shell `IContextMenu` with Dynamic Media actions such as QuickLook, Open with, Reveal, DJV and model-thumbnail commands.
- **Audio Inspector:** drag-adjustable hover delay (100–2000 ms), persistent Loop toggle and Play/Stop control. Settings apply immediately and are saved; audio can loop until the pointer leaves or playback is stopped.
- **Navigation:** internal Quick Access home participates in Back/Forward history. A dedicated Windows Quick Access row opens Explorer's `shell:QuickAccess` namespace (with `shell:Home` fallback).
- **3D thumbnails:** the geometry-only rasterizer supports existing GLB/glTF, FBX and OBJ plus binary/ASCII STL and ASCII PLY. Texture/material data is optional for the thumbnail path; unsupported or missing materials use a neutral studio material.
- **Settings dialog:** its own panel timer refreshes dynamic cache/appearance status labels without rebuilding the main application or discarding the current page's edits.

FTP is intentionally not implemented in this native change. See [AI Studio FTP integration contract](docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md): AI Studio owns FTP authentication, enumeration, streaming and local preview-cache baking.


# Dynamic Media

A low-lag native **Windows x64** media browser and studio workspace written in **strict ISO C17 and Win32** (zero C++). Built for fast folder browsing, viewport-focused animated previews, persistent `.Xcache` thumbnail and video caching, audio waveform auditioning, 3D model thumbnail generation, image sequence rendering, and seamless Windows Shell integration.

> A separate browser-based repository/CI setup console lives under [`src/`](src/) (`React` + `Vite`) and is independent of the native Windows binary (`DynamicMedia.exe`).

---

## Key Features

- **Native Win32 Workspace**: Strict C17 Win32 UI with Per-Monitor V2 DPI scaling, collapsible navigation tree and metadata inspector panes, Quick Access bookmarks home, breadcrumb/editable location bar, live search, sorting/filtering, and a non-blocking startup splash screen.
- **Viewport-Focused Animated Previews**: Smooth muted five-second previews (`MP4`, `MOV`, `MKV`, `WEBM`, `AVI`, etc.) plus animated `GIF`, `WebP`, and `APNG` with tiered focus scheduling (`HOT` viewport + one `WARM` row ahead), adaptive degradation under tight memory budgets, and `Source` / `Loop` / `Infinite` / `Off` repeat modes.
- **Folder-Local `.Xcache` SQLite & Compressed Video Cache**: Stores per-folder hidden `.Xcache\xcache.db` (`FILE_ATTRIBUTE_HIDDEN` on Windows, with automatic fallback to `%LOCALAPPDATA%\DynamicMedia\.xcache` or portable `.xcache` for read-only folders), incremental baking for missing/stale items, optional compact `.mkv` preview clips (`Economy`, `Balanced`, `High`, or custom FPS/pixel cap), cancelable banner, and LRU pruning.
- **Sharp Stills & Alpha-Safe PNG Resampling**: Supports `PNG`, `APNG`, `JPEG`, `BMP`, and `TIFF` with premultiplied-alpha area downsampling and bilinear upscaling (`resampler_ver = 2`), backdrop alpha compositing (preventing transparent halo/cyan bleed), and a 2-slot 32 MiB on-demand Inspector still cache.
- **Audio Waveforms & Hover Audition**: Generates non-baked 48-bin PCM waveforms and animated L/R VU bars (`MP3`, `WAV`, `FLAC`, `OGG`, `OPUS`, `AAC`, `M4A`, `WMA`, `AIFF`) with hover/click FFmpeg + WASAPI playback (`300 ms` default dwell, `30%` default gain, `100 ms` stop fade).
- **Other Files & Shell Thumbnail Fallback**: Optional `Show Other Files` view classifies non-media files (`DM_MEDIA_OTHER`) and extracts Windows Shell thumbnails/icons safely alongside extension badges.
- **3D Model Thumbnails & Explorer Provider**: Built-in CPU rasterizer for `.glb`, `.gltf`, `.fbx`, and `.obj` (powered by vendored C libraries `cgltf` and `ufbx`) producing cached `.xpng` studio thumbnails with right-click custom PNG overrides, plus an optional HKCU-registered Windows Explorer `IThumbnailProvider` DLL (`DynamicMediaThumbProvider.dll`).
- **Image Sequence to Video Export**: Right-click any numbered image sequence or multi-selection (`Render Image Sequence to Video...`) to inspect gaps/mixed resolutions, configure Simplified presets (`Balanced MP4`, `HQ MP4`, `Compact WebM`, `Intermediate`) or Manual codec/sizing (`Contain`/`Cover`/`Stretch`), mux optional audio, and encode in-process via FFmpeg with background progress, cancel, `.Xcache/jobs` atomic staging, and output verification.
- **Bidirectional OLE Drag & Drop & External Tools**:
  - Drag files/folders **into** the gallery to navigate, select, pin bookmarks, or perform real async **Copy** / **Move** (`Shift`) with conflict prompts (`Overwrite`, `Skip`, `Rename`, `Cancel`) and `.Xcache`/self-drop protection.
  - Drag single or multiple selected files **out** into external apps via native Unicode `CF_HDROP`.
  - **QuickLook** (`Space`), **Show in File Explorer** (`Ctrl+Click` or context menu), **DJV** image-sequence launch, **Everything Search**, and optional HKCU Explorer folder context menu (`Open in Dynamic Media` / `Bookmark`).
- **Semantic Themes & DWM Materials**: Five curated theme presets (`Graphite Studio`, `Arctic Slate`, `Carbon Cyan`, `Forest Night`, `Warm Sand`), full custom HEX palette editor with WCAG contrast checking, configurable fonts (`90%–130%`), and Solid / Mica / Acrylic / Tinted DWM window backdrops with immediate child-control theme refresh.

---

## Requirements & Dependencies

- **OS**: Windows 10/11 x64
- **Toolchain**: Visual Studio 2022 / MSVC 2022 (`cl.exe`, C17), CMake `>= 3.21`, Ninja, `vcpkg` (`x64-windows` triplet, manifest mode)
- **vcpkg Dependencies** (`vcpkg.json`):
  - `ffmpeg[avcodec,avformat,swscale,swresample,zlib]`
  - `libwebp` (`webp`, `webpdemux`)
  - `giflib`
  - `libpng`
  - `sqlite3`
- **Vendored C Single/Pair Libraries** (`third_party/`):
  - `cgltf` v1.15 (glTF 2.0 / GLB, MIT)
  - `ufbx` (FBX / OBJ, MIT / Unlicense)

---

## Building on Windows x64

From an **x64 Native Tools Command Prompt for VS 2022** (or any PowerShell session with MSVC initialized and `VCPKG_ROOT` set):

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

Verify the standalone portable package with `PATH` restricted to `C:\Windows\System32`:

```powershell
& .\package\DynamicMedia.exe --self-check
```

---

## Running the Companion Web Console (Optional)

```bash
npm install
npm run dev
```

---

## Project Structure

```text
native/
  include/        Strict ISO C17 public headers (dm_*.h)
  src/            Native Win32 UI, decoders, cache DB, audio, OLE D&D, 3D & sequence export
tests/            5 CTest suites (paths, navigation/D&D, settings/layout, SQLite DB, decoders/3D/seq)
third_party/      Vendored C parsers (cgltf, ufbx)
resources/        defaults.ini, app manifest, Win32 RC script, branding & icon assets
docs/             Architecture, CI diagnostics, dependencies, settings & feature specs
src/              Separate React/Vite setup & inspection console
```

---

## Verification & Status

- **Baseline CI**: Windows x64 Run #32 verified the baseline CMake/Ninja/vcpkg build, 5/5 CTest suites, `--self-check`, and portable ZIP packaging.
- **Post-baseline Native Expansion**: Subsequent C17 features (tiered HOT/WARM playback, persistent compressed video preview cache, 300 ms audio dwell, immediate theme propagation, Other Files shell thumbnails, async OLE Copy/Move transfers, CPU 3D model `.xpng` thumbnails + COM provider DLL, and FFmpeg image-sequence export) plus expanded C17 unit tests pass strict `-std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined` checks for pure-C17 suites on Linux and await a fresh GitHub Actions Windows x64 push run and interactive Windows desktop verification.

---

## Documentation

- [docs/BUILD_AND_RELEASE.md](docs/BUILD_AND_RELEASE.md) — Build, test, packaging, and release verification steps
- [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) — vcpkg manifest, system libraries, and vendored parsers
- [docs/SETTINGS_MENU_SPEC.md](docs/SETTINGS_MENU_SPEC.md) — Settings schema, defaults precedence, and persistence keys
- [docs/GUI_RETOUCHING.md](docs/GUI_RETOUCHING.md) — Win32 styling tokens, layout metrics, and UI interaction guide
- [docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) — Source-audited status and CI boundary


## Windows build status — 2026-12-03

Windows x64 CI [Run #78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349) passed for commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`: native MSVC compile/link, all five CTest suites, install, runtime dependency/self-check, packaged docs/defaults verification, portable ZIP creation and artifact upload. The portable artifact is `Dynamic-Media-Windows-x64`. Manual Windows desktop, DPI and user acceptance checks remain pending. See [docs/BUILD_DIAGNOSTICS.md](docs/BUILD_DIAGNOSTICS.md).


## AI Studio handoff — 2026-12-11

A source-audited handoff now records three outstanding native Windows tasks: bind the selected palette to Windows 11 title-bar/border/text colours (with a Windows 10 fallback decision), make the Settings dialogue repaint every affected child control automatically, and harden geometry-first 3D thumbnails for valid GLB/glTF and related files. The requested result is a fast mesh-shape preview even when material/texture data is unavailable; full PBR rendering is not required. See [AI Studio Theme, Model Preview & Settings Refresh Handoff](docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md). These are documented tasks, not claimed fixes.
