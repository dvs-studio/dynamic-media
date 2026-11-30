# Dynamic Media Desktop Application — Source Audit and Redesign Implementation Brief

**Purpose:** Authoritative technical and UX handoff for Google AI Studio to repair and upgrade the native desktop application.
**Audit baseline:** main at commit 1f9324910a37c77d92a2cdf3c7228867f828f630, 29 November 2026.
**Implementation status:** Specification only. This document does not claim that source repairs have been implemented or verified.

## 1. Product scope and architectural boundaries

Dynamic Media is a Windows desktop file browser and live media-inspection gallery for video editors and people working with animation assets. It should provide real directory navigation, rapid visual inspection of a folder of media, background thumbnail caching, short silent motion previews, Windows shell integration, and a full-preview handoff to QuickLook.

The actual desktop product is the native Win32 application written in strict ISO C17. Its principal code areas are:

- Native window, navigation, UI state, painting, input, timers and worker coordination: native/src/dm_main.c
- Media decoding: native/src/dm_decoder.c
- Extension/path detection: native/src/dm_paths.c
- Media-kind and decoded-frame structures: native/include/dm_types.h
- SQLite bookmarks, thumbnails and app settings: native/src/dm_db.c
- Current-folder watcher: native/src/dm_watcher.c
- Windows Explorer context-menu integration: native/src/dm_shell.c
- Native build and tests: CMakeLists.txt, vcpkg.json and tests/

The React/Vite code under src/ is a separate repository setup and CI information console. It is not the desktop gallery. Its sample bookmarks are mock data and do not control the native application. Do not replace the desktop program with a browser page, Electron app or React imitation. Keep the desktop application in C17/Win32 unless the product owner explicitly changes that architecture.

The intended blended-development model has two distinct but coordinated targets:
1. Google AI Studio develops and repairs the real native C17 desktop program, tests and packaging.
2. The React/Vite console remains the companion project/build information surface. Update it only when the displayed build facts or documentation links need to match real repository state; never present simulated data as live native application functionality.
3. Keep one authoritative set of Markdown specifications and changelog records so AI Studio and future maintainers use the same product contracts.
4. Keep the existing MSVC x64 + Ninja + vcpkg build strategy and C17-only boundary. Do not change framework or compiler to avoid fixing the actual native code.

## 2. Verified source audit — current implementation, not target design

