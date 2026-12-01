# Dynamic Media — Professional Desktop Visual Redesign & Infinite Preview Specification

**Audit baseline:** main commit ae6c40f9863b5aa06832a636e502c32e60ba1242 (2026-11-30).
**Target:** native Windows x64 C17/Win32 desktop application. The React/Vite setup console is separate.
**Status:** source audit and specification only. This update does not implement source code, icons, themes, splash screen or looping.

## 1. Executive direction

Make Dynamic Media feel like a professional Windows media workstation, not a generic dark file browser. Use calm neutral surfaces, strong readable typography, consistent iconography, restrained accent colour, deliberate spacing and a media-first gallery. Preserve the smooth live preview and the native C17/Win32 architecture. Do not replace the desktop with React or a WebView.

New central requirement: add an explicit Infinite loop choice for live previews. For video, repeat the already-decoded five-second muted preview segment. Do not decode the entire video, reopen FFmpeg on each repeat, or allocate another copy of frames per loop. The five-second cap and muted policy remain in force.

## 2. Source audit and findings

The recursive repository tree and the current native source, settings, layout, scheduler, decoder, tests, resources and setup-console boundary were inspected at this baseline.

| Source | Responsibility and redesign impact |
|---|---|
| native/src/dm_main.c | Win32 lifecycle, painting, gallery timer, preview workers, navigation and UI orchestration. Integrate theme resources, splash lifecycle, playback policy and loading states here without making it monolithic. |
| native/src/dm_dialogs.c | Settings and toolbar dialogs, control creation, GDI fonts/brushes and painting. Main target for Appearance dialogue redesign. |
| native/src/dm_settings.c and native/include/dm_settings.h | Settings defaults, parsing, validation and SQLite persistence. Add stable theme, contrast, font and loop settings here. |
| native/src/dm_ui_layout.c and native/include/dm_ui_layout.h | DPI-aware rectangles, toolbar sizing/overflow, pane geometry and hit testing. Preserve as the geometry source of truth. |
| native/src/dm_preview_scheduler.c and native/include/dm_preview_scheduler.h | Bounded queue, playback state, frame stepping and memory accounting. Infinite repeat belongs here. |
| native/src/dm_decoder.c and native/include/dm_decoder.h | FFmpeg/GIF/WebP/APNG/still decoding and frame timing. Decode once; return usable timing/loop metadata. |
| native/src/dm_db.c and native/include/dm_db.h | SQLite settings, bookmarks and cache persistence. Use existing key/value persistence. |
| native/src/dm_navigation.c and native/include/dm_navigation.h | Folder navigation, history, breadcrumbs and media listing. Preserve behavior. |
| native/src/dm_paths.c and native/include/dm_paths.h | Windows paths and folder-local .Xcache/fallback. Do not alter cache ownership as a visual task. |
| native/src/dm_integrations.c and native/include/dm_integrations.h | Browse Location, DJV and Everything integrations. Add consistent icon actions, not new external dependencies. |
| native/src/dm_quicklook.c and native/include/dm_quicklook.h | QuickLook/Bridge handoff. Preserve safe full-path launch. |
| native/src/dm_shell.c and native/include/dm_shell.h | HKCU-only Explorer integration. Preserve registry scope. |
| native/src/dm_watcher.c and native/include/dm_watcher.h | Folder watcher. Integrate refresh/loading feedback without blocking. |
| native/include/dm_types.h | Shared media and frame types. Keep UI-specific state out where possible. |
| resources/defaults.ini, resources/dynamic_media.rc, resources/app.manifest | Defaults, native resources and DPI configuration. Extend for themes/icons/splash. |
| tests/test_settings_and_layout.c | Settings/layout regression coverage. Add palette and responsive-layout tests. |
| tests/test_decoder_smoke.c | Decoder regression coverage. Add loop timing tests. |
| tests/test_db_and_xcache.c | Cache and database tests. Verify settings migration does not damage cache/bookmarks. |
| src/App.tsx and src/index.css | Separate React/Vite setup console. Not the native desktop UI. |

### 2.1 Confirmed playback behavior

The scheduler currently has separate behavior for video and animated images:
- Video stops at DM_GALLERY_PREVIEW_MAX_MS (five seconds), marks the segment finished and holds the last frame. The code comment explicitly says video never loops.
- GIF/WebP/APNG playback advances frame delays and uses the loop_animated_images boolean plus embedded loop_count. Zero is treated as infinite; finite source loop counts are respected.
- The gallery timer in dm_main.c runs at a 16 ms cadence, clamps elapsed time and invalidates only changed visible card and inspector rectangles.
- Decode is bounded by the preview scheduler and reuses decoded frame buffers during playback.

Therefore the missing feature is not basic animated image looping; it is a consistent user-selectable loop policy that also supports infinite video preview repetition.

### 2.2 Confirmed visual behavior

- Appearance currently offers Dark/System/Light, five accent colours, scale, density, tile size, pane visibility and toolbar label mode. There is no full palette editor, text contrast mode, font preference or five-theme preset library.
- Settings creates Segoe UI and Consolas fonts but applies fixed GDI brushes and text colours. A real theme needs central semantic tokens used by all windows and dialogs.
- Toolbar sizing already supports icon-only mode, Automatic labels and overflow. Build on it rather than replacing stable command IDs/customisation.
- The gallery already has an .Xcache preparation banner. Extend the existing activity model rather than adding a competing cache pipeline.
- The setup console's slate styling is separate and must not dictate the native desktop palette.

### 2.3 Preserve

Strict ISO C17, Win32 native UI, folder navigation/history/search/sorting/bookmarks, toolbar command IDs/customisation/overflow, five-second muted video preview, bounded worker and memory budgets, stale-result rejection, dirty-rectangle painting, folder-local .Xcache and fallback, QuickLook, optional integrations, HKCU-only Explorer integration, DPI and keyboard accessibility.

## 3. Infinite live preview

### 3.1 User controls

Add Settings > Gallery & Playback loop policy:

| Mode | Behavior |
|---|---|
| Source | Respect embedded animation loop metadata; video preview segment plays once. |
| Loop | Repeat preview content while retaining documented finite-source behavior. |
| Infinite | Ignore finite embedded loop counts and repeat decoded preview frames indefinitely. |
| Off | Play once and hold the final frame. |

Make Infinite a visible, ordinary setting, not a hidden advanced option. A simpler first release may expose Loop live previews plus a Source/Infinite selector. Add a repeat control to the selected/hovered preview overlay with distinct Off, Source and Infinite states, tooltips and accessible names.

### 3.2 Format semantics

**Video:** continue decoding no more than the existing five-second muted segment at configured frame rate and maximum preview dimension. Infinite repeats that same segment. It is not a full-length video loop. Reuse decoded frames; do not reopen FFmpeg or seek/redecode per repeat.

**GIF/WebP/APNG:** Source respects embedded loop metadata; Infinite overrides finite loop counts; Off stops after the final frame. Reuse the existing decoded sequence.

**Still images/audio:** stills remain static. Audio remains a waveform and visual L/R VU representation only; do not add gallery audio playback.

### 3.3 Seamless boundary quality

An infinite repeat can still have a visible jump if the source's end and beginning differ. Implement in two steps:
1. Reliable infinite repeat: when the final frame duration expires, return to frame zero and preserve residual elapsed time. Do not set finished_segment.
2. Optional boundary blend: after stable looping, consider a 120–200 ms visual crossfade. Keep it off by default because unrelated scenes can ghost. Describe it as a transition, not a mathematically seamless loop.

Do not add arbitrary full-video range decoding in the first release. A later in/out range editor can be considered after profiling.

### 3.4 Scheduler integration

Replace the single boolean loop_animated_images argument with a typed policy such as DmPreviewLoopMode { SOURCE, LOOP, INFINITE, OFF }. Keep enum names/order consistent with project conventions and persist stable string values.

