# Implementation Status and Recommendations — Dynamic Media

**Audit date:** 2026-11-29  
**Repository:** [dvs-studio/dynamic-media](https://github.com/dvs-studio/dynamic-media)  
**Source revision audited:** [05bd6080036ba9018039c33f998a6e7cb7a39f1b](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b)  
**Windows CI run:** [Run #17](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321)

This document is the current source-audit and implementation-status record. It supersedes earlier handover statements that described the entire redesign as implemented and awaiting its first Windows build. The latest run has compiled the native application, but CTest failed; therefore this is not a release-ready or fully verified build.

## 1. Latest build result

The Windows MSVC/Ninja job successfully compiled and linked:

- `DynamicMedia.exe`
- The native shared/core library target
- All five test executables

CTest then reported **2 of 5 test suites passing**. The three failures were:

| Test suite | Observed result | Assessment |
|---|---|---|
| `test_paths_and_formats` | Failed | The test assumes POSIX `/tmp/...` paths are absolute while the target implementation is Windows-native. Likely a test portability/expectation defect; inspect the failing assertion and make its expected path semantics conditional by platform. |
| `test_navigation_quicklook` | Failed | The breadcrumb assertion expects POSIX `/home/artist/clips` semantics in a Windows run. Likely a platform-assumption defect; add explicit Windows drive and UNC assertions and keep POSIX cases conditional to POSIX builds. |
| `test_decoder_smoke` | Failed | The multi-frame APNG fixture was not reported as animated. Treat this as a decoder-path defect until proven otherwise; inspect FFmpeg demux/decode output and frame count. |
| `test_settings_and_layout` | Passed | This test suite passed in Run #17. |
| `test_db_and_xcache` | Passed | This test suite passed in Run #17. |

**Packaging and artifact upload were skipped** because CTest failed. The run therefore proves that the native targets compile/link under the workflow's Windows toolchain, but it does not prove the tests, install/package checks, runtime self-check, ZIP creation, or artifact upload pass.

## 2. Implemented and source-audited capabilities

The following are present in the audited source. Their presence is not the same as successful end-to-end desktop validation.

### Native desktop shell and navigation

- Native Win32/C17 desktop application remains separate from the React/Vite setup console.
- Folder tree, folder entries in the gallery, Back/Forward/Up/Home, breadcrumbs, editable address field, search, sorting and media filtering are implemented.
- Navigation history and folder-first sorting are present.
- Resizable/collapsible navigation and inspector panes, selection/metadata inspector, and keyboard navigation are present.

### Toolbar and settings

- Toolbar customization supports reorder, show/hide, separators, restore defaults, overflow and preview/apply workflow.
- Settings categories cover General, Appearance/Layout, Navigation, Gallery Previews, Quick Look, Toolbar, Cache, Explorer Integration, Shortcuts, Diagnostics and About.
- Settings use built-in/defaults.ini/SQLite precedence and category/all reset paths.
- The two relevant CTest suites passed in Run #17; still perform manual Windows UI, persistence-across-restart, DPI and reset-isolation checks.

### Painting and preview scheduling

- The native window uses a back buffer, suppresses background erase, and uses targeted invalidation for preview/card updates.
- Preview scheduling is bounded (four jobs, 128 MB budget), prioritizes selected/visible content, and rejects stale work using request/folder/path identity.
- Off-screen/inactive scheduling controls and timestamp-based playback handling are present.
- This is the right anti-flicker architecture, but visual smoothness, tearing, resizing, DPI changes and resource pressure have not yet been validated interactively on a Windows desktop.

### Quick Look

- Spacebar handoff for a selected file is implemented.
- The handoff uses a full absolute path and safe wide-character Windows process launching/argument quoting.
- Optional QuickLook/Bridge detection and configuration are present; the external utility is not a build dependency and must not be bundled by CI.
- Validate supported QuickLook distributions separately on a real Windows installation.

### Gallery media previews

- Video preview path is designed for the first five seconds, muted, with timestamp pacing and a final-frame hold.
- Animated WebP and GIF paths are present.
- APNG detection and a FFmpeg APNG decode attempt are present, but the APNG smoke test currently fails. APNG must be classified as **not yet working reliably**, not completed.
- Still PNG fallback exists.
- A source audit also found a GIF lifetime defect: `native/src/dm_decoder.c` reads `gif->ImageCount` after `DGifCloseFile()` has released the GIF object. Capture required metadata before close and ensure every exit path closes/frees resources exactly once.

## 3. Remaining gaps and recommendations

### P0 — Fix the current red CI run

1. **Make path tests platform-correct.** Do not change Windows path semantics to satisfy POSIX-only test fixtures. Add compile-time/platform-specific expected values and explicit Windows drive-root, nested path, UNC, separator and parent-path cases. Keep POSIX path cases on POSIX builds only.
2. **Make breadcrumb tests platform-correct.** Test drive paths such as `C:\\Users\\Artist\\Clips` and UNC paths on Windows. Assert the correct number and labels of ancestors for each platform.
3. **Repair APNG decode.** Confirm the synthetic fixture is a valid APNG, verify `acTL` parsing, verify the selected FFmpeg demuxer/decoder is available in the Windows build, and verify the decoder returns at least two composited frames with valid delays/PTS. Preserve the still-PNG libpng path. If the shipped FFmpeg build cannot reliably decode APNG, evaluate a small maintained decoder only after documenting its dependency and packaging cost.
4. **Fix GIF use-after-free.** Read `ImageCount` and any other needed fields before `DGifCloseFile()`; use a single cleanup path where practical. Add regression coverage for valid, truncated and corrupt GIFs.
5. Re-run the exact Windows workflow. Do not proceed to feature-completion claims until all five CTest suites pass.

### P1 — Complete media recognition and audio visualization

- JPEG/JPG is not currently detected by the audited media-kind logic. Add JPEG/JPG and a deliberate set of common still-image formats (for example BMP/TIFF where the chosen decoder supports them); test extension case-insensitivity and corrupt-file handling. Do not advertise formats that cannot be previewed or handed off correctly.
- Audio-only files need a visual representation, not an audio player. The project requirement is a lightweight, non-baked waveform/sample visualization with a hover/VU-style activity treatment. Keep it separate from video preview and do not add audio playback to the gallery.
- Clarify the authoritative media policy: animated GIF/WebP/APNG render directly; video previews are short, muted and cached according to the preview/cache policy; audio visualization is generated for display and is not a persistent baked video thumbnail.

### P1 — Reconcile cache location and behavior

The audited implementation currently places the cache at an application-level location by default:

- `%LOCALAPPDATA%\\DynamicMedia\\.xcache`
- Portable mode: `.xcache` beside the executable when `portable.flag` exists.

The prior product requirement called for a hidden **folder-local `.Xcache`** alongside the media folder, with these behaviors:

- Inspect an existing folder cache before generating anything.
- Bake only missing entries, stale entries, or entries whose relevant preview settings changed.
- Do not regenerate unchanged previews on every folder visit.
- On folder load, show a clear preparation/loading state when work is needed.
- Cancel returns the user to the previous folder immediately, but does not terminate already-started background baking.
- Store cache metadata safely and avoid modifying or deleting user media.

**Recommendation:** Do not silently change the current SQLite/cache layout. First document the intended ownership model and migration/compatibility rules. Prefer a per-media-folder hidden `.Xcache` only if the security, permissions, removable-drive and network-share behavior are explicitly designed. If the app-level SQLite database remains the authoritative index, document how folder-local generated files are indexed and cleaned up. Preserve bookmarks and settings when cache entries are purged.

### P2 — Add requested shell integrations

- **DJV image sequences:** add an optional “Open with DJV” action for detected image-sequence selections, with user-configurable executable path and safe argument construction. Keep DJV optional and never a CI requirement. Do not assume sequence naming or frame-rate without user-visible detection/confirmation.
- **Everything Search:** add an optional integration that can open or query Everything when installed. Detect availability; do not make it a required dependency.
- **Browse Location:** add a context action that opens the selected file's containing directory in Windows Explorer, with the file selected where supported. This is distinct from the optional Everything action.

These integrations were not found in the audited implementation.

## 4. Recommended implementation order

1. Correct the two Windows test expectation failures without weakening production path logic.
2. Fix APNG multi-frame decoding and GIF cleanup/use-after-free.
3. Re-run Run #17's workflow and require all five CTest suites to pass.
4. Perform hands-on Windows checks for navigation, toolbar customization, settings persistence, DPI, resize behavior, preview smoothness and Quick Look.
5. Complete JPEG/common still-image recognition and the non-baked audio visualization.
6. Decide and document the cache ownership/migration design before changing cache paths.
7. Implement optional DJV, Everything Search and Browse Location integrations.
8. Verify install, runtime self-check, package contents, portable ZIP and artifact upload.

## 5. Acceptance and reporting rules

Use these statuses consistently:

- **Implemented:** source code exists.
- **Unit-tested:** the relevant test passes on the named platform.
- **Windows-CI-verified:** the relevant Windows Actions job passes.
- **Manually verified:** the behavior has been exercised in the actual Windows desktop application.
- **Release verified:** compile, all tests, install, runtime self-check, package creation and artifact upload all pass.

Do not mark a feature complete solely because its source module or UI control exists. Do not call the application release-ready while any CTest suite fails or while package/artifact steps are skipped.

## 6. Audited source locations

- Main window and UI orchestration: `native/src/dm_main.c`
- Settings: `native/src/dm_settings.c`, `native/src/dm_dialogs.c`
- Navigation: `native/src/dm_navigation.c`
- Decoder: `native/src/dm_decoder.c`
- Preview scheduler: `native/src/dm_preview_scheduler.c`
- Quick Look: `native/src/dm_quicklook.c`
- Layout: `native/src/dm_ui_layout.c`
- Cache path selection: `native/src/dm_paths.c`
- Windows tests: `tests/`
- CI workflow: `.github/workflows/windows-build.yml`