The code was inspected after reading AGENTS.md and all existing docs/*.md files. These observations describe the audit baseline and must be rechecked against the current branch before edits.

| Source location | Verified current behavior | Required direction |
|---|---|---|
| native/src/dm_main.c:46-70 | DmAppState stores one preview_media, preview_frame_idx, preview_playing and preview_path for the selected inspector item. | Separate per-card gallery preview state from selected-item inspector state. |
| native/src/dm_main.c:186-232 | Each preview request creates a worker thread. Worker acceptance checks folder_generation but has no independent latest-selection/request token. | Reject stale decode results using folder generation, unique request ID and normalized file path. Use a bounded work queue. |
| native/src/dm_main.c:332-422 | open_folder enumerates one directory and skips all entries with FILE_ATTRIBUTE_DIRECTORY. It builds a media-only list. | Add folders as navigable entries and real folder-tree/address navigation. Never send directory entries to a media decoder. |
| native/src/dm_main.c:559-652 | paint_folder_view uses a fixed 180x172 card grid and a fixed right inspector split around 400 px. The cards draw cached still thumbnails; only the inspector shows the currently decoded frame. | Responsive media gallery with live per-card previews and a resizable, hideable inspector. |
| native/src/dm_main.c:656-718 | Mouse hit-testing repeats fixed card geometry. | Centralize layout rectangles so painting, hit testing, focus and accessibility use the same geometry. |
| native/src/dm_main.c:720-744 | WM_CREATE creates four standard Win32 pushbuttons at hard-coded positions. | Responsive themed command bar with configurable command order, visibility and overflow. |
| native/src/dm_main.c:745-881 | WM_COMMAND handles bookmarks, shell integration and cache clearing. Reserved play/pause and refresh IDs are not a functioning toolbar implementation. | Implement actual command routing for playback/refresh or retire obsolete IDs as part of a stable command model. |
| native/src/dm_main.c:882-892 | WM_TIMER advances the single inspector frame and invalidates the entire client window on each frame. | Per-card frame scheduling and dirty-rectangle invalidation. Do not repaint the entire window per preview tick. |
| native/src/dm_main.c:893-910 | Mouse-wheel scrolling changes the global scroll offset and invalidates the whole window with background erase requested. | Scroll only the appropriate viewport; avoid erase-before-paint flashes. |
| native/src/dm_main.c:912-942 | WM_PAINT fills and paints directly to the window HDC. There is no back buffer. | Double-buffer the client paint path and blit completed pixels in one operation. |
| native/src/dm_main.c | The complete window procedure has no WM_KEYDOWN handler and no WM_SIZE layout handler. | Add focus-aware shortcuts and responsive resize handling; also implement WM_DPICHANGED. |
| native/src/dm_paths.c:49-69 | Extension detection recognizes GIF, WebP, PNG, and only MP4, MOV, MKV, WebM, AVI and M4V as video. | Expand candidate discovery and verify content/video-stream support with FFmpeg. |
| native/src/dm_decoder.c:129-221 | libpng decoder always returns one frame. | Distinguish still PNG from APNG and add proper animated PNG frame decoding. |
| native/src/dm_decoder.c:223-315 | WebP animation decoding exists through WebPAnimDecoder. | Preserve it and test timing, looping, memory ownership and malformed input. |
| native/src/dm_decoder.c:316-453 | GIF frames are decoded and composited with transparency/disposal handling. | Preserve composition and add timing/loop/edge-case regression tests. |
| native/src/dm_decoder.c:454-575 | FFmpeg selects a video stream and produces BGRA frames without an audio output path, but frame pacing is based on one average frame delay and decoding is capped by frame count rather than the first five seconds. | Keep silent visual decoding; use timestamps/time base and a five-second segment limit. |
| native/src/dm_decoder.c:596-617 | dm_decode_thumbnail calls the general decoder with a one-frame limit. Gallery thumbnails are static posters. | Keep a fast still poster while a separate bounded short-preview job prepares visible animated cards. |
| native/include/dm_types.h:10-17 | DmMediaKind has VIDEO, GIF, WEBP and PNG; no explicit APNG kind. | Add APNG or an explicit animation subtype and any timing/loop metadata required. |
| native/src/dm_db.c:534-574 | SQLite app_settings table and dm_db_set_setting/dm_db_get_setting helpers exist. | Use them for the complete native settings UI and toolbar preferences. |
| native/src/dm_main.c | The main window does not call dm_db_get_setting or dm_db_set_setting. | Load, validate, apply and save preferences from the native app. |
| resources/defaults.ini | Contains thumb_max_dim, max_anim_frames, live_watch_enabled and xcache_mode. | Expand deliberately after a defaults loader exists. |
| native/src/dm_main.c | No defaults.ini loader is called by the main window. | Load shipped resource defaults and apply user SQLite overrides. |
| src/App.tsx | Separate React/Vite setup dashboard includes demonstration/mock bookmark state and CI pipeline information. | Keep separate; do not treat it as desktop app behavior. |

### Important conclusions

The flashing is not simply a color or styling problem. The current preview timer requests a full client redraw for every frame; WM_PAINT repaints everything directly without a memory back buffer; scroll paths also request background erasure. This can cause visible wipes/flicker and wastes paint work. Repair the paint architecture before tuning animation rates.

There is also a selection race: a preview worker from an older selection can complete after a later selection in the same folder. Folder generation alone cannot distinguish these requests. Use an incrementing preview request ID, and accept a result only when its request ID and full file path still match the card/selection it belongs to.

Current preview architecture is not a live gallery: it shows cached static posters in the grid and animates only a single selected item in the inspector. Build independent short-lived gallery previews using a bounded scheduler; do not create one unbounded thread and full-resolution decode per card.

## 3. Intended desktop layout

Replace the current title-plus-four-buttons and fixed inspector split with a coherent Windows media-browser workspace:

1. **Compact application/title row:** Dynamic Media identity, window controls, and access to Settings. Keep it visually quiet and do not waste vertical space.
2. **Navigation/command row:** Back, Forward, Up, Home/Quick Access, breadcrumb/address path, folder search and concise commands.
3. **Left navigation pane:** Collapsible tree containing Quick Access/bookmarks, This PC and available drives, common locations, and expandable child folders. The active folder is highlighted.
4. **Central gallery:** Responsive grid of folders and supported media files. Folder entries are distinct and navigable; media cards show an image/video poster, filename and concise media type metadata. The gallery reflows as panes resize and card density changes.
5. **Right inspector:** Optional, independently resizable pane for selected media. Show a larger preview, file name, full path, media kind, resolution, duration, file size and modification date. Its visibility must not be required for gallery playback.
6. **Status bar:** Current folder, item count, selected item, background work state and concise .xcache information.

The navigation pane and inspector must each be hideable and have adjustable widths. Maintain minimum usable gallery width. On narrow windows, collapse navigation and then inspector rather than crushing cards. Save splitter sizes and pane visibility. Add a clear empty/loading/error state. A file that cannot decode must not leave a permanent “Decoding...” placeholder.

Use PerMonitorV2 DPI awareness. All layout calculations, fonts, buttons, hit testing and splitter positions must respond to WM_SIZE and WM_DPICHANGED. Do not use independent, duplicated coordinate formulas in paint and click handlers.

## 4. Toolbar button rearrangement and behavior

Do not create the command bar from fixed x/y literals inside WM_CREATE. Define a command registry with stable command IDs, label, icon, tooltip, enabled/disabled state, visibility and action routing. Calculate bounds from the current window size, DPI and user order in one layout function.

### Recommended default command order

- Navigation: Back, Forward, Up, Home.
- Location: breadcrumb/address field and Search this folder.
- Folder actions: Add/Remove bookmark and Refresh.
- Gallery controls: Sort, Filter, Tile size/View mode, Toggle navigation pane, Toggle inspector.
- Application actions: Customize toolbar and Settings.

Keep frequently used actions visible with recognizable icons and concise labels. Place less frequent controls in an overflow menu when space is limited. Maintain clear groups and separators. Do not place cache purge beside ordinary navigation as if it were a frequent browsing command; put cache administration in Settings or a secondary maintenance menu.

### Customize toolbar workflow

Provide “Customize toolbar…” in a toolbar context menu and Settings. A customization dialog must allow:
- Dragging buttons to reorder them.
- Moving commands between the visible toolbar and hidden/overflow lists.
- Showing/hiding commands without deleting the command itself.
- Adding/removing separators.
- Restoring the canonical default layout.
- Previewing before applying.
- Moving selected items up/down with keyboard-accessible buttons as a drag alternative.

Persist by stable command ID, never by screen coordinate, translated label or array index. Validate stored layouts; prevent duplicates, unknown IDs and invalid separator placement. Dragging must show an insertion marker and must not fire the dragged button action. Changes must survive restart through SQLite app_settings. Resetting toolbar layout must not touch bookmarks or thumbnail cache.

## 5. Gallery live preview — exact first-five-seconds silent behavior

This is a defining product requirement.

### Eligible items

- Animated GIF.
- Animated WebP.
- APNG / animated PNG.
- Video files that the shipped FFmpeg build can actually demux and decode and that contain a decodable video stream.

Still PNG and static WebP remain visible as static images. Do not label them animated. Audio-only files are not gallery-playback items. Other file/document formats can be browsed and handed off to QuickLook, but do not invent an in-app animated preview for them.

### Required user experience

- Every eligible media card entering the visible gallery viewport gets queued for a short inline preview.
- Begin at media time zero and show only the first five seconds.
- Gallery preview is always silent. Never decode, output or mix the audio stream.
- Display the cached poster thumbnail immediately while a preview is being prepared; replace it with the live frames when ready without flashing the card or surrounding layout.
- At five seconds, stop advancing and hold the final frame. Do not continue into the rest of the video and do not loop a video.
- GIF/WebP/APNG frame compositing and delays must be respected. Honor loop metadata within the five-second window where present. Add a user setting for animated-image looping only if needed; video must always stop at five seconds.
- When a card leaves the visible viewport, pause its playback and stop spending decode time on it. Release/recycle decoded frames when they are no longer needed. When it becomes visible again, restart its preview from the beginning.
- Pause gallery preview scheduling when the application is minimized or inactive. Resume visible items when the window is active.
- Show a small muted indicator on video cards so the lack of audio is intentional and clear.
- The selected inspector may display a larger version of the same selected preview state; avoid decoding the same file twice without reason.

### Bounded preview scheduling and timing

Do not decode 240 full-size frames for every file in a folder. The existing DM_MAX_ANIM_FRAMES value is not a suitable per-card video preview strategy.

Implement a bounded scheduler:
- Default upper bound: four concurrent decode jobs.
- Gallery frame target: around 12–15 frames per second as a performance starting point.
- Preview frame dimension: approximately 320 px maximum edge, preserving aspect ratio.
- Prioritize the selected item, then visible cards; use a fair queue so one item does not starve all others.
- Use the static thumbnail until a preview is ready.
- Pause off-screen items; free frames after the five-second segment or when the card becomes irrelevant.
- Enforce and document a global decoded-frame memory budget.
- Drop late frames instead of accumulating latency and memory.
- Use FFmpeg frame presentation timestamps/time base for variable-frame-rate content. A single average frame delay is insufficient.
- Decode the video stream only; do not decode audio packets into a gallery audio path.
- Seek/decode only the first five seconds plus necessary decoder flush frames.

Every folder open gets a folder generation token. Every card preview request gets a separate request token. A worker result is accepted only if its folder generation, preview request ID and normalized full path still match the intended card. Cancel/ignore obsolete tasks safely. Workers must not use GDI or modify controls; they return immutable decoded frames to the UI thread.

## 6. Real folder navigation

Dynamic Media must be a real file browser, not only a bookmarks launcher.

- Add Back and Forward navigation history.
- Add Up/Parent and Home/Quick Access actions.
- Add clickable breadcrumbs for each ancestor.
- Add an editable address bar accepting full drive paths and UNC/network paths. Validate existence/permission before changing current view.
- Add a collapsible expandable folder tree with drives and child folders. Do not recursively crawl every drive on startup.
- Include folder entries in the central gallery; distinguish them from media cards. Double-click or Enter on a folder opens it. Folders are never decoded as media.
- Add keyboard selection and arrow navigation, predictable focus, sorting and selected-item highlight.
- Default sort: folders first, then name ascending. Offer type, modified date and size sort.
- Add Refresh; preserve the current location and, where possible, selected file by normalized path.
- Keep ReadDirectoryChangesW watcher focused on the active folder initially. On navigation, stop the old watcher, increment folder generation, cancel obsolete work and watch the new folder. Do not add recursive watchers until measured need justifies them.
- Handle empty folders, unavailable drives, disconnected network folders, access-denied directories, deleted/renamed items and long paths gracefully.
- Update folder and media counts accurately.

## 7. Spacebar full preview with QuickLook

The five-second muted inline gallery preview is for rapid browsing. Pressing Space on the selected media file must hand its **full absolute path** to the configured QuickLook integration for full preview.

Official integration references:
- QuickLook project: https://github.com/QL-Win/QuickLook
- File-manager integration guide: https://github.com/QL-Win/QuickLook/wiki/Develop,-build-and-integrate#integrating-with-file-managers

The upstream integration guide documents passing a quoted full file path to QuickLook.exe for compatible MSI/ZIP installations and using Bridge.exe for supported integrations that communicate with an already-running QuickLook instance or Store distribution.

Implementation rules:
1. QuickLook remains optional. Do not bundle its EXE/helper and do not add it as a required CI dependency.
2. Settings must allow a user to configure QuickLook.exe and Bridge.exe separately, with Browse, Auto-detect and Test actions.
3. Prefer Bridge where configured and supported. Otherwise use direct QuickLook.exe only for a compatible installation. Do not assume a Store package has an ordinary executable path.
4. Pass the selected file's normalized absolute path. Correctly handle spaces, Unicode, parentheses and ampersands.
5. Use a safe wide-character process-launch API such as CreateProcessW with correct Windows argument quoting. Do not concatenate filenames into cmd.exe or a shell command.
6. Avoid duplicate launches on key repeat. Prefer Bridge protocol when available; otherwise throttle repeated launch attempts.
7. Space acts only when the gallery/list is focused and a file is selected. It must not trigger while typing into address/search/edit controls or while a dialog is open.
8. If no selection or no configured integration exists, show a clear non-blocking message and offer the QuickLook settings entry. Never launch a random associated program as a silent fallback.
9. Test both compatible direct-executable distributions and Bridge integration separately. CI must not require QuickLook installed.

## 8. Media recognition and decoder repairs

### Video file formats

The target is every video file format that the **actual FFmpeg build shipped with Dynamic Media** can demux and decode and that contains a decodable video stream. It is not a promise that all proprietary codecs or every possible container will work regardless of the vcpkg build.

Expand candidate discovery beyond the current six extensions. Candidate families to evaluate include MP4/M4V, MOV, MKV, WebM, AVI, MPEG/MPG, MPEG transport streams (TS/MTS/M2TS), 3GP/3G2, FLV, WMV/ASF, OGV and other enabled FFmpeg demuxers. Maintain an explicit set of candidate file extensions for normal folder enumeration, then use FFmpeg probing to verify an actual video stream and decoder. An extension is not proof of content type; do not classify audio-only files as video. Tests must show what the shipped dependency configuration really supports. Report unsupported or corrupt media gracefully.

Keep the gallery preview video-only and muted. This task does not request a full audio player.

### APNG

Add explicit APNG detection and decoding. Inspect PNG animation control chunks and distinguish APNG from a still PNG. First test whether the already configured FFmpeg build exposes a working APNG demuxer/decoder. If it works reliably, reuse it. Otherwise add the smallest maintained APNG decoder dependency only after documenting why it is required and updating vcpkg/CMake/runtime packaging in sync.

Preserve frame order, timing, loop metadata, transparency, compositing and disposal. Add separate fixtures for a normal still PNG and a multi-frame APNG. Do not break standard libpng thumbnail generation.

### Existing GIF and WebP

Keep the existing giflib disposal/transparency compositing and libwebp animation decoding. Add regression tests for encoded delays, looping, transparency, truncation/corruption and memory cleanup. Static WebP remains a still image.

### Data model and ownership

Update DmMediaKind and decoder metadata in native/include/dm_types.h carefully. Make frame ownership explicit; each BGRA frame must be freed exactly once. Add timing/loop metadata only where the decoder can supply reliable values. Preserve current .xcache source-path/mtime/size invalidation behavior. Do not add a large persistent frame cache or change the SQLite schema without a documented migration and cleanup contract.

## 9. Settings and persistence

Implement the full native Settings interface from SETTINGS_MENU_SPEC.md. SQLite app_settings and dm_db_set_setting/dm_db_get_setting already exist and are the intended persistence base.

Add a settings loader and safe typed parsing. Desired precedence:
1. Built-in safe fallback values.
2. Installed resources/defaults.ini values.
3. User overrides stored in SQLite.

Saved user preferences win over shipped defaults. Missing/malformed values must safely fall back. Resetting application preferences must not remove bookmarks, thumbnails, media files or Explorer integration entries unless the user separately chooses that action.

The current defaults.ini is only a small four-key stub and is not loaded by dm_main.c today. Treat the defaults loader and actual settings UI as new work, not as already existing features.

## 10. Visual design and interaction quality

Create a cohesive native Windows media utility, not an unstyled Win32 prototype and not a web dashboard transplanted into a desktop window.

- Keep a restrained dark visual system as the default, with a clear selection/focus accent and readable secondary text.
- Use consistent spacing, corner treatment, typography and icon weight.
- Provide clear hover, pressed, selected, keyboard-focus, disabled, loading and error states.
- Use owner-drawn/custom Win32 controls that match the surface. Avoid standard light gray BUTTON controls on dark panels.
- Give cards a consistent preview area and readable file name/type metadata.
- Keep preview animation confined to each preview rectangle. No full-window flash, white erase wipe or layout jump when a decoded frame arrives.
- Use the same layout geometry for painting, mouse hit tests and keyboard focus.
- Support PerMonitorV2 DPI changes. Scale metrics and fonts.
- Maintain minimum pane sizes and avoid a narrow/overlapping toolbar.

## 11. C17 modular implementation approach

The current dm_main.c already owns navigation, layout, painting, input, timers, worker coordination and window lifetime. Avoid making it an even larger monolith. Extract real logic into focused C17 modules where it makes testing easier. Candidate responsibilities:

- dm_navigation.c/.h: folder history, path validation, parent/ancestor logic and directory model.
- dm_ui_layout.c/.h: responsive layout rectangles, toolbar geometry, splitter widths and DPI scaling.
- dm_gallery.c/.h: card model, visibility, sorting, selection and per-card preview state.
- dm_preview_scheduler.c/.h: bounded decode queue, cancellation, tokens, timestamp scheduling and memory budget.
- dm_quicklook.c/.h: path validation, Windows argument quoting, Bridge/QuickLook process launch.
- dm_settings.c/.h: defaults loading, validation, SQLite persistence, migration and reset behavior.

These are candidate modules, not a request to create empty scaffolding. Add a module only when it owns coherent logic and has explicit interfaces/tests. Preserve UI-thread ownership of GDI resources. Decode workers return immutable result data and post messages.

## 12. Google AI Studio implementation sequence

Do not blindly rewrite the whole application. Pull the latest main branch, record the exact starting SHA, read all required MD files, inspect the current code again, run existing tests, and implement in these stages:

**Stage 0 — Baseline and preservation**
- Read AGENTS.md, AI_HANDOVER.md, BUILD_AND_RELEASE.md, DEPENDENCIES.md, GUI_RETOUCHING.md, BUILD_DIAGNOSTICS.md, this document, SETTINGS_MENU_SPEC.md and WORKFLOW_UPDATE_REQUEST.md.
- Run current native tests/build and separate npm checks if the web console is changed.
- Preserve C17, bookmarks, .xcache, HKCU-only Explorer integration and portable packaging.

**Stage 1 — Flicker and paint foundations**
- Add back-buffered painting, correct WM_ERASEBKGND handling, dirty rectangles, WM_SIZE and WM_DPICHANGED.
- Centralize layout/hit-test calculations.
- Add focus-aware keyboard routing.
- Acceptance: resize, scroll and frame updates do not flash or repaint unrelated panes.

**Stage 2 — Navigation and responsive layout**
- Add folder tree, Back/Forward/Up/Home, breadcrumb, address field, history, folder entries, sort and refresh.
- Make navigation pane and inspector resizable/hideable.
- Acceptance: browse several real folder levels and navigate back/forward without relying on bookmark dialog.

**Stage 3 — Gallery scheduler and five-second preview**
- Add per-card preview state, bounded scheduler, silent first-five-second video, animated GIF/WebP timing, off-screen pause/release and stale-result checks.
- Keep poster visible while decoding.
- Acceptance: multiple visible cards play smoothly, without audio or full-window flashes, and stale workers cannot replace the latest selection.

**Stage 4 — Format support**
- Expand candidate video extensions and verify video streams through FFmpeg.
- Add APNG using tested FFmpeg support or a justified smallest decoder dependency.
- Acceptance: fixtures verify static PNG, APNG, GIF, WebP and supported video families.

**Stage 5 — QuickLook**
- Add Spacebar full-path handoff, executable/Bridge configuration and safe Unicode process launch.
- Acceptance: configured QuickLook opens the correct selected file with spaces and Unicode in its path.

**Stage 6 — Settings and toolbar customization**
- Add defaults loader, all settings categories, SQLite persistence, toolbar drag reorder/show-hide/separators/overflow/reset.
- Acceptance: choices survive restart and resetting preferences does not affect bookmarks or cache.

**Stage 7 — Polish, package and verification**
- Finish visual consistency, accessibility/focus, status feedback, error handling and DPI behavior.
- Apply only the focused build/package updates in WORKFLOW_UPDATE_REQUEST.md.
- Update relevant docs/changelog; inspect the exact Windows workflow run and artifact.
- Clearly distinguish implemented, locally tested and Windows-CI-verified items.

## 13. Acceptance checklist

- [ ] Native program remains strict ISO C17 and uses the existing MSVC x64 + Ninja + vcpkg strategy.
- [ ] Double-buffered paint; no whole-window invalidation on every preview frame.
- [ ] Scroll and animation update only the required viewport/card rectangles.
- [ ] Responsive WM_SIZE and WM_DPICHANGED layout.
- [ ] Toolbar can reorder, show/hide, separate, overflow and reset, with preferences persisted.
- [ ] Folder tree, breadcrumbs/address bar, Back, Forward, Up, Home and Refresh work on real directories.
- [ ] Visible eligible cards play their first five seconds, always muted; off-screen/minimized cards pause/release.
- [ ] Frame timestamps are respected; scheduler is bounded and obsolete results are discarded.
- [ ] Animated GIF, animated WebP, APNG and still PNG are correctly distinguished and tested.
- [ ] Video formats supported by the actual shipped FFmpeg configuration are discovered and decoded; audio-only is excluded.
- [ ] Space opens the selected file's full absolute path in configured QuickLook/Bridge.
- [ ] Complete Settings UI uses loaded defaults and persistent SQLite overrides.
- [ ] Existing bookmarks, thumbnail cache integrity and HKCU Explorer integration remain intact.
- [ ] CTest covers decoder, scheduler, navigation, quoting, settings, toolbar/layout and existing cache behavior.
- [ ] Windows Actions validates compile/link/test/install/self-check/archive/artifact.
- [ ] Documentation accurately records what is implemented and what has actually been verified.

## 14. Explicit boundaries

- Do not replace native desktop app with React/Vite console.
- Do not introduce C++ or a new UI framework.
- Do not add audio playback to gallery preview.
- Do not play video beyond the first five seconds in gallery tiles.
- Do not decode full-size/full-length videos for every card.
- Do not create unbounded decode threads.
- Do not hard-code QuickLook install paths or bundle QuickLook/Bridge.
- Do not widen Explorer registry work beyond HKCU.
- Do not change .xcache semantics or erase settings/bookmarks during cache purge.
- Do not rewrite the GitHub Actions workflow; follow WORKFLOW_UPDATE_REQUEST.md.
- Do not claim any requested behavior works until source and tests demonstrate it and Windows CI results are inspected.


## 15. Post-implementation source audit and current status (2026-11-29)

This specification remains the target contract, but the latest source and Windows CI audit found that not every requested feature is complete. The current authority for feature status and repair order is [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md).

Important corrections to earlier completion assumptions:

- Windows Run #17 compiled and linked the native application and five test executables, but CTest passed only 2/5. The path/format and navigation/Quick Look tests failed on POSIX path assumptions in a Windows run; the decoder smoke test failed on multi-frame APNG.
- APNG must remain marked unverified until the multi-frame decoder test passes.
- GIF source contains a use-after-free: `gif->ImageCount` is accessed after `DGifCloseFile()`. Capture metadata before close and test cleanup paths.
- Audio-only waveform/sample visualization and hover/VU treatment are not implemented in the audited source.
- JPEG/JPG and broader still-image format recognition are incomplete.
- Optional DJV image-sequence launch, Everything Search integration and Browse Location context action were not found.
- Current cache placement is application-level (`%LOCALAPPDATA%\\DynamicMedia\\.xcache`, with portable `.xcache` beside the executable), not the previously requested hidden per-media-folder `.Xcache`. Resolve the ownership/migration design before changing the cache implementation.
- Back-buffer painting, dirty-rectangle invalidation and bounded preview scheduling are implemented architecturally, but real interactive flicker/performance behavior still needs manual Windows validation.

Do not mark the checklist in this specification complete merely because the corresponding source module exists. Require passing tests and, for UI behavior, manual verification in the Windows desktop application.


## 2026-11-30 — Visual redesign addendum: interactions, media fidelity and materials

The next full interface upgrade must include all requirements in `docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` Sections 14–15. These extend, rather than replace, the existing navigation, gallery, inspector, toolbar, settings and preview architecture.

New specifics: OLE `IDropTarget` for non-destructive Explorer drops; audio-only hover preview with a short dwell and one WASAPI stream while retaining current focus animation; correction of the PNG scaler misnamed as bilinear (it is nearest-neighbour) and a separate high-resolution selected still-image pipeline; Efficient/Balanced/High/Custom poster/FPS/edge/worker/memory profiles; DWM Mica/Acrylic with fallback and deliberate alpha/tint treatment; folder and preview statistics; font-combination profiles; and exact asset directories plus C17 module boundaries.

The PNG issue is source-grounded: still PNG goes through `decode_png_file()` and `scale_bgra_bilinear()`; thumbnail bake defaults to 256 px; the inspector can show that poster for still media. The final GDI fit uses HALFTONE but cannot recover information from an already downsampled source. The audio issue is also source-grounded: waveform/VU is decoded/rendered, but there is no audio output service. All new items remain specifications until the source changes are made and Windows/manual tests pass.