At the end of a video segment, Infinite/Loop wraps to frame zero; Source/Off holds the final frame. For animated formats, Source reads embedded loop metadata, Infinite always wraps and Off never wraps. Define Loop finite-count semantics clearly.

Preserve residual time when a timer tick crosses a frame or loop boundary. Use PTS and frame duration for video and per-frame delay for animated images. Bound catch-up work, guard zero/invalid delays, and safely handle one-frame media. Do not accumulate timing drift.

Add gallery.loop_mode and optionally gallery.blend_loop_boundary. Migrate legacy gallery.loop_animated_images: true maps to compatible animated-image source looping; false maps to Off. Preserve all unrelated user preferences.

### 3.5 Preview overlay

On hover/selection only, show Play/Pause, Loop mode, video elapsed/segment time, Muted indicator, and optionally QuickLook for the selected card. Keep controls subtle when idle. Use 28–32 DIP hit targets, tooltips, keyboard focus and accessible names. Overlay clicks must not swallow ordinary card selection outside their hit areas.

### 3.6 Tests

Test video one-pass/hold, video Infinite wrap, five-second cap, always-muted behavior, finite animated source loop, Infinite overriding finite metadata, Off, invalid loop metadata, one-frame media, large timer deltas, residual-time handling, stable memory across many loops, off-screen pause, re-entry and stale worker rejection.

## 4. Professional workspace layout

Use a native creative-tool aesthetic: restrained 4–6 px corner radii, thin separators, calm surfaces, consistent hover/focus/selected states and no excessive gradients or giant dashboard cards. Media must remain the visual focus.

Recommended hierarchy:
- **Application strip:** compact app mark/name and current workspace context. Keep standard Windows window controls.
- **Command bar:** icon-led groups for Navigation, Organize, View, Preview and Tools. Wide windows show icon + short label; medium/narrow windows use icons with tooltips and overflow. Group related actions with separators, not every button.
- **Location row:** breadcrumbs left, search right; Ctrl+L edit mode and Ctrl+F search remain intact. Avoid duplicate path text.
- **Left navigation:** Quick Access, pinned locations, This PC/drives and optional network with small category icons and readable labels.
- **Center gallery:** media-first cards, consistent aspect handling, readable filename and concise metadata, clear selection outline, distinct folder styling.
- **Right inspector:** larger preview stage, filename/type, grouped metadata, and consistent QuickLook/Reveal/DJV/Everything action row.
- **Status/activity:** item count, selection, cache state and current operation. Use compact progress feedback.

Maintain existing DPI-aware layout/hit-test calculations. Collapse inspector first, then navigation, before gallery width becomes unusable. Use 8/12/16/24 DIP spacing. Measure text instead of estimating long labels. Keep a minimum window width and predictable pane restoration.

## 5. Generated icon system

### 5.1 Asset specification

- Canonical vector artboard: 24 × 24 units, transparent background, 2-unit safe margin.
- Stroke: 1.75–2.0 units, rounded caps and joins; consistent optical weight.
- Single-colour outline with selective solid fill for primary silhouettes. No gradients, shadows, words, letters or embedded labels.
- Export PNGs at 1x/1.5x/2x/3x or appropriate multi-resolution ICO. Keep source SVGs in resources/icons/source and generated native assets in resources/icons. No runtime downloads.
- Toolbar glyph 16/20/24 DIP; navigation 16 DIP; settings categories 18–20 DIP; empty/loading states 32–48 DIP.
- Use theme icon foreground; active state uses accent; disabled state uses disabled token. Keep icon metaphor identical across toolbar, menu, inspector and settings.
- Do not use emoji, Wingdings, private-use characters or assumptions about Segoe MDL2 glyph availability.
- Every icon-only button needs a tooltip, keyboard focus ring, accessible name and checked state where it is a toggle.

### 5.2 Required icon inventory

| Command | Visual construction | Accessible tooltip |
|---|---|---|
| App mark | Overlapping media frames with small play accent | Dynamic Media |
| Back / Forward | Left / right chevron arrow | Back / Forward |
| Up / Home | Folder with up arrow / house with bookmark notch | Up one folder / Quick Access |
| Bookmark | Ribbon outline; filled when pinned | Add or remove bookmark |
| Refresh | Circular arrow | Refresh folder |
| Search / Clear | Magnifier / circled X | Search this folder / Clear search |
| Sort / Filter | Descending lines / funnel | Sort / Filter media |
| Grid / Details | Four squares / lines with leading squares | Grid view / Details view |
| Tile size | Four squares with one enlarged | Tile size |
| Navigation / Inspector | Split-pane glyphs | Toggle navigation / inspector |
| QuickLook | Eye in rounded frame | Preview selected item |
| Reveal | Folder with outward arrow | Show in File Explorer |
| DJV / Everything | Film frame with external arrow / magnifier over lines | Open image sequence in DJV / Search with Everything |
| Settings / Customize | Gear / sliders with grip marks | Settings / Customize toolbar |
| Overflow | Three horizontal dots | More commands |
| Play / Pause | Triangle / two vertical bars | Play preview / Pause preview |
| Loop / Infinite | Chasing arrows / loop arrows with infinity mark | Loop preview / Loop indefinitely |
| Muted / Audio | Speaker with slash / waveform bars | Preview muted / Audio activity (visual only) |
| Image / Video / Animated / Folder / Drive | Mountain frame / film frame / stacked frames / folder / drive | Corresponding media or location type |
| Cache / Loading | Storage stack / circular progress | Cache / Loading |
| Success / Warning / Error / Info | Check circle / alert triangle / X circle / info circle | Corresponding status |
| Reset / Colour / Font / Contrast / Theme | Undo arrow / eyedropper / drawn A / split light-dark circle / swatches | Corresponding setting |

Do not remove wording from destructive or ambiguous commands. Clear cache, remove bookmark and reset all must retain explicit labels and confirmations. Replace repetitive toolbar wording only; preserve headings, settings labels, metadata and explanatory status text.

## 6. Theme engine and five colour schemes

### 6.1 Central palette

Create native/include/dm_theme.h and native/src/dm_theme.c. Use semantic tokens: window_bg, surface_1, surface_2, surface_3, border, text_primary, text_secondary, text_muted, text_disabled, accent, accent_hover, accent_pressed, selection_bg, focus_ring, success, warning, error and overlay_scrim.

Resolve one DmThemePalette for the main window and all dialogs. Replace scattered hard-coded RGB values. Cache brushes, pens and fonts; recreate them only when theme or DPI changes. Do not allocate GDI resources on animation timer ticks. Release old resources only after they are no longer selected into a DC.

### 6.2 Five presets (editable)

| Preset | Window | Surface 1 | Surface 2 | Surface 3 | Primary text | Secondary text | Accent |
|---|---|---|---|---|---|---|---|
| Graphite Studio (recommended) | #171A20 | #202630 | #29313D | #11161D | #F2F5F9 | #B8C2D0 | #54A6FF |
| Arctic Slate | #F3F6FA | #E8EDF4 | #FFFFFF | #DDE5EF | #17212F | #526174 | #1769D2 |
| Carbon Cyan | #111820 | #18232D | #22313D | #0C131A | #F1F7FA | #B3C5D0 | #38C6D9 |
| Forest Night | #151C19 | #1D2923 | #29372F | #101713 | #F0F5F0 | #B8C8BC | #65C58A |
| Warm Sand | #24211D | #302B25 | #3B342C | #1B1815 | #FAF3E8 | #D0C2AE | #E2A65A |

Define separate border, focus and semantic status colours for every preset. Do not use the accent as success/warning/error. In particular, do not use black text on dark blue/slate surfaces.

### 6.3 Automatic text inversion (default ON)

