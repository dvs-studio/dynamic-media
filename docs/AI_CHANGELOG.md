# AI Changelog — Dynamic Media

## 2026-11-29 — Windows CI generator diagnosis
- Inspected the first Windows x64 GitHub Actions run and its full job log.
- Confirmed MSVC setup and cl.exe availability, CMake/Ninja setup, vcpkg setup, and successful installation of all declared dependencies.
- Diagnosed the failure as CMake being unable to discover a Visual Studio instance for the explicitly requested Visual Studio 17 2022 generator.
- Recorded a proposed switch to the Ninja generator using the already-initialized MSVC environment, including clean-build-directory requirements.
- Added docs/BUILD_DIAGNOSTICS.md and strengthened AGENTS.md, build, dependency, and handover instructions.
- **Status:** documentation and diagnosis only. The workflow and native source have not been changed; no native compilation, tests, install, self-check, or release artifact has yet been verified.

## 2026-11-28 — Initial C17 Engine, Live Watcher, .xcache DB, & Windows CI/CD
- **Architecture**: Built native Win32 C17 application (native/src/dm_main.c + dm_core static library) enforcing strict ISO C17 with zero C++ fallback.
- **Media Decoders**: Integrated FFmpeg (avformat, avcodec, swscale), libwebp (WebPAnimDecoder via webpdemux), giflib (full GCE disposal/transparency compositing), and libpng (native/src/dm_decoder.c).
- **Low-Lag Live In-Place Reload**: Added overlapped ReadDirectoryChangesW directory watcher (native/src/dm_watcher.c) that invalidates changed .xcache entries and refreshes thumbnails/preview frames automatically.
- **SQLite .xcache & Bookmarks Homepage**: Implemented native/src/dm_db.c managing bookmarks, thumbnails, and app_settings tables in xcache.db, plus atomic dm_db_clear_all_thumbnails disk purge and VACUUM.
- **Windows Explorer Context Menu**: Implemented user-scoped HKCU shell verb registration (native/src/dm_shell.c) and --bookmark WM_COPYDATA IPC.
- **Build, Tests, & CI/CD**: Created vcpkg.json, root CMakeLists.txt, resources, three CTest suites in tests/, .github/workflows/windows-build.yml, AGENTS.md, and docs/*.
- **Companion Web Console**: Built interactive GitHub Export & CI/CD dashboard in src/App.tsx for previewing repository setup and architecture in AI Studio.
