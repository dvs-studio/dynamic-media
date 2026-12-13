## Follow-up to dependency repair — 2026-12-13

The first manifest repair commit `16dd04044c9d9679eb662fc65e49b82d3333e8a7` corrected the `kubazip 0.3.7` archive-hash failure by moving to the registry commit that updated kubazip to `0.3.15#1`. Its Windows run [#115](https://github.com/dvs-studio/dynamic-media/actions/runs/49054134495) passed kubazip installation but then failed while configuring the pinned Assimp 6.0.4 port: Assimp expected CMake target `unofficial::minizip::minizip`, while the newer baseline had resolved Minizip 1.4 with a changed target contract.

The manifest was therefore refined in commit `09a0d7ccca8cbfaef0ff397810142371c3a28705` to add explicit override `minizip 1.3.1#1`, retaining compatibility with the current Assimp 6.0.4#2 pin. It continues to pin the existing direct FFmpeg, WebP, GIF, PNG and SQLite versions rather than taking an uncontrolled upgrade. No native application source has been changed in this dependency repair.

**Current verification:** Windows run [#119](https://github.com/dvs-studio/dynamic-media/actions/runs/49054416327), commit `09a0d7ccca8cbfaef0ff397810142371c3a28705`, is the workflow for the Minizip override. It was still in progress at the time of this document update. Do not mark the dependency repair verified until this run reaches a terminal result and its configure, build, six CTest tests, install/self-check, portable archive and artifact upload steps are inspected. If another vcpkg target/version incompatibility appears, continue pinning the incompatible transitive dependency rather than removing checksum verification or weakening Assimp integration.

---

# Dynamic Media current CI gate — 2026-12-13

## Current Windows CI dependency repair — 2026-12-13

Latest Windows workflow: [run #114](https://github.com/dvs-studio/dynamic-media/actions/runs/48813786971), commit `4616a46d900c140a3cc2d46695c0d36b8d28e43f`. MSVC/CMake/vcpkg setup reached project configuration, then vcpkg failed while downloading `kubazip:x64-windows@0.3.7`: the archive at `https://github.com/kuba--/zip/archive/v0.3.7.tar.gz` no longer matches the SHA-512 pinned by that registry port. Application compilation, CTest, install, self-check and packaging were not reached.

**Candidate repair committed to `vcpkg.json`:**
- Move the built-in registry baseline to `504152f3f2a9fc3290c4214d05ff641be2c9b4c1`, the vcpkg registry update that corrected the kubazip source hash.
- Pin `kubazip 0.3.15#1`, which uses the corrected source hash.
- Add overrides for the project's existing direct packages (Assimp 6.0.4#2, FFmpeg 8.1.1#1, giflib 6.1.3, libpng 1.6.58, libwebp 1.6.0#2 and SQLite 3.53.1#2) so this repair does not silently upgrade those direct library APIs.
- No native C17 source or CMake target was changed for this dependency repair.

This is **source-configured, not yet Windows-CI-verified**. The next workflow must prove manifest resolution, dependency installation, MSVC compile, all six CTest targets, install/runtime DLL checks, `DynamicMedia.exe --self-check`, portable ZIP creation and artifact upload. If the new baseline changes a transitive dependency incompatibly, resolve it with explicit version pins or a project overlay port; do not simply replace an expected hash with an unverified downloaded hash.

The previous passing run #113 predates the Assimp dependency update. Run #114 remains the last completed Windows evidence until the workflow triggered by this repair completes.

---

# Final Dynamic Media closeout scope — 2026-12-11

The authoritative implementation sequence is [AI_STUDIO_FINAL_EXECUTION_PLAN.md](AI_STUDIO_FINAL_EXECUTION_PLAN.md). It consolidates the two detailed handoffs and is the active AI Studio coding contract.

**Work package status (updated 2026-12-11):**
- **WP1** (DWM palette titlebar/caption/border matching + Win10 fallback across top-level windows): **Implemented**; palette/contrast/COLORREF helpers unit-tested on Linux C17; awaiting Windows CI & manual Win10/11 visual check.
- **WP2** (Geometry-first model thumbnail baking v2, glTF modes, ASCII/binary LE/BE PLY, diagnostics, cache & `user_override` preservation): **Implemented**; cache v2 & geometry fixtures added in CTest; awaiting Windows CI (`test_model_geometry`, `test_db_and_xcache`).
- **WP3** (Inspector `[Built-in | Blender]` toggle, Settings `models.default_renderer` / `models.prefer_shell_thumbnail`, `SIIGBF_THUMBNAILONLY` real-thumbnail probe): **Implemented**; settings/extension/Shell-probe C17 checks pass on Linux; awaiting Windows CI & manual verification.
- **WP4** (`.3ds`/`.3mf`/`.dae` via Assimp C API, `.usd`/`.usdz` Blender worker, `.bvh` skeleton reference, 3-tier `.ma` swatch/mayapy/approx): **Implemented** (`vcpkg.json` + `CMakeLists.txt` + CI `*assimp*.dll`); BVH & extension checks pass on Linux; awaiting Windows CI with Assimp.
- **WP5** (FBX/BVH/GLB skeleton/clip metadata, static bones stills, zero gallery autoplay, Inspector `Enable animation` opt-in & `Bake Pose`): **Implemented**; BVH inspect/FK/pose rasterizer pass Linux C17 ASan/UBSan; awaiting Windows CI (`ufbx`/`cgltf`/full UI).
- **WP6** (Modal Win32 `Bone Presenter` 3D orbit/pan/zoom/scrubber/play/loop/speed/bake + zero-network `Full Preview` / `Open With...`): **Implemented** (`dm_bone_presenter.h/.c`, `resources/viewer/index.html`); POSIX probe stub passes Linux C17; awaiting Windows CI & manual Win32 verification.
- **WP7** (Settings recursive descendant theme/font repaint + `0xD350` timer isolation): **Implemented**; awaiting Windows CI & manual live-repaint check.
- **WP8** (CTest expansion, Linux pure-C17 verification, docs sync): **Source/docs implemented; Linux pure-C17 suites pass**; awaiting Windows CI (6/6 CTest, `--self-check`, artifact ZIP) and manual Windows 10/11 acceptance.

**Baseline:** the prior native interaction batch was Windows-CI-verified by run [#48714096519](https://github.com/dvs-studio/dynamic-media/actions/runs/48714096519), commit `ff18baef1814eaabdca2f463538432005b6452be`, including MSVC build, CTest 6/6 and packaging/upload checks. That result predates the WP1–WP8 changes above. FTP remains a separate task; do not begin Seamless-Cam until Dynamic Media passes Windows CI and manual Windows 10/11 acceptance; keep repositories separate.

---

## Windows follow-up correction — 2026-12-11

The 2026-12-10 implementation was present in the native source, but its first full Windows CI run exposed a settings-store omission: `audio.preview_loop` was handled by the key parser and save routine but was absent from the persisted-key iteration list. The loop value therefore did not reload. The key is now included in that list, and the existing CTest fixture which loads the value `1` now exercises the corrected path.

Additional follow-up changes:
- QuickLook Automatic now selects QuickLook.exe before Bridge, preserving generic file-path dispatch for non-video extensions; a PSD handoff test was added.
- Spacebar now handles focus on non-text child controls without hijacking the address/search edit fields.
- Native Shell context menus request extended verbs.

The previous Windows run 48588418722 compiled the code and passed five of six CTest tests; `test_settings_and_layout` failed specifically on the missing audio-loop persistence. The current correction must be verified by a new full Windows workflow run before this batch is marked green. FTP remains delegated to AI Studio per `docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`.


## Native interaction and preview update — 2026-12-10

The following requested fixes are now implemented in the native source change and await the corresponding Windows CI result:

| Area | Implementation |
|---|---|
| Double-click / Enter | Open with Windows default file association; folder navigation remains in-app |
| Spacebar QuickLook | Generic selected-file path handoff for non-folder media, not a video-kind-only dispatch |
| Right-click | Windows Shell `IContextMenu` plus app-specific submenu and Open with dialog |
| Audio Inspector | Hover delay slider, persistent loop toggle, manual Play/Stop; immediately applied and saved |
| Navigator | Internal Quick Access destination is recorded in Back/Forward history; Windows Quick Access Explorer launcher |
| Model thumbnails | Geometry-only GLB/glTF, FBX, OBJ, binary/ASCII STL and ASCII PLY |
| Settings dialog | Panel-local periodic refresh for dynamic status labels, without application reload |

QuickLook itself still depends on the installed QuickLook/Bridge version and plugins for the actual file-format renderer. Dynamic Media now sends the selected path generically; it does not claim to decode formats that the external preview handler does not support.

The model thumbnail path uses neutral material shading when textures or material data are absent. STL and ASCII PLY use the same deterministic CPU rasterizer as the existing glTF/FBX paths. Binary PLY and other unlisted formats are not claimed as supported by this parser.

FTP is not part of this implementation. AI Studio owns FTP networking, credentials, streaming, cache baking and Windows Explorer/client exchange. The proposed boundary is defined in `docs/AI_STUDIO_FTP_INTEGRATION_CONTRACT.md`.


# Implementation Status and Recommendations — Dynamic Media

**Audit date:** 2026-11-29  
**Repository:** [dvs-studio/dynamic-media](https://github.com/dvs-studio/dynamic-media)  
**Source revision audited:** [05bd6080036ba9018039c33f998a6e7cb7a39f1b](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b)  
**Latest Windows CI run:** [Run #25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650) (repeats the Run #17 test failures on an unchanged native source tree)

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


## 7. Latest verification update — Run #25

The latest workflow [#25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650), commit `cb6625f94c38606130cce1d48e642b959da976ce`, again compiled and linked the Windows native executable/core and all five test executables, then failed CTest **2/5**. The eight commits between Run #17 and Run #25 changed documentation only; the native source and tests are unchanged. The result is a repeat of the existing defects, not a new C compiler/linker failure.

| Failed suite | Exact assertion | Source-grounded diagnosis |
|---|---|---|
| `test_paths_and_formats` | `tests/test_paths_and_formats.c:170` — `dm_path_is_absolute("/tmp/clip.mp4")` | POSIX absolute-path expectation is unconditional in a Windows build. Guard POSIX-only assertion with `#ifndef _WIN32`; preserve Windows drive/UNC assertions. |
| `test_navigation_quicklook` | `tests/test_navigation_quicklook.c:95` — expected breadcrumb count 4 for `/home/artist/clips` | Windows normalizer changes forward slashes to backslashes; POSIX root assertion is not a Windows path test. Guard POSIX block and retain drive/UNC breadcrumb coverage. |
| `test_decoder_smoke` | `tests/test_decoder_smoke.c:289` — `media.is_animated` | APNG probe succeeds and preview call returns, but result is not animated. Instrument FFmpeg open/stream/decoder/frame stages and fixture chunk/CRC/sequence validity before choosing a fix. |

### Confirmed additional memory-safety defect

In `native/src/dm_decoder.c`, `decode_gif_file()` closes the GIF with `DGifCloseFile(gif, &gif_err)` and then reads `gif->ImageCount` to assign `out->is_animated`. This is a use-after-free. Cache the image count and compute the animation flag before closing the handle; audit cleanup paths and add valid, single-frame, truncated and corrupt GIF regression tests.

### Corrected repair priority

1. Fix platform guards in the two tests; do not change Windows path semantics to make POSIX fixtures pass.
2. Diagnose APNG with detailed decoder/stream/frame metrics. Preserve still-PNG fallback for ordinary PNG and poster-only requests, but do not silently represent an animated APNG gallery request as a working animation when decode fails.
3. Fix GIF lifetime before treating GIF preview as stable.
4. Run all five CTest suites, then verify install, runtime self-check, DLL closure, package docs/defaults, ZIP and artifact upload.

### CI history interpretation

Run #1 was a CMake Visual Studio generator-discovery failure and is addressed by the MSVC + Ninja workflow. Runs #2–#13 and #18–#24 were cancelled during rapid pushes under the configured concurrency group; do not count them as distinct test failures. Runs #14–#16 passed on earlier revisions. Runs #17 and #25 failed the same three CTest assertions. See [BUILD_DIAGNOSTICS.md](BUILD_DIAGNOSTICS.md) for the complete log-backed audit.

### UI verification boundary

The existing native UI implementation still needs manual Windows checks after the CI blockers are resolved: resize/DPI behavior, nav and inspector pane dragging, toolbar overflow/customization, settings persistence, preview timing/muting, stale-worker rejection on rapid selection/folder changes, Quick Look launch and safe shutdown while preview work is active. CTest does not prove these interactive behaviours. Keep outstanding audio visualization, still-image format coverage, optional shell integrations and cache-location requirements in the feature backlog rather than claiming them complete.

## CI repair status update — 2026-11-30 (Run #32)

The earlier Run #25 three-suite failure is resolved on the verified main revision. [Windows Run #32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125) passed CMake configuration, MSVC/Ninja compilation/link, all 5/5 CTest executables, installation, runtime self-check, package checks, ZIP creation and artifact upload.

| Area | Verified correction | Current state |
|---|---|---|
| Windows absolute-path tests | POSIX-only assertion guarded by `#ifndef _WIN32`; drive/UNC tests retained | CI verified |
| Windows breadcrumb tests | POSIX-root assertion guarded; Windows drive/UNC cases retained | CI verified |
| APNG decoder | FFmpeg vcpkg `zlib` feature enabled; APNG stream selection and decoder diagnostics retained | Two-frame smoke test passed |
| GIF lifetime | Image count cached before `DGifCloseFile()`; no post-close handle read | Included in passing decoder suite |
| CI diagnostics | Job summary and downloadable report artifact | Upload verified |

Do not close the separate UI/product backlog based on CTest. Outstanding manual and feature work remains listed above, especially visual DPI/resizing, animated preview playback under real workloads, audio visualization, optional integrations and cache-location policy.

## 8. Post-#32 Implementation Update — Backlog Completion (2026-11-30)

After [Windows Run #32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125) passed 5/5 CTest suites and portable packaging on commit `457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`, the remaining P0/P1/P2 backlog items were implemented across `native/` and `tests/`:

| Area | Implementation summary | Verification status |
|---|---|---|
| **P0 Decoder Hardening** | Added `dm_decoder_diagnose_ffmpeg` diagnostics; `decode_apng_or_png` fails fast rather than faking a 1-frame poster on animated APNG gallery decode errors; `decode_gif_file` caches `gif_image_count` before `DGifCloseFile()` and guards empty/zero-dim GIFs. | **Implemented**; awaits Windows CI (`test_decoder_smoke`) after push |
| **P1 Still Images (JPEG / BMP / TIFF)** | Added `DM_MEDIA_JPEG`, `DM_MEDIA_BMP`, `DM_MEDIA_TIFF` classification, `dm_is_still_image_kind`, FFmpeg still decoding (`YUVJ*` pixel-format support, `duration_ms = 0`), and `Audio`/`JPEG`/`BMP`/`TIFF` gallery filters. | **Implemented**; extension logic **Unit-tested (Linux)**; FFmpeg BMP/JPEG/TIFF decode cases added to `test_decoder_smoke` |
| **P1 Audio Waveform & VU** | Added `DM_MEDIA_AUDIO` (`.mp3, .wav, .flac, .ogg, .opus, .aac, .m4a, .wma, .aiff, .aif`), non-baked 48-bin FFmpeg PCM sampler (`dm_decode_audio_waveform` using `swr_alloc_set_opts2` / `AVChannelLayout`), hover/selected animated L/R VU meter (`vu_phase` dirty rects), and `MUTED` badge. | **Implemented**; WAV waveform case added to `test_decoder_smoke` (also asserts `dm_decode_gallery_preview` returns `false` on `.wav`) |
| **P1 Folder-Local Hidden `.Xcache`** | Writable media folders open `<folder>\.Xcache\xcache.db` (`FILE_ATTRIBUTE_HIDDEN`), falling back to app-level `%LOCALAPPDATA%\DynamicMedia\.xcache` (or portable `.xcache`) for read-only media. Pre-checks `dm_db_is_thumbnail_fresh` (including `thumb_max_dim`) to avoid re-baking unchanged folders; shows non-overlapping `Preparing folder .Xcache: X / Y [Cancel]` banner (`38px` `cards_top_offset`) where Cancel returns immediately to previous folder/Home; excludes `.Xcache` from tree/gallery. | **Implemented**; path & SQLite tests added to `test_paths_and_formats` & `test_db_and_xcache` |
| **P2 Browse Location / DJV / Everything** | Added `dm_integrations.c/.h`, toolbar commands `115..117`, right-click gallery context menu, Inspector footer buttons (`Reveal`, `Open DJV`, `Everything`), Settings `QuickLook & Tools` (`djv_exe_path`, `everything_exe_path`), and `dm_djv_detect_image_sequence` `MessageBoxW` sequence confirmation. | **Implemented**; CLI builders, sequence detection, and settings serialization **Unit-tested (Linux, `-std=c17` + ASan/UBSan)** |

### Current verification boundary
- **Unit-tested on Linux (`gcc 12.2 -std=c17 -Wall -Wextra -Werror`, `-O2 -DNDEBUG` and `-g -O1 -fsanitize=address,undefined`):** `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` passed after all post-#32 edits.
- **Pending Windows-CI verification:** push the updated repository to GitHub Actions to run MSVC x64 + Ninja compilation, all 5 CTest suites (including `test_db_and_xcache` and `test_decoder_smoke`), `DynamicMedia.exe --self-check`, and portable ZIP packaging, followed by manual desktop testing on Windows.



## 9. Professional visual redesign and infinite preview — specification added (2026-11-30)

A source-audited brief is available at docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md, based on main commit ae6c40f9863b5aa06832a636e502c32e60ba1242.

Source-confirmed findings: video currently decodes a bounded five-second silent segment and the scheduler holds its final frame; infinite video repeat is not implemented. GIF/WebP/APNG uses loop_animated_images and embedded loop_count. The 16 ms gallery timer uses clamped elapsed time and dirty-rectangle invalidation. Appearance has Dark/System/Light and five accents but no full palette editor, text-colour mode or font settings. Settings uses fixed GDI brushes/text colours. Toolbar supports Automatic/Icons/Icons and text and overflow. Existing .Xcache preparation banner should be extended for loading feedback.

This documentation update does not implement the new loop policy, theme engine, custom colours, auto contrast, typography, generated icons, workspace restyling or splash/preloader. Recommended order: loop policy/tests; semantic theme module/migration; apply readable palette to every window; font and Appearance dialogue; icon assets/tooltips/accessibility; workspace refinement; splash/preloader; Windows CI and manual DPI/performance verification. CI green does not prove visual quality or long-running loop stability.


## 10. Additional source audit and redesign requirements — 2026-11-30

Detailed implementation contract: `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md`, Sections 14–15.

### Newly confirmed issues and gaps
- **PNG quality defect:** `scale_bgra_bilinear()` copies one source sample using integer floor coordinates; it is nearest-neighbour, not bilinear. `decode_png_file()` uses it for still PNG and still/poster APNG. `dm_decode_thumbnail()` passes default 256 px `thumb_max_dim`. Static PNGs are not animated preview jobs, and the selected inspector may reuse the small poster. This is a confirmed likely source of softness/aliasing and insufficient inspector detail. Replace the resampler, version cache freshness, and add an on-demand selected-still decode. Do not raise all folder poster resolutions as the only fix.
- **Audio output gap:** current code generates waveform/VU graphics but does not play audio. The inspector text and shared muted badge currently describe audio as muted. Add an audio-only hover preview service; preserve the current focus animation and keep video muted.
- **Drag/drop gap:** no first-class OLE drop target has been specified/implemented yet. Add non-destructive Explorer navigation/selection/bookmark drop behavior through a separate module.
- **Material gap:** existing fixed opaque GDI fills must be integrated with DWM surface backdrops deliberately; merely calling DwmSetWindowAttribute will not be enough if every surface paints an opaque fill.
- **Memory/quality gap:** current controls expose preview edge/FPS/jobs but not a coordinated preset or pre-allocation peak-memory budget. Distinguish persistent poster bake, animated preview frame buffer and selected high-res still preview.

### Recommended default resource profile
Balanced: 256 px persistent poster, 320 px animated preview, 15 fps, 2 concurrent decode jobs, 96 MiB preview working budget, bounded 5-second segments and retained frame count derived from target FPS. This maintains the current 320/15 visual target while reducing simultaneous preview memory pressure. Efficient/High/Custom choices are detailed in the specification. Reserve estimated frame memory before worker allocation, not only after a decode completes.

### New feature status
All drag/drop, audio hover playback, PNG resampler repair/high-res inspector path, quality presets, material surfaces and font combination settings remain **specified, not implemented** as of this documentation revision. They require Windows CI and interactive validation. Do not report them as complete based on this document.


## 11. Windows decoder smoke status update — Run #35 (2026-11-30)

Run [#35](https://github.com/dvs-studio/dynamic-media/actions/runs/46455126031) compiled and linked successfully, but `test_decoder_smoke` exited with Windows status `0xc0000374` (`STATUS_HEAP_CORRUPTION`). The remaining four CTest suites passed. Install, self-check and packaging were skipped. Run #34 on the preceding application-source commit passed all five suites; the intervening commit was documentation-only. This is therefore an unexplained intermittent/environment-sensitive decoder test failure, not a confirmed new defect from the UI specification. It remains unresolved and must be investigated before the Windows build is called green. Details and repair sequence are in `docs/BUILD_DIAGNOSTICS.md`.

The expanded visual/interaction requirements in Sections 14–15 of `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` are still specification only. Do not combine this decoder heap investigation with the redesign implementation; isolate and fix the reliability defect first.


## 12. Run #36 Windows retest — green (2026-11-30)

[Run #36](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252) passed all five CTest suites, including `test_decoder_smoke`; install, packaged runtime self-check, portable ZIP creation and artifact uploads also passed. This run used the same native application-source tree as Run #35, so the earlier `0xc0000374` heap-corruption failure did not reproduce. Do not describe its root cause as fixed: a single passing rerun establishes non-reproduction only. Keep the anomaly under observation during future decoder changes.


## 13. Visual Redesign, Looping Previews & Shell Interaction Implementation — 2026-12-01

Following Sections 1–17 of `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md`, the full modular C17 implementation and header-alignment audit have been completed across `native/`, `resources/`, and `tests/`:

| Feature area | Implemented modules & assets | Verification status |
|---|---|---|
| **Loop policy & quality/memory budgets** | `dm_preview_scheduler.c/.h`, `dm_settings.c/.h`, `resources/defaults.ini` (78 keys) — `DM_LOOP_SOURCE` / `LOOP` / `INFINITE` / `OFF` (infinite video repeats only the pre-decoded 5s muted segment without reopening FFmpeg), optional boundary blend flag, and `Efficient` / `Balanced` (256px poster, 320px/15fps, 2 jobs, 96 MiB, 1280px selected still) / `High` / `Custom` profiles with pre-allocation reservation. | **Implemented**; scheduler & settings **Unit-tested (Linux, `-std=c17` + ASan/UBSan)** |
| **Semantic theme presets, contrast & DWM materials** | `dm_theme.c/.h` — 5 presets (`Graphite Studio`, `Arctic Slate`, `Carbon Cyan`, `Forest Night`, `Warm Sand`) + `Custom` hex editor, WCAG auto text/icon contrast, `DmThemeGdiCache`, font profiles (`Windows Fluent`, `Classic Windows`, `Compact Studio`, `Custom`, 90–130% scaling), and documented DWM Solid/Mica/Acrylic/Tinted backdrop probing + fallback (`dwmapi`). | **Implemented**; palette/contrast/hex helpers **Unit-tested (Linux, `-std=c17` + ASan/UBSan)**; Win32 DWM/GDI awaits Windows CI & desktop test |
| **Vector icons, branding & splash** | `dm_icons.c/.h`, `resources/icons/{source,16,20,24}/`, `resources/branding/`, `resources/dynamic_media.rc`, `dm_splash.c/.h` — local icon family, app `.ico`/PNG branding, and non-blocking staged startup splash window. | **Implemented**; icon registry completeness **Unit-tested (Linux)**; GDI/splash awaits Windows desktop test |
| **True PNG resampling & high-res still LRU** | `dm_resampler.c/.h`, `dm_still_preview.c/.h`, `dm_decoder.c` (`scale_bgra_area_bilinear`), `dm_db.c` (`resampler_ver`) — replaced nearest-neighbour `scale_bgra_bilinear()` with true area/bilinear resampling and added a 2-slot 32 MiB selected-still LRU cache decoded on demand for the Inspector stage. | **Implemented**; resampler & LRU **Unit-tested (Linux, `-std=c17` + ASan/UBSan)**; FFmpeg/PNG smoke awaits Windows CI |
| **Audio hover preview & waveform/VU** | `dm_audio_preview.c/.h` — dedicated FFmpeg/libswresample + WASAPI streaming audition for `DM_MEDIA_AUDIO` (300 ms dwell, 5s sample cap, 30% gain, 100 ms stop/fade on leave, single stream, speaker mute/play controls) while preserving video silence and waveform/VU focus animation. | **Implemented**; enum/config verified; WASAPI runtime awaits Windows desktop check |
| **Bidirectional OLE Drag & Drop + Explorer Reveal** | `dm_dragdrop.c/.h` (inbound `IDropTarget` for navigation/selection/bookmarks), `dm_drag_source.c/.h` (outbound `DoDragDrop` / `IDataObject` / Unicode `CF_HDROP` copy-only), `dm_shell_actions.c/.h` (shared `explorer.exe /select` & open-folder helper + configurable `Ctrl+click` / right-click `Show in File Explorer`), `dm_gallery_input.c/.h`. | **Implemented**; drop plans, multi-select/drag indices & click routing **Unit-tested (Linux, `-std=c17` + ASan/UBSan)**; OLE Shell session awaits Windows desktop check |
| **Win32 Dialogs & Main Shell header audit** | Completed static & source alignment pass across `dm_types.h`, `dm_splash.c`, `dm_dialogs.c`, and `dm_main.c` (`194` `dm_*` prototypes, all struct members, and `DmSettings` / `DmThemePalette` / `DmThemeGdiCache` / `DmStillCacheSlot` contracts verified with zero mismatches). | **Implemented**; pure-C17 syntax & header/call audit clean |

### Current verification boundary
- **Unit-tested locally on Linux (`gcc -std=c17 -Wall -Wextra -Werror`, `-O2 -DNDEBUG` and `-g -O1 -fsanitize=address,undefined`):** `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` passed cleanly after all C edits.
- **Pending Windows-CI & manual desktop verification:** push to GitHub Actions to run MSVC x64 + Ninja compilation, all 5 CTest executables (including `test_db_and_xcache` and `test_decoder_smoke`), `DynamicMedia.exe --self-check`, and portable packaging, then manually test Windows DPI/resizing, Mica/Acrylic fallback, OLED drag-in/drag-out, audio hover audition, high-res still sharpening, Ctrl+click Explorer reveal, QuickLook/DJV/Everything handoffs, and clean worker shutdown.



## 2026-12-01 — Whole-folder compressed video preview cache gap

Source audit confirmed that the current folder preparation worker iterates all entries but only creates still poster thumbnails (and audio waveforms). The poster cache writer stores a header plus raw BGRA pixels; it is not compressed video. Live video previews are a separate path: pump_visible_previews queues visible animatable cards, dm_decode_gallery_preview samples the existing five-second muted segment into raw in-memory frames, and DmPreviewScheduler limits simultaneous decode jobs to 1–4 plus a memory budget.

This means the current program does not persist a compressed loop-preview clip for every video in the folder. The 1–4 setting is decode worker concurrency, not a valid fixed limit on visible animation loops. The required correction is documented in docs/VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md:

- Bake one compact muted preview clip for every supported video in the active folder, including off-screen entries; scrolling must not cancel the bake.
- Keep live playback viewport-focused: every visible video card should animate; off-screen cards stop decoding and release transient buffers.
- Use bounded shared workers/time-sliced streaming rather than one thread per card or a four-card active-loop ceiling.
- Add separate custom video_cache_fps (default 8, range 1–30), output dimension, codec-aware high-compression quality, cache validation, progress/cancel and LRU cleanup.
- Prefer AV1 only when actually available in the linked FFmpeg build, with tested fallbacks. Do not assume an optional encoder exists.
- Preserve the existing five-second muted gallery preview contract by default; the cache stores that segment for every video, not a transcode of each full source file.

**Status:** documentation/specification only. No Dynamic Media C source, Settings UI, FFmpeg encoder pipeline, cache schema or tests were changed in this commit. Do not mark the feature implemented until source and acceptance tests are complete.


## 2026-12-01 — New source-audited product backlog: focus playback, baking controls and theme latency

The current native source was re-inspected. This section supersedes older preview/audio descriptions where they conflict.

### Existing, source-confirmed
- Audio-card hover detection and ID_TIMER_AUDIO_DWELL are present in dm_main.c; dm_audio_preview.c provides one FFmpeg/WASAPI stream and plays to EOF. Current default hover dwell is 1500 ms.
- Theme palette resolution and GDI cache rebuild exist. WM_THEMECHANGED / WM_SYSCOLORCHANGE refresh the main window palette and invalidate the main HWND.
- Live gallery FPS/dimension and poster-thumbnail dimension are separate settings.
- Gallery preview scheduling uses a 1–4 worker concurrency clamp and a decoded-memory budget. pump_visible_previews currently tests visible card geometry only.

### Outstanding implementation work
1. Implement HOT viewport + one complete WARM row below it. All HOT/WARM eligible animated-media cards must animate; no fixed four-card active-preview ceiling. Keep worker threads bounded and replace full-segment decoded frame reservations with compressed-cache streaming and small frame rings.
2. Implement persistent compressed five-second muted preview baking for every eligible video in the folder, including off-screen files. Keep bake work independent of scrolling and below interactive playback priority.
3. Add separate video.cache_fps (recommended default 8; 1–30) and video.cache_max_dim_px (recommended default 240; 128–1920 max long edge), with Economy/Balanced/High/Custom presets and always-editable numeric inputs. Do not reuse gallery.target_fps, gallery.max_preview_dim or cache.thumb_max_dim.
4. Change audio hover dwell target from current 1500 ms default to 300 ms default, configurable 100–2000 ms, while preserving EOF playback, one stream, 30% default gain and 100 ms fade. Video must remain muted.
5. Implement a central theme-generation refresh transaction that notifies open dialogs and immediately redraws all child HWNDs. The current main-window-only invalidation is a likely reason child controls can appear stale until mouse movement; trace all control subclasses/owner-draw handlers to confirm the exact cause.

Detailed design, source touch points, failure handling and regression tests: [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md).

---

## 14. Full Completion Update — Focus Playback, Video Cache, OLE Transfer, 3D Models & Sequence Export (2026-12-02)

All previously open implementation specs (`FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md`, `VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md`, `MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md`, and `IMAGE_SEQUENCE_TO_VIDEO_SPEC.md`) have now been implemented across `native/`, `tests/`, `CMakeLists.txt`, `.github/workflows/windows-build.yml`, and root `/README.md`:

| Area | Implemented modules & behavior | Verification status |
|---|---|---|
| **Focus Zones (`HOT` + `WARM`) & Theme Refresh** | `dm_ui_layout.c` (`dm_ui_card_focus_tier`), `dm_preview_scheduler.c` (multi-row unlimited HOT+WARM queue with fair round-robin + `0.6x` WARM tick scaling + adaptive resolution/FPS degradation under budget pressure), and `apply_theme_refresh_transaction()` incrementing theme generation and immediately propagating redraw across main + open child dialogs (`EnumChildWindows` + `RedrawWindow`). | **Implemented**; focus tiers, multi-row scheduling & warm pacing **Unit-tested (Linux, `-std=c17` + ASan/UBSan)**; Win32 child repaint awaits desktop test |
| **Responsive Audio Dwell & Migration** | Default `audio.hover_delay_ms = 300` ms (`100–2000` ms range) with one-time `settings.audio_delay_v2` legacy `1500 -> 300` migration preserving explicit overrides; `dm_audio_preview.c` retains EOF streaming, 30% gain, 100 ms fade, and click toggle. | **Implemented**; migration & defaults **Unit-tested (Linux)**; WASAPI runtime awaits Windows desktop check |
| **Persistent Compressed Video Cache Bake** | `dm_video_cache.c/.h` + `video_previews` SQLite table (`dm_db.c`): off-UI background worker bakes muted `<= 5s` `.mkv` clips into `.Xcache/video-previews` independent of scrolling, honoring `video.cache_preset` (`Economy`/`Balanced`/`High`/`Custom`), `video.cache_fps`, `video.cache_max_dim_px`, `dm_video_cache_verify_clip`, and LRU eviction. | **Implemented**; DB schema/LRU **added to `test_db_and_xcache`**; encoder probe/dims **added to `test_decoder_smoke`** |
| **Transparent PNG Fix & Other Files** | `dm_resampler.c` (`dm_composite_bgra_over_rgb`, `dm_composite_bgra_over_checkerboard`) eliminating cyan/transparent halos, `dm_classify_file_kind(..., show_other_files)` + `dm_shell_thumbs.c` Win32 Shell thumbnail/icon extraction and extension badge labels. | **Implemented**; alpha composite & classification **Unit-tested (Linux, `-std=c17` + ASan/UBSan)**; Shell extraction awaits Windows test |
| **Real OLE Copy/Move Transfer & Unlimited Multi-Select** | Replaced static `256` cap with dynamic `DmDropPlan` (`DM_SAFE_MAX_DROP_ITEMS = 65535`), `dm_dragdrop_classify_with_context`, `IDropTarget` Explorer/external Copy or `Shift` Move into opened folders, async worker with conflict resolution (`Overwrite`/`Skip`/`Rename`/`Cancel`) + self-drop/`.Xcache` protection, and outbound `AllowCopy | AllowMove` (`dm_drag_source.c`). | **Implemented**; dynamic >300-item batches, Copy/Move context, self-drop safety & conflict naming **Unit-tested (Linux)**; async Explorer drop awaits Windows test |
| **3D Model `.xpng` Thumbnails & Explorer Provider** | `dm_model_thumb.c/.h` (`cgltf` GLB/glTF + `ufbx` FBX/OBJ CPU rasterizer, URI containment, optional Blender CLI fallback), `model_thumbs` SQLite table preserving `user_override` on cache clear, custom PNG override/reset context actions, and HKCU-scoped `DynamicMediaThumbProvider.dll` (`dm_thumb_provider.c` + `.def`). | **Implemented**; DB override preservation, URI containment, OBJ & GLB raster + `.xpng` roundtrip **added to tests**; CI checks DLL packaging |
| **Image Sequence to Video Export** | `dm_seq_export.c/.h`: right-click `Render Image Sequence to Video...`, natural sort, gap/mixed-size analyzer, runtime FFmpeg capability probe, Simplified presets + Manual UI, Contain/Cover/Stretch fitter, optional audio stream, non-blocking cancelable progress modal, and `.Xcache/jobs` atomic staging + probe verification. | **Implemented**; natural sort, concat escaping, gap/mixed-size validation & fit rects **added to `test_decoder_smoke`** |

### Honest Verification Boundary
- **Verified locally on Linux (`gcc -std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined`)**: Pure-C17 syntax across all 16 non-Win32/media modules + `third_party/ufbx/ufbx.c` clean; `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` compiled and passed under ASan/UBSan. React/Vite web console compiles and lints cleanly.
- **Pending Windows x64 CI & Manual Desktop Verification**: Push to GitHub Actions to run MSVC 2022 + Ninja compilation (`DynamicMedia.exe`, `DynamicMediaThumbProvider.dll`, all 5 CTest binaries including `test_db_and_xcache` and `test_decoder_smoke`), `--self-check`, and portable ZIP packaging, followed by interactive Windows desktop testing (child-control theme repaint, WASAPI audio hover, async Explorer Copy/Move drag-drop, 3D model `.xpng` Explorer thumbnails, and FFmpeg image-sequence export).

## 15. Windows Compile Regression Repairs (2026-12-03)

Following MSVC failures in Runs `#46851503373` and `#46855038698` (`docs/BUILD_DIAGNOSTICS.md`), all five confirmed compiler/API mismatches have been repaired in source:

- `native/src/dm_model_thumb.c`: Replaced invalid `ufbx_load_opts.memory_limit` with `temp_allocator.memory_limit` + `result_allocator.memory_limit` (`64 MiB` each) and set `load_external_files = false`.
- `native/include/dm_paths.h`, `native/src/dm_paths.c`, `native/src/dm_decoder.c`: Declared and exported shared `dm_fopen_utf8()` (removing `dm_decoder.c`'s private duplicate) and added `dm_path_extension()`.
- `native/src/dm_seq_export.c`: Updated `render_frame_to_canvas_bgra()` to use `dm_resample_bgra_auto()` and renamed shadowing local `msg` to `browse_err`.
- `tests/test_paths_and_formats.c`: Added `dm_path_extension` (3D extensions, dotted parent directories, dotfiles, trailing dots/slashes, buffer bounds) and `dm_fopen_utf8` roundtrip tests.
- **Verification**: Cross-codebase check confirmed zero undeclared `dm_*` calls across all 268 prototypes; Linux GCC `-std=c17 -Wall -Wextra -Werror -fsanitize=address,undefined` passed on all three standalone C17 suites plus `ufbx.c` / `dm_model_thumb.c` syntax checks. Windows MSVC CI verification awaits the next push.


## Latest CI update — 2026-12-03 (Run #68)

The latest source revision tested by Windows CI is `88ba12bd7fb47e1606369804f2d12eec22854ebf` in [Run #68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679). CMake and dependency configuration passed, but native MSVC compilation failed because the scheduler/video-cache code referenced members missing from `DmCardPreviewState` and `DmMediaEntry`, the model thumbnail code used the stale `xpng_file` name instead of `cache_file`, and the Explorer settings page attempted to mutate a const settings view. Those source mismatches have now been corrected on `main`. The corrected source has not yet been tested by a new Windows run; CTest, installation, runtime self-check and release packaging remain unverified. See `docs/BUILD_DIAGNOSTICS.md` for exact compiler diagnostics and fixes.


## Latest verified Windows CI — Run #78 (2026-12-03)

Windows x64 CI is green for [Run #78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349), commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e). The native application compiled and linked; all **5/5** CTest suites passed; installation, runtime dependency checks, executable self-check, packaged documentation/defaults verification, portable ZIP creation and artifact upload passed. This supersedes the pending/failed Run #68 diagnosis and its intermediate Run #69/#76 test failures. The corresponding source and test repairs are committed to `main`. Manual desktop UI, DPI, display, Explorer integration and real-media acceptance remain outstanding and should be checked on a Windows machine. Details and artifact names are in `docs/BUILD_DIAGNOSTICS.md`.


## AI Studio handoff — 2026-12-11: native theme, 3D preview and Settings repaint

A new source-audited task handoff is available at [AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md](AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md). It is the current implementation brief for three outstanding issues:

1. **Windows title-bar theme matching:** current theme code sets immersive dark mode and system backdrop but does not set DWM caption, caption-text and border colours from the app palette. Windows 11 supports per-window DWM colour attributes; arbitrary matching on Windows 10 requires a custom non-client frame or a documented fallback.
2. **Reliable geometry-only model thumbnails:** current GLB/glTF parser accepts TRIANGLES only and depends on readable geometry buffers. Khronos glTF also permits triangle strips/fans and compressed mesh extensions. The existing neutral geometry renderer is already independent of texture decoding, but unsupported topology/compression and incomplete fallback handling can still leave a valid-looking asset without a preview. Required outcome is mesh silhouette/shape for identification, not full PBR. Lines/points/bounds should be fallback levels where usable geometry data exists.
3. **Settings automatic repaint:** the 1500 ms Settings timer exists, but its timer handler refreshes only selected status labels and invalidates the content pane. It does not explicitly invalidate and immediately repaint all affected descendant controls. This matches the reported stale text-colour symptom; use a shared descendant invalidation/repaint helper on timer/status and theme-change paths.

**Status:** documentation and AI Studio task definition only. No native code fix, Windows CI run or manual desktop verification is claimed for these three issues. Follow the ordered workflow and acceptance criteria in the handoff before updating feature status.


## 2026-12-11 — AI Studio task scope clarification

The open follow-up remains three separate implementation tasks: (1) mirror the selected Dynamic Media palette into each Windows title bar, caption text and border, using Windows 11 DWM attributes first and an explicit Windows 10 custom-frame-versus-native-fallback decision; (2) make model thumbnails geometry-first so missing appearance data never suppresses a readable mesh/shape fallback; and (3) make Settings text/font colour changes repaint all affected child controls immediately without user interaction. The implementation options and coding sequence are in `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`; the agent workflow is linked from `AGENTS.md`. These are not yet source-implemented or manually verified.


## 2026-12-11 — 3D thumbnail baking clarification

The AI Studio handoff now explicitly treats thumbnail baking during folder preparation as the normal workflow, using bounded concurrent workers and persistent `.Xcache/model-thumbs` `.xpng` cache entries. Geometry-only rendering is a fallback when richer scene appearance rendering cannot complete; wire/point/bounds shape rendering is a further fallback when triangles cannot be generated but positions are available. Current direct native formats: GLB, glTF, FBX, OBJ, binary/ASCII STL, ASCII PLY. Optional configured Blender fallback: GLB, glTF, FBX, OBJ only. The native renderer currently produces geometry-only studio thumbnails rather than fully textured/PBR renders; do not overstate this capability. See `docs/AI_STUDIO_THEME_MODEL_PREVIEW_REFRESH_HANDOFF.md`.


## 2026-12-11 — Expanded model formats and bone-animation preview (research handoff)

A format and viewer recommendation is documented in [AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md](AI_STUDIO_ADVANCED_MODEL_FORMATS_AND_BONE_PREVIEW.md).

**Current source support remains unchanged:** GLB/glTF, FBX/OBJ, binary/ASCII STL and ASCII PLY use the existing in-app geometry thumbnail path. The optional configured Blender thumbnail process currently attempts GLB/glTF, FBX and OBJ only. 3DS, 3MF, DAE, USD, USDZ and BVH are not currently wired into the native model-thumbnail dispatcher. The FBX path does not yet expose bone/action metadata or playback.

**Recommended direction:** use Assimp's C API as a candidate static-geometry bridge for 3DS/3MF/DAE while retaining the strict C17 application; use Blender's optional importer path first for USD/USDZ; probe Windows Shell only for real thumbnails returned by installed handlers; and keep all gallery thumbnails static. Add skeleton-only thumbnails and an explicitly enabled FBX/BVH Bone Presenter as separate capabilities. Evaluate an optional Three.js/WebView2 fullscreen helper for FBX/BVH; GLB's full viewer remains a Windows Open With handoff.

**Status:** research and handoff documentation only. No native source, dependencies, UI, parser support, animation playback, viewer, tests or Windows CI were changed/verified by this update. Do not mark the proposed extensions complete until real-file fixtures, native tests, Windows CI and manual acceptance pass.