Text colour mode: Automatic / Light / Dark / Custom. Automatic evaluates each UI surface's relative luminance and chooses the foreground with the higher contrast ratio. Target at least 4.5:1 for normal text and 3:1 for large text and essential UI boundaries. This applies only to application UI, labels and icons; never alter media pixels.

Custom mode exposes primary and secondary text colours. Icon colour can be Automatic / Match text / Custom, with optional accent treatment for selected icons. If manual colours produce low contrast, warn the user and let them decide; do not silently overwrite their choice.

### 6.4 Manual colour editing

Appearance page must offer preset cards, Edit Current Theme, semantic colour rows, swatches, HEX and RGB fields, native colour picker, reset-colour, reset-theme and Save as Custom Theme. Include a live sample of toolbar, navigation, selected gallery card, inspector, buttons, text and disabled state. Validate input and retain the last valid value while editing. Cancel restores the prior theme; Apply previews; Save & Close persists. Theme JSON import/export is optional and must be schema-validated; never treat a theme file as executable code.

Suggested keys: appearance.theme_preset, appearance.custom_palette, appearance.text_colour_mode, appearance.text_primary_custom, appearance.text_secondary_custom, appearance.icon_colour_mode, appearance.font_family, appearance.font_size_pct and appearance.font_weight. Migrate existing appearance.theme/accent_color safely. Keep existing SQLite app_settings persistence and ensure defaults.ini is actually loaded.

## 7. Typography

Use Segoe UI Variable when installed, then Segoe UI, then system message font. Use Segoe UI Variable Display/Segoe UI Semibold for headings. Use Cascadia Mono if installed, otherwise Consolas, only for numeric metadata, dimensions and diagnostics. Do not use monospace for ordinary filenames and labels.

Recommended normal UI size 11–12 pt equivalent, dense controls 9.5–10.5 pt, section headings 14–18 pt. Offer System / Segoe UI Variable / Segoe UI where installed, size 90/100/110/120/130%, and Standard / Slightly stronger weight if consistently supported. Apply DPI scaling once; avoid double scaling. Do not use very thin weights or all-caps labels as default.

## 8. Appearance dialogue redesign

Retain the existing settings category model and Apply/Save & Close/Cancel/Reset semantics. Use a left category navigation list with small icons and labels, and a scrollable right content area. Appearance sections: Theme Presets; Custom Palette; Text & Icon Contrast; Typography; Accent & Selection; Layout Density/Tiles/Panes; Toolbar Labels & Icons.

Footer actions remain Reset Category, Reset All (confirmation), Apply, Save & Close and Cancel. Add inline explanations. Do not compress the page into a fixed-height stack; use scrolling. Use compact colour swatches with adjacent edit actions rather than opening a large modal for every colour.

## 9. Startup splash and preloader

Add a small branded startup window with app mark, Dynamic Media name, short descriptor, subtle progress indicator, truthful status line and muted version/build text. No oversized artwork, marketing copy or forced long animation. Avoid a flash on very fast startup; a 250–350 ms minimum visibility threshold may prevent flicker but must not add meaningful artificial delay.

Show actual stages: initialize Win32/common controls and DPI; resolve paths; open SQLite and load settings/bookmarks; resolve theme/GDI resources; initialize decoders and scheduler; restore Quick Access/last folder; enumerate folder and inspect cache freshness; reveal workspace and schedule visible previews. Use indeterminate progress when exact work count is unknown; never invent percentages.

Extend existing .Xcache preparation UI and per-card states: Scanning folder; Preparing previews X/Y; small card skeleton/spinner; neutral file-type placeholder; Preview unavailable warning; Ready. Keep navigation responsive. Reuse current safe cancel behavior and background worker generation checks.

Suggested module: native/include/dm_splash.h and native/src/dm_splash.c with show, set-stage, set-progress and close functions. Keep the UI message pump running. Slow work must not freeze the splash; use completion messages and startup generation tokens. No detached worker may outlive app state.

## 10. Modular integration plan (not runtime injection)

Interpret code injection as integrating new modules into this codebase. Do not use runtime DLL injection, process injection, API hooking or patching Explorer.

Suggested modules: dm_theme.c/h for palettes/contrast; dm_icons.c/h for icon registry/resource loading/drawing; dm_splash.c/h for staged startup; optional dm_ui_components.c/h for shared button, badge, progress, skeleton and card drawing helpers.

Keep responsibilities clean: dm_main orchestrates; dm_dialogs builds dialogs; dm_ui_layout computes geometry only; dm_settings parses/validates/persists; dm_preview_scheduler owns playback state; dm_decoder decodes frames; dm_theme resolves colours; dm_icons renders assets and metadata. Add new modules to CMakeLists.txt and tests. Do not turn dm_main.c into a monolithic rewrite.

GDI safety: cache resources; rebuild on theme/DPI changes; delete old objects after deselection; pair every DC/bitmap/brush/pen/font/icon with cleanup; keep painting on UI thread; keep decode/filesystem work on bounded workers; preserve dirty rectangles; handle WM_THEMECHANGED, WM_SYSCOLORCHANGE, WM_SETTINGCHANGE and WM_DPICHANGED as applicable.

## 11. Test and acceptance plan

Pure C17 tests: all five palettes have valid tokens; HEX parser rejects malformed input; luminance/contrast math; auto text chooses stronger contrast; manual low-contrast warning; legacy key migration; custom palette/font persistence; reset does not affect bookmarks/cache; toolbar geometry matches icon sizes; all icon commands have accessible names; overflow retains stable command IDs.

Loop tests: video off/source holds last frame; Infinite wraps; video remains five seconds and muted; animated finite source loops respect metadata; Infinite overrides finite count; Off stops; one-frame/invalid metadata safe; large delta preserves residual time; memory does not grow across loops; off-screen pause/re-entry and stale worker rejection remain correct.

Splash tests: closes on success and failure; no orphaned worker; no frozen message pump; fast startup avoids flash; progress is truthful/monotonic; unknown work is indeterminate; folder cancel returns immediately and cache remains valid.

Manual Windows checks: 100/125/150/200% DPI; all themes across main window/dialogs/menus/tooltips/splash; custom text colours; font sizes; long filenames; narrow window; first/warm launch; read-only/removable folder; several minutes of repeated video and animation; rapid folder switching; minimize/restore; shutdown while work is active; CPU/memory stability; no gallery audio.

Definition of done: Infinite works for video and animated formats using already-decoded frames; theme presets and custom colours render consistently; automatic contrast is default; icons are consistent and accessible; startup/loading feedback is truthful and non-blocking; Settings apply/save/cancel/reset works; existing navigation/cache/integrations remain functional; Windows CI/package and manual visual tests pass.

## 12. Phased implementation

0. Capture current screenshots and establish a Windows CI baseline.
1. Add typed loop policy, legacy migration and scheduler tests.
2. Add semantic theme module, five presets and contrast calculations.
3. Apply palette to main window and all native dialogs; add manual colour editor.
4. Add font settings and redesigned Appearance page.
5. Generate local vector icon family, registry, tooltips and accessibility names.
6. Refine workspace, inspector, toolbar and loading/error/empty states.
7. Add non-blocking splash and staged preloader.
8. Run Windows CI, package/self-check and manual Windows DPI/performance validation.

## 13. Implementing-agent handoff

Read AGENTS.md, AI_HANDOVER.md, GUI_RETOUCHING.md, SETTINGS_MENU_SPEC.md, DESKTOP_REDESIGN_IMPLEMENTATION.md and this document before coding. Treat this as an implementation contract, not a mock-up request. Work in the native C17 desktop target. Preserve the working preview engine and add functionality incrementally. Build and test each phase, migrate settings safely, update docs and distinguish implemented, unit-tested, Windows-CI-verified and manually verified status. Never claim visual validation without running the executable on Windows.
## 14. New source-audited requirements — drag/drop, audio hover, PNG sharpness, quality and material surfaces

