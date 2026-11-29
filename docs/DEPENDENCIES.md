# Dependencies & Runtime Packaging — Dynamic Media

## 1. Compiler & Build Standard

- **Language Standard**: ISO **C17** (`CMAKE_C_STANDARD 17`, `CMAKE_C_STANDARD_REQUIRED ON`, `CMAKE_C_EXTENSIONS OFF`, `project(... LANGUAGES C)`).
- **No C++ Fallback**: C++ language support is intentionally omitted from `CMakeLists.txt`.

---

## 2. vcpkg Manifest (`vcpkg.json`)

- **Triplet**: `x64-windows`
- **Pinned Baseline**: `b4097dd14b05a86289e1eaa20387e09d16c7bb36`

| Port | Features | CMake Discovery | Linked Targets / Variables | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `ffmpeg` | `default-features: false`, `avcodec`, `avformat`, `swscale`, `swresample` | `find_package(FFMPEG REQUIRED)` | `${FFMPEG_LIBRARIES}` | Video demuxing, decoding, and BGRA scaling |
| `libwebp` | Default (`libwebpmux`, `nearlossless`, `simd`) | `find_package(WebP CONFIG REQUIRED)` | `WebP::webp`, `WebP::webpdemux` | Static & animated WebP decoding |
| `giflib` | Default | `find_package(GIF REQUIRED)` | `GIF::GIF` | Static & animated GIF frame compositing |
| `libpng` | Default (pulls `zlib`) | `find_package(PNG REQUIRED)` | `PNG::PNG` | PNG RGBA/BGRA decoding & test generation |
| `sqlite3` | Default | `find_package(unofficial-sqlite3 CONFIG REQUIRED)` | `unofficial::sqlite3::sqlite3` | `.xcache/xcache.db` bookmarks & thumbnail index |

---

## 3. Windows System Libraries (SDK)

Linked dynamically against standard Windows x64 system DLLs (never copied into `package/`):

- `user32` — Win32 windowing, messaging, timers, `WM_COPYDATA` single-instance IPC
- `gdi32` — `StretchDIBits` / `DIBSection` rendering and font management
- `comctl32` — Common Controls v6 buttons and UI styling
- `shell32` — `SHBrowseForFolderW`, `SHChangeNotify`, `CommandLineToArgvW`
- `ole32` — COM initialization (`CoInitializeEx`) for shell folder dialogs
- `advapi32` — User-scoped `HKCU` registry operations for Explorer context menu

---

## 4. Runtime Packaging Strategy

1. `InstallRequiredSystemLibraries` installs MSVC C runtime redistributables (`vcruntime140.dll`, etc.) into the package root.
2. `CMakeLists.txt` installs all Release third-party DLLs from `${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin/*.dll` directly beside `DynamicMedia.exe` without copying Windows system DLLs.
3. `resources/defaults.ini` is installed into `package/resources/`.
4. `docs/BUILD_AND_RELEASE.md` and `docs/DEPENDENCIES.md` are installed into `package/docs/`.
