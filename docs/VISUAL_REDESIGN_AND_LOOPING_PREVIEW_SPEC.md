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