**Audit revision:** 2026-11-30, main commit `8baca7018668ba693fe9b65f6e4a4163c655c7e7`.
**Status:** specification only. These additions do not implement source code or generate asset files.

### 14.1 Drag-and-drop support

Dynamic Media should accept practical Windows Explorer drag-and-drop operations throughout the native workspace. Treat the application as a media browser, not a file importer: the default operation is to navigate to, select or bookmark a filesystem path. It must never silently copy, move, rename, delete or modify dropped source files.

**Preferred implementation:** a dedicated C17 module, `native/include/dm_dragdrop.h` and `native/src/dm_dragdrop.c`, implementing the COM `IDropTarget` interface. Register the main window with `RegisterDragDrop`, consume the Shell `CF_HDROP` format through `IDataObject`, and use Unicode paths throughout. The Shell drag/drop documentation requires OLE initialization for this path; use `OleInitialize` on the UI STA instead of treating the existing plain `CoInitializeEx` call as sufficient for OLE drag/drop, and pair initialization with `OleUninitialize`. Revoke the target before window destruction. A `WM_DROPFILES`/`DragAcceptFiles` fallback may be used only if OLE registration is unavailable, but it provides less nuanced target feedback.

**Target behavior:**
- Drop one folder onto a navigation-tree folder row or the empty gallery background: navigate to that folder and highlight its tree node.
- Drop one folder onto the Quick Access/bookmarks region or a clearly marked bookmark target: add it as a bookmark. Show a non-modal success indication; do not navigate unless the user drops onto the gallery/navigation target.
- Drop one supported media file onto the gallery or inspector: navigate to its containing folder and select that file. If it is already in the current folder, change selection without reloading the folder.
- Drop several files from the same parent folder: navigate to the shared parent and select/highlight the dropped entries. Preserve the existing file sort order; do not reorder the user's files.
- Drop items from multiple parent folders: do not silently choose one. Show a concise notification that the selection spans multiple folders and ask the user to drop one folder group at a time. A future temporary multi-folder collection view is optional, not a first-release requirement.
- Drop unsupported file types: allow navigation and selection where the file is a normal filesystem item, then show the existing unsupported-preview state. Do not execute the dropped file.
- Drop onto an invalid/destructive/unmapped surface: return `DROPEFFECT_NONE` and display the normal forbidden cursor.

**Drag feedback and safety:**
- Use `DragEnter`, `DragOver`, `DragLeave` and `Drop` for clear target highlighting. Highlight only the current target region (tree row, bookmark target, gallery or inspector), with an accessible label such as `Open folder`, `Bookmark folder` or `Preview file`.
- Return a non-destructive effect (`DROPEFFECT_LINK` for the browse/reference behavior, or `DROPEFFECT_NONE` when invalid). Never advertise Move. Do not use `DROPEFFECT_MOVE` or modify the Shell source data object.
- Accept `CF_HDROP` with Unicode `DragQueryFileW`-equivalent extraction. Validate path lengths, item count, existence and file/directory attributes. Set a conservative batch limit (for example 256 paths) and show a friendly message for larger batches.
- Normalize paths using existing `dm_paths` routines; compare paths case-insensitively with the existing Windows-aware helpers. Respect UNC and removable-drive paths.
- Never recursively scan an arbitrary dropped directory during `DragOver`; perform navigation/enumeration only after Drop is committed.
- Avoid blocking the UI thread while enumerating a large folder. Hand off work through the existing worker/generation system and reject stale results.
- Provide keyboard alternatives already supported by the app (Open, Add Bookmark, QuickLook) so drag/drop is not the only route.

**Integration locations:** register/revoke in `native/src/dm_main.c` during main-window creation/destruction; keep OLE COM interface and data-object handling in `dm_dragdrop.c`; delegate navigation and bookmarking to existing `dm_navigation`, database and main-window action functions. Add the new module to `dm_core` in `CMakeLists.txt`. Do not put COM/drop logic into `dm_ui_layout.c`.

**Tests:** pure helper tests for path grouping, mixed-parent rejection, extension-independent selection, Unicode path conversion, duplicate paths and invalid paths; a Windows manual test matrix for Explorer file/folder drag, UNC paths, removable drives, multiple files, cancellation, tree/bookmark/gallery/inspector targets and app shutdown while a folder load is running.

### 14.2 Audio file hover playback — audio files only

**Current source finding:** audio is presently visual-only. `dm_decode_audio_waveform()` in `native/src/dm_decoder.c` uses FFmpeg to produce an in-memory waveform summary; `dm_main.c` updates the existing VU/wave animation on hover/selection. No actual audio output service was found. The current inspector metadata describes audio as `Muted Preview`, and the gallery badge logic treats audio and video as muted together. This must change when hover playback is implemented.

**Desired interaction:**
- Enable automatic audio hover preview by default on first launch, because it is an explicit product requirement. Add an easy global `Audio hover preview` toggle and a visible per-card speaker/mute control.
- Start only when the pointer remains over an actual `DM_MEDIA_AUDIO` card for about 300 ms. The dwell delay prevents accidental sounds while the user moves across a busy grid.
- Play a short preview segment from the beginning (recommended default: maximum 5 seconds). Do not loop the audio clip. Re-entering the card may start the sample again; remaining over a card after the sample completes must not restart it repeatedly.
- When the pointer leaves the card, moves to another item, the user scrolls away, navigates to another folder, minimizes/deactivates the app or toggles mute, fade/stop the active sample promptly (recommended fade 80–120 ms).
- Allow exactly one audio preview stream at a time. Hovering a second audio card cancels/fades the first and schedules the new one after the dwell delay. Never overlap multiple hover previews.
- Keep gallery video previews strictly muted. Never play video audio, even when the source video contains an audio stream. Never play sounds when hovering PNG/JPEG/BMP/TIFF, GIF, APNG, WebP, folders or other non-audio entries.
- Do not start audio on app launch, folder load, selection alone, keyboard navigation or a stationary pointer over a non-audio item. The trigger is sustained pointer hover over audio only.
- Use a conservative app-level preview gain (recommended default 30%, adjustable 0–100%) without changing the Windows master volume. Keep a mute toggle available outside Settings.
- If the user disables audio hover preview, there is no sound output but the current waveform/VU focus animation remains as it is today.

**Preserve the existing focus animation:** the current audio waveform and animated L/R VU appearance is liked by the user and is not to be redesigned or removed. Continue its current hover/selected-card activation and dirty-rectangle update pattern. While real audio is playing, a small speaker/active indicator may be added; optionally drive the existing meter envelope from the actual playback stream, but keep its shape, position, animation character and colours consistent with the current focus treatment. If playback is disabled or the device is unavailable, the existing visual-only animation still works.

**Recommended implementation:** add `native/include/dm_audio_preview.h` and `native/src/dm_audio_preview.c`. Use FFmpeg to demux/decode the selected audio file and `libswresample` to convert decoded samples into a fixed output format (for example 48 kHz stereo float PCM). Render through Windows WASAPI shared mode (`IAudioClient`/`IAudioRenderClient`) so the app participates in the normal Windows audio mix. Keep the decode and playback thread separate from the UI thread. Use a small bounded PCM ring buffer (roughly 200–300 ms, not a whole-file buffer); decode only the required preview segment. Do not use `PlaySound` for this job: it is intended for small waveform files and loads the sound data into memory. Handle endpoint invalidation/device removal gracefully and stop without crashing.

Suggested settings keys: `audio.hover_preview_enabled=1`, `audio.preview_duration_ms=5000`, `audio.preview_volume_pct=30`, `audio.hover_delay_ms=300`, `audio.stop_fade_ms=100`. Validate and clamp values. Keep playback streaming state separate from the waveform cache; do not bake audio, PCM or waveform data into `.Xcache` thumbnails.

**Concurrency and cleanup:** a new hover event increments an audio request token. The audio worker must check that token before opening, decoding, queueing and rendering samples. On card exit, selection/folder change, app deactivation or shutdown, signal cancellation, drain/stop the render stream, release COM interfaces and buffers, and reject late callbacks. No worker may retain a pointer to a freed `DmMediaEntry`.

**UI changes:** remove the `MUTED` badge from audio cards. Keep `MUTED` on video only. Audio cards should show a speaker glyph whose states are `Preview on hover`, `Playing preview`, `Muted` and `Audio unavailable`. Inspector metadata should say `Hover preview` or `Preview muted` as appropriate, not `Muted Preview` unconditionally. Preserve the current waveform stage and add a small progress treatment only if it fits without clutter.

**Tests:** no playback from non-audio media; no playback until dwell threshold; start once per hover; no restart while stationary after the 5 s clip ends; stop on leave; one stream only; mute prevents output; app inactive/minimized stops; hover-to-hover handoff; decoder/device error fallback; ring-buffer bound; no whole-file PCM allocation; existing waveform/VU animation tests remain valid.

### 14.3 Static PNG / non-animated APNG sharpness — confirmed defect and repair

**High-confidence source finding:** `scale_bgra_bilinear()` in `native/src/dm_decoder.c` is named as a bilinear resampler, but its current sampling logic computes `sx = (x * sw) / dw` and `sy = (y * sh) / dh` and copies one source pixel. That is nearest-neighbour/point sampling, not bilinear interpolation. The ordinary PNG path calls this helper from `decode_png_file()`. `decode_apng_or_png()` routes ordinary PNG and a one-frame/poster request through `decode_png_file()`; only an identified multi-frame APNG gallery request uses the FFmpeg animation path.

Second contributing factor: `dm_decode_thumbnail()` calls `dm_decode_media_file(..., max_frames=1, ...)`, and the shipped default `thumb_max_dim` is 256 px. The main window's `blit_bgra_fit()` uses `SetStretchBltMode(HALFTONE)` for the final GDI fit, but static PNG is not scheduled as an animated preview. The selected inspector can therefore display the cached 256 px poster instead of a selected-image decode sized for the larger inspector stage. Stretching a small already-downsampled source cannot restore missing detail.

**Required repair — do not apply a sharpening filter as a substitute:**
1. Replace `scale_bgra_bilinear()` with a correctly implemented resampler or a wrapper over the already-linked libswscale. Rename the function to match its actual algorithm. Never use point/nearest sampling for photographic or general PNG thumbnails.
2. Use a fast, good-quality reduction path for small cached posters (for example `SWS_AREA` or `SWS_BICUBIC`), and a higher-quality option such as `SWS_LANCZOS` for high-quality selected-image resampling. Use `SWS_BICUBIC`/bilinear when enlarging only if enlargement is unavoidable; prefer not to upscale decoded images in the decoder. The exact choice should be benchmarked and tested. FFmpeg documents point as nearest-neighbour, area as area averaging and Lanczos as windowed-sinc resampling.
3. Preserve aspect ratio. Do not stretch to fill a non-matching box. Keep `blit_bgra_fit()`'s contain/fit behavior. If source dimensions are smaller than the target, display at native pixel size or use a deliberate user-selected upscale mode; do not claim extra detail.
4. Correctly handle alpha during filtering. For translucent PNG edges, filter premultiplied colour and alpha (or use a verified alpha-aware path) to avoid dark/bright fringes. Preserve the PNG alpha channel.
5. Keep color handling consistent. Test embedded sRGB/gamma/profile cases and ensure BGRA channel order is correct. Do not silently discard transparency.
6. Add a dedicated asynchronous selected-still-image preview for PNG, JPEG, BMP and TIFF. The gallery can continue to use the low-memory poster thumbnail; when a still image becomes selected, decode a higher-resolution image for the inspector stage and replace the poster when ready. Do not make every item full-resolution during folder scan.
7. Compute the selected preview target from the inspector stage's physical pixel size and DPI (for example, fit at up to 1.5–2× displayed stage dimensions, with a safe default long-edge ceiling around 1280 px and a configurable upper ceiling up to 2048 px). Keep original source dimensions in metadata. Do not decode multi-hundred-megapixel images into an unbounded full-size BGRA buffer; enforce maximum source dimensions/pixel count and a preview memory budget.
8. On selection change, cancel or invalidate the previous request using a selected-preview generation/request token. Show the existing poster immediately, then replace it with the higher-resolution result. Release the high-resolution buffer when the selection changes, or retain only a very small LRU (for example current plus one previous item) under a strict memory cap.
9. Keep the 256 px poster cache as a separate resource from selected preview. This makes the folder scan affordable while allowing a sharp inspector view. A user-selected larger poster-bake size remains optional, not the only way to improve inspector sharpness.
10. Update the `.Xcache` thumbnail algorithm version/freshness contract. Existing thumbnails made by nearest-neighbour sampling must be marked stale and regenerated gradually. Add a `thumbnail_resampler_version`/algorithm version to cache metadata or version the poster cache key. Do not wipe bookmarks, app settings, folder databases or source media. Do not make the same old cached image appear fresh merely because its dimensions and source mtime match.

**Important cache/memory observation:** folder loading currently checks the thumbnail database and loads cached BGRA thumbnail pixels into each `DmMediaEntry`. Do not respond to the inspector blur by blindly increasing every poster to 1024 px; that would multiply the number of thumbnail bytes resident for an entire folder. Keep posters modest and add a selected-image decode/LRU instead. Consider a bounded in-memory poster LRU that prioritizes visible cards and the selected item, while keeping all valid poster files on disk.

**PNG regression matrix:** normal RGB PNG, RGBA transparent PNG, grayscale, palette PNG, 16-bit PNG, large photographic PNG, line art/text PNG, one-frame APNG, valid multi-frame APNG, corrupt/truncated PNG and non-sRGB PNG. Use checkerboard/one-pixel lines, gradients, diagonals and text edges to detect point sampling, aliasing and alpha halos. Compare output dimensions, aspect ratio, alpha and sharpness. The ordinary still PNG must remain `is_animated=false`; only a valid multi-frame APNG gets animation. Keep the multi-frame APNG decoder path separate.

### 14.4 Quality and memory presets — preserve smoothness without unbounded RAM

Separate three things in Settings; they are not one slider:
- **Poster bake resolution:** persistent `.dmthumb` image edge stored on disk and later loaded for gallery cards.
- **Live animated/video preview quality:** maximum edge, target frame rate and retained preview-frame limit for the five-second segment.
- **Selected inspector still quality:** on-demand resolution for the one selected image; this must not force every gallery poster to be high resolution.

Add `Performance & Preview Quality` preset: Efficient / Balanced / High / Custom. Recommended initial default is **Balanced**, retaining the current smoothness target of 320 px and 15 fps while lowering concurrent decode jobs from the current four to two and setting a 96 MiB decoded-preview working budget. This is a conservative default: it avoids a large drop in visible smoothness while giving more predictable memory use. The poster cache stays 256 px by default; selected stills get their own on-demand high-resolution path.

| Preset | Poster bake edge | Live preview edge | Target FPS | Concurrent decode jobs | Suggested live-frame budget |
|---|---:|---:|---:|---:|---:|
| Efficient | 192 px | 240 px | 12 fps | 1 | 48 MiB |
| **Balanced (default)** | **256 px** | **320 px** | **15 fps** | **2** | **96 MiB** |
| High | 384 px | 480 px | 24 fps | 1 | 128 MiB |
| Custom | User-selected, bounded | User-selected, bounded | 8–30 fps | 1–4 (hard cap) | 32–256 MiB |

These are starting caps, not promises of a particular decode speed. Profile on low-memory Windows hardware and tune only with measured CPU/RAM results. Never exceed the selected memory cap just because a profile has more frame capacity.

**Frame memory estimate:** use `width × height × 4 × retained_frame_count` plus a safety factor for frame tables, scaler buffers and in-flight decode. For a square worst-case preview and a five-second segment, Balanced at 320 px/15 fps/approximately 77 frames is about 30 MiB for one retained sequence, about 60 MiB for two, before overhead; a 96 MiB cap provides modest headroom. High at 480 px/24 fps/approximately 122 frames is about 107 MiB for one sequence, which is why High is limited to one active job and a 128 MiB ceiling. Real landscape video consumes less than the square worst case.

**Enforce budgets before allocation:** reserve estimated decode memory when a job is admitted, including in-flight worker allocations. Release the reservation on success, error, cancellation or stale-result discard. Existing scheduler accounting after decoding is not enough to guarantee peak-memory bounds if several workers simultaneously allocate large frame arrays.

Apply target-FPS sampling to retained GIF/WebP/APNG frames as well as FFmpeg video frames. For GIF, continue compositing source frames correctly for disposal/transparency, but retain only the time samples needed for playback. Preserve timestamps/delays and the loop boundary. Do not simply discard arbitrary input frames without updating timing. Use an upper frame count no greater than `ceil(target_fps × 5 seconds) + a small timing safety margin` for the live segment, while keeping a defensive absolute cap.

Keep `thumb_max_dim=256` as the balanced poster default until the visible-card LRU is in place. High poster resolution is an optional disk-quality preference; never use it to solve the selected-inspector problem. Keep the five-second video segment, always-muted video and decoded-frame reuse rules fixed in every profile.

### 14.5 Material appearance — solid colour, Mica and Acrylic

Add an Appearance control named **Surface Material** or **Material Appearance** with an enable switch and a choice of:

| Mode | Intended surfaces | Behavior |
|---|---|---|
| Solid (default/fallback) | Entire app or selected panel | Fully opaque theme colour, including user-edited background colour. |
| Windows Mica | Main long-lived application window/title surface | Windows 11 system backdrop, subtly wallpaper-tinted and opaque; preferred classy main-window material. |
| Windows Acrylic | Transient menus, context menus, flyouts and optional small tool panels | Frosted, semi-transparent background. Keep text/control surfaces readable. |
| Custom tinted surface | Navigation/inspector/header panels | User-selected solid/tinted colour with conservative tint opacity over the chosen supported material. |

Do not label a fully transparent, unpainted window as the standard option. The intended visual effect is a **frosted/blurred material**, not invisible controls over an arbitrary desktop. Keep media preview cards and the selected media stage opaque/neutral so the image itself remains accurate and readable.

**Windows implementation:** this is a classic Win32/GDI application. Use the documented DWM system-backdrop API when available: `DwmSetWindowAttribute` with `DWMWA_SYSTEMBACKDROP_TYPE`; `DWMSBT_MAINWINDOW` maps to Mica for a long-lived window and `DWMSBT_TRANSIENTWINDOW` maps to Desktop Acrylic for transient windows on Windows 11. Microsoft documents this enum with a minimum supported client of Windows 11 build 22621 and `dwmapi.h`. Link `dwmapi` in the Windows target. Feature-detect at runtime by checking API availability/return HRESULT and fall back to Solid; never assume the current OS supports it.

**Critical GDI integration detail:** the current `dm_main.c` paint helpers fill the title, toolbar, location and pane rectangles with opaque solid brushes. If these opaque fills remain unchanged, the DWM backdrop may be completely hidden. The material implementation must intentionally let the backdrop show through designated shell surfaces or draw a controlled tint overlay using a verified premultiplied-alpha surface. Do not make the entire UI transparent by removing all background painting. Keep controls, filenames, selected states and media preview stages opaque enough for contrast.

Use Mica as the main window foundation and Acrylic only for transient surfaces; do not use Acrylic blur behind every gallery card or every continuously repainting region. Avoid custom per-pixel blur kernels or a costly screenshot blur loop. Respect the Windows Transparency Effects preference and gracefully fall back to solid surfaces in unsupported configurations, including older Windows builds, Remote Desktop/virtualized environments or systems where effects are unavailable. The user's Solid/custom-colour choice must always work.

Suggested settings: `appearance.material_enabled`, `appearance.material_mode` (solid/mica/acrylic), `appearance.material_tint_enabled`, `appearance.material_tint_hex`, `appearance.material_tint_opacity_pct`, `appearance.material_scope` (window/chrome/panels/transient). Validate supported combinations. Do not offer a blur-intensity slider unless the chosen supported API truly exposes that control. Provide a small preview sample in Settings and a fallback status such as `Mica unavailable — using Solid`.

### 14.6 Full interface and statistics/telemetry requirements

The full redesign applies to the entire native application, not only the toolbar. Update all of these areas with the same palette, icon family, spacing, focus states, typography and interaction language:
- Main title/application strip and standard Windows window controls.
- Primary command bar, separators, tooltips, overflow menu and toolbar customizer.
- Breadcrumb/address row and search field, including edit/focus/error states.
- Left Quick Access/tree/drives/navigation pane and bookmark targets.
- Central gallery: folders, still images, video, animated image and audio cards; selected/hovered/disabled/loading/error states; preview overlays.
- Right inspector: larger still-image preview, animated/video stage, audio waveform/VU, metadata and action row.
- Bottom status bar, operation progress, cache-preparation banner and non-modal notifications.
- Settings categories, controls, colour picker, font picker, preview cards, buttons, reset confirmation and Diagnostics.
- Context menus, overflow popups, drag/drop target feedback, startup splash, skeleton cards, empty folder, unsupported preview and error states.

**User-facing folder statistics:** show truthful counts such as total folders, total media items, selected items and visible/filtered items. Where the current scan already has the data, show file-type totals (images, video, audio, animated) and selected file size. Do not perform an expensive deep scan just to populate decorative statistics.

**Inspector metadata:** show only fields actually known for the selected entry: dimensions, pixel format/bit depth if available, frame rate/duration/codec for video, sample rate/channel count/duration/codec for audio, file size/modified date/path and cache/preview status. Do not infer missing fps, bitrate or dimensions. Keep full path and technical detail in a collapsible Details section.

**Performance diagnostics:** the Diagnostics settings page may show preview queue length, active/in-flight workers, current frame-buffer bytes and configured budget, resident thumbnail bytes/LRU usage, cache path/size/count, decoder availability and last preview error. Distinguish estimated from measured values. Update expensive metrics at a modest interval or on state changes, not on every 16 ms animation tick. Provide Copy Diagnostics; never upload local file paths or media metadata automatically.

### 14.7 Font combination profiles

Extend the earlier font guidance into a visible **Font Combination** selector with profiles:

| Profile | UI / controls | Headings | Technical values |
|---|---|---|---|
| **Windows Fluent (default)** | Segoe UI Variable Text, fallback Segoe UI | Segoe UI Variable Display/Semibold, fallback Segoe UI Semibold | Cascadia Mono, fallback Consolas |
| Classic Windows | Segoe UI | Segoe UI Semibold | Consolas |
| Compact Studio | Segoe UI Variable/Segoe UI with slightly tighter metrics | Segoe UI Semibold | Cascadia Mono/Consolas |
| Custom | Installed UI font chosen by user | Installed heading font | Installed monospace font |

Expose UI scale/size independently from font-family profile (90%, 100%, 110%, 120%, 130%). Do not assume fonts are installed: enumerate or verify installed families and fall back without downloading fonts. Keep ordinary filenames and labels in the UI font; use monospace only for paths, codec strings, numerical values and diagnostics. Apply the same font trio to the main window, settings, toolbar customizer, popups, tooltips and splash. Respect DPI once; do not apply font scaling twice.

### 14.8 Where generated artwork and code belong

Generate artwork as individual local assets, not as a single screenshot of the interface:

| Asset | Canonical source location | Runtime output location |
|---|---|---|
| Application mark / wordmark lockup | `resources/branding/source/` | `resources/branding/` (SVG/PNG/ICO) |
| Toolbar/navigation/settings icons | `resources/icons/source/` | `resources/icons/16/`, `resources/icons/20/`, `resources/icons/24/` |
| Loading/splash motif | `resources/branding/source/` | `resources/branding/` |
| Optional empty/error illustrations | `resources/illustrations/source/` | `resources/illustrations/` |

Keep icon source as SVG paths where possible and export transparent PNG/ICO sizes for Win32. Generate one symbol per file with the consistent 24-unit artboard/stroke contract in Section 5.2. Do not generate text labels inside icon images; render all words using native text so they localize and adapt to font settings. Do not use large decorative wallpaper imagery behind the gallery. If a subtle splash illustration is generated, use it only in the splash and keep it small, lightweight and optional.

**Code integration points:**
- `dm_dragdrop.c/h`: COM drop target, OLE registration and path grouping.
- `dm_audio_preview.c/h`: FFmpeg decode/resample + WASAPI streaming preview.
- `dm_theme.c/h`: semantic colour palette, text contrast and material mode.
- `dm_icons.c/h`: icon ID registry, loading/drawing, tooltip/accessibility strings.
- `dm_splash.c/h`: startup splash/stage reporting.
- `dm_still_preview.c/h` (or a clearly named existing decoder API): selected high-resolution still-image requests, generation tokens and bounded preview memory.
- `dm_preview_scheduler.c/h`: loop policy, frame sampling and memory reservation.
- `dm_settings.c/h` and `dm_dialogs.c`: settings persistence and Appearance/Playback controls.
- `dm_main.c`: orchestration, hover hit-testing, drag/drop registration, state messages, loading and dirty-rectangle invalidation.
- `dm_ui_layout.c/h`: geometry only; add rectangles for controls/states but do not add COM, audio, decoder or paint code here.
- `CMakeLists.txt`: add new C17 modules and Windows system libraries only when needed (`dwmapi` for DWM; OLE/COM is already part of the Windows link set; verify WASAPI/UUID library requirements with MSVC).
- `resources/dynamic_media.rc`: embed native icon resources and app branding where appropriate.
- `resources/defaults.ini`: ship validated default presets and settings; keep SQLite user overrides higher priority.

Treat “code injection” as normal source integration at these interfaces. Do not use runtime DLL injection, process injection, API hooking, patching other programs or injecting code into Explorer. Those approaches are unrelated to this native application feature.

### 14.9 Combined acceptance checklist

- [ ] Explorer drag/drop works on tree, gallery, inspector and bookmark targets; it never copies/moves/deletes source files.
- [ ] OLE initialization/registration/revocation is correct; Unicode/UNC/removable paths work; invalid/mixed-parent drops give clear feedback.
- [ ] Audio preview starts only after sustained hover on an audio card, plays no more than the configured sample, uses one bounded stream and stops promptly on exit/deactivation.
- [ ] Video remains muted; non-audio media never produces sound; the existing audio focus animation is preserved.
- [ ] Static PNG uses true interpolation/area resampling, not nearest-neighbour; old `.Xcache` posters regenerate using a resampler version change.
- [ ] Selected static PNG/JPEG/BMP/TIFF gets a higher-resolution inspector decode; the whole folder is not upgraded to high-resolution posters.
- [ ] Efficient/Balanced/High presets obey pre-allocation memory reservations, frame caps, worker limits and the five-second video segment limit.
- [ ] Five original theme palettes/custom text contrast/font combinations remain; material style can be enabled or disabled and falls back to solid when unsupported.
- [ ] Mica/Acrylic only appears on suitable surfaces; gallery/media-stage contrast is preserved; no unsupported or undocumented blur API is introduced.
- [ ] All status/statistics are based on real measurements; Diagnostics does not collect or transmit user content.
- [ ] Windows MSVC/Ninja build, all CTest suites, package/self-check and manual Windows DPI/material/audio/drag-drop tests pass.

## 15. Research references for the implementing agent

- Windows DWM backdrop type, including `DWMSBT_MAINWINDOW` (Mica), `DWMSBT_TRANSIENTWINDOW` (Desktop Acrylic), `dwmapi.h` and the Windows 11 build 22621 requirement: https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type
- Microsoft system backdrop design guidance: Mica is recommended as a performant base for long-lived windows; Acrylic is intended for transient flyouts/context menus: https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops
- Win32 Shell drag-and-drop and OLE data object flow: https://learn.microsoft.com/en-us/windows/win32/shell/dragdrop
- `RegisterDragDrop` API: https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-registerdragdrop
- WASAPI audio sessions and shared-mode rendering: https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi and https://learn.microsoft.com/en-us/windows/win32/coreaudio/rendering-a-stream
- FFmpeg libswscale algorithms and their semantics (bilinear, bicubic, nearest/point, area, Lanczos): https://www.ffmpeg.org/ffmpeg-scaler.html

These references support the recommended native APIs and resampling choices. The source findings about this repository are based on the files and functions audited above, not on assumptions from the external documentation.
---

## 16. Native drag-out: send files from Dynamic Media to other Windows applications

This is a separate, required direction of drag-and-drop. The inbound feature for accepting files dropped into Dynamic Media does not cover dragging media out. Implement both directions.

### 16.1 User-facing behaviour

Users can select one or more media files in the gallery and drag them directly onto compatible Windows applications, including image, video, audio, 3D, office, messaging and desktop-publishing tools, plus Windows Explorer. The receiving application gets the original filesystem location(s), not a thumbnail, preview bitmap, cache path, temporary export or database identifier. The receiving application decides what to do. Dynamic Media must not move, rename, delete or silently duplicate the original.

### 16.2 Native Win32/OLE implementation

- Implement drag-out using OLE DoDragDrop, an IDataObject and an IDropSource.
- Advertise CF_HDROP with a correctly constructed DROPFILES structure and a double-null-terminated Unicode WCHAR path list.
- Default to DROPEFFECT_COPY. Never offer MOVE by default; a receiving application must not be able to remove the source through Dynamic Media's drag source.
- Keep the IDataObject, path buffer and immutable selection snapshot alive for the entire OLE drag operation. Release COM references and allocations on success, cancellation and every error path.
- Initialize OLE on the relevant UI thread and balance OleInitialize/OleUninitialize correctly. Prevent nested or concurrent drag sessions.
- Support Unicode, multi-selection, UNC paths and long paths where supported elsewhere in the application.
- Verify every selected path still exists immediately before constructing the data object. Never substitute a thumbnail or cache file for a missing original.
- Do not hold decoder locks, file handles or preview-frame buffers while waiting inside the modal OLE drag loop.
- Retain CF_HDROP as the baseline interoperability format if future target-specific formats are added.

### 16.3 Interaction and visual feedback

- Begin only after the pointer crosses the Windows system drag threshold while the primary button remains held; an ordinary click remains a click.
- Show a drag ghost using the first selected item's existing thumbnail or a neutral file-type icon, with a count badge for multi-selection.
- Use IDragSourceHelper/native OLE drag imagery where available, with a cursor/count fallback.
- Show copy feedback for compatible targets and a not-allowed cursor for unsupported targets.
- Escape cancels without changing files or clearing selection.
- Preserve gallery selection and focus after the drop; do not navigate away.
- Support dragging from a dedicated drag handle where present, and from the non-interactive card body after the threshold.
- Do not initiate from play/pause, favourite, checkbox, context-menu or other explicit controls.
- Dragging a selected card carries the current selection; dragging an unselected card selects it as the sole item unless the existing multi-select modifier is explicitly held.
- Preserve the existing in-focus animation and restore its state after cancellation, drop, deactivation or capture loss.

### 16.4 Safety and tests

This is a path hand-off, not an export workflow. Do not create temporary copies merely to support external drops. If a target rejects the data, leave application state unchanged and do not show a success message. Test single and multiple files, Unicode names, UNC paths, deleted files, Escape cancellation, repeated sessions and COM cleanup.

### 16.5 Code placement

- native/include/dm_drag_source.h — small public C-facing API and result definitions.
- native/src/dm_drag_source.c — OLE IDataObject, IDropSource, CF_HDROP construction and drag lifecycle.
- native/src/dm_gallery_input.c (or the existing gallery input/controller module) — pointer threshold, capture, selection snapshot and initiation.
- Add source files and required Windows libraries to the existing CMake target, following C17 conventions. Keep COM interface details private to the drag-source module.

Suggested API shape, adapted to actual naming conventions:

    typedef enum DmDragResult {
        DM_DRAG_RESULT_DROPPED,
        DM_DRAG_RESULT_CANCELLED,
        DM_DRAG_RESULT_UNAVAILABLE,
        DM_DRAG_RESULT_FAILED
    } DmDragResult;

    DmDragResult dm_drag_source_begin_files(
        HWND owner,
        const wchar_t *const *paths,
        size_t path_count);

Validate count, integer overflow and path-buffer size before allocation.

---

## 17. Open containing location in Windows Explorer

Provide two discoverable ways to reveal an item's real filesystem location: Ctrl+click and a right-click context-menu command. Both must call the same shared helper.

### 17.1 Ctrl+click

- Ctrl+click on the non-control body of a file card/row opens Explorer at the containing directory and selects that exact file.
- Do not open the preview, launch the associated application or change Dynamic Media's current folder.
- Explicit controls (checkbox, favourite, play/pause, toolbar button, menu item) retain their normal action and never trigger Explorer.
- Ctrl+click is commonly used for multi-selection. Document this deliberate shortcut and provide a Settings toggle. When disabled, Ctrl+click retains the application's ordinary multi-select behaviour. It must not be the only route to reveal a file.
- For a folder card, Ctrl+click opens that folder itself.
- Do not repurpose middle-click.

### 17.2 Right-click context menu

Add a visible, accessible **Show in File Explorer** command to the media-item context menu, using a folder-open or folder-search icon. Place it near Open/Open with, not hidden in a submenu. For a file, select it in its parent folder. For a folder, open the folder itself.

For multiple selected files in different directories, reveal the primary clicked item's location only; do not spawn multiple Explorer windows. The menu must not imply that all cross-folder items were selected in one Explorer window.

### 17.3 Shared implementation and error handling

- Implement one helper, for example dm_shell_reveal_path_in_explorer(const wchar_t *path), used by both Ctrl+click and the context menu.
- Prefer SHOpenFolderAndSelectItems with parsed PIDLs for file selection where practical; alternatively use a carefully quoted explorer.exe /select invocation.
- Use Unicode Shell APIs, correct COM initialization/cleanup and safe argument handling. Do not concatenate untrusted paths into an unquoted command line.
- Verify the path immediately before launch. Handle deleted/renamed items with a concise non-modal message.
- For files, reveal the canonical original path, not a thumbnail or .Xcache path. For directories, open the directory itself.
- Launch non-blockingly; do not wait for Explorer to exit.

### 17.4 Code placement

- native/include/dm_shell_actions.h — shared reveal-location API.
- native/src/dm_shell_actions.c — Shell PIDL/reveal helper and error mapping.
- native/src/dm_gallery_input.c — Ctrl+click handling and explicit-control exclusions.
- Existing context-menu controller — adds Show in File Explorer and calls the shared helper.
- Link Shell32/Ole32 or other Windows libraries only where required by the implementation; do not scatter ShellExecute calls across UI event handlers.

### 17.5 Acceptance criteria

- Dragging one file passes its original absolute Unicode path to a compatible external application.
- Multi-selection passes each selected original path exactly once.
- Cancelling a drag changes no files and preserves selection.
- No drag operation moves or deletes source files.
- Ctrl+click and the context-menu command reveal the original item in Explorer; files are selected and folders open directly.
- Both reveal methods call the same helper and behave identically.
- Neither feature ever uses preview, cache, .Xcache or temporary-export paths.
- Interactions remain responsive and preserve the existing card focus animation.


## Audio audition and native UI update — 2026-12-01

The implementation update supersedes the earlier 300 ms dwell / five-second audio sample wording: audio hover now waits `audio.hover_delay_ms` (default 1500 ms, editable 100–10000 ms) and continues until source EOF or a stop/hover transition. Audio uses the original source stream without a playback cache. The video preview remains muted and keeps its separate five-second preview segment. Settings child controls now receive the selected theme palette; push buttons use rounded inset fills; Settings uses a custom palette-aware scrollbar. See `docs/AUDIO_HOVER_AND_UI_RETUNING.md`.


## 18. Whole-folder video preview cache and viewport-focused playback — 2026-12-01

The current five-second muted preview contract remains the default, but folder preparation and live playback must be separated.

- Folder bake: create a compact encoded five-second preview clip for every supported video in the active folder, including off-screen items. It is background preparation, not limited to the viewport. Scrolling does not cancel it.
- Focus playback: every video card intersecting the gallery viewport with a valid cached preview animates. Cards outside the viewport stop decoding and release transient buffers. The selected card may be prioritised but does not monopolise playback.
- Existing concurrent_jobs 1–4 is a worker concurrency setting, not a four-visible-card playback ceiling. Use a shared bounded worker pool and per-card streaming/time-slicing so every visible card receives frames without one thread per card.
- The current thumb worker stores poster thumbnails only; the current DmThumb cache file contains a header plus raw BGRA pixels. It is not a compressed animated video cache.
- Add separate editable video_cache_fps (default 8, range 1–30), max dimension (default 240 px), codec selection and codec-aware high-compression quality setting. Keep target_fps for live fallback sampling.
- Prefer AV1 if actually available in the linked FFmpeg build, then benchmarked fallbacks. Cache has no audio stream. Preserve aspect ratio and use atomic file publication.
- Keep progress/cancel, stale-cache detection, per-file error continuation, LRU cleanup and .Xcache ownership.
- Detailed source audit and acceptance tests are in docs/VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md.


## 2026-12-01 — Current-source addendum: focus heat zone, compressed bake controls and theme propagation

This addendum supersedes older statements in this document that describe audio as visual-only or say that audio playback does not exist. Current source now contains FFmpeg/WASAPI hover audition for DM_MEDIA_AUDIO and a central theme palette/GDI cache. The separate follow-up contract is [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md).

The new gallery focus model is HOT (all visible animated-media cards) plus WARM (one complete row immediately below the viewport). Every HOT and WARM card participates in animation; no four-card active-preview ceiling is permitted. Worker concurrency remains bounded and is not an active-card count. Use compressed preview clips and small streaming frame rings rather than full five-second decoded frame arrays for every card.

The user must be able to set video cache bake FPS and maximum long-edge pixel dimension numerically alongside Economy/Balanced/High presets. These are independent of live gallery FPS/dimensions and poster-thumbnail pixels. Folder baking covers every eligible video regardless of scroll position.

The existing audio source is EOF-based with a current 1500 ms hover delay. The requested target is 300 ms default, configurable, one stream, 30% gain and 100 ms fade; video remains muted. The theme source currently refreshes the main HWND but needs an explicit all-child immediate redraw transaction to eliminate the mouse-movement delay.

**Status:** requirements and source audit only; do not treat this addendum as implementation.
