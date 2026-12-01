# GUI Architecture & Retouching Guide — Dynamic Media

This document describes the exact layout geometry, visual tokens, Win32 controls, threading boundaries, and retouching guidelines for **Dynamic Media** (`native/src/dm_main.c`) and its separate web setup console (`src/App.tsx`).

---

## 1. Native Win32 C17 GUI (`native/src/dm_main.c`, `dm_ui_layout.c`, `dm_dialogs.c`, `resources/app.manifest`)

### Window, Manifest, & DPI Awareness
- **Window Class**: `DynamicMediaMainWindowClass` (`WS_OVERLAPPEDWINDOW`, `WS_CLIPCHILDREN`, default dimensions `1280x820`, persisted in `app_settings` when `restore_window_geometry=1`).
- **DPI Manifest**: `resources/app.manifest` declares `PerMonitorV2` DPI awareness and Common Controls v6.
- **Dynamic DPI Scaling (`dm_ui_layout.c`)**: All chrome, splitter, card, and font heights scale through `dm_ui_scale_px(dip, dpi, ui_scale_pct)`. `WM_DPICHANGED` updates `app->dpi`, recreates ClearType fonts, updates child edit/tree bounds, and invalidates cleanly. `WM_SIZE` enforces `DM_SIZE` minimum widths (collapsing left nav below narrow thresholds and computing toolbar overflow into `overflow_commands[]`).

### Visual Tokens & Typography
- **Canvas Background (`brush_bg`)**: `RGB(17, 19, 24)` (`#111318`)
- **Card / Chrome Surface (`brush_card`)**: `RGB(25, 28, 36)` (`#191C24`)
- **Control / Toolbar Hover (`brush_elevated`)**: `RGB(34, 38, 49)` (`#222631`)
- **Hairline Border Pen**: `RGB(42, 48, 60)` (`#2A303C`, `PS_SOLID`, `1px`)
- **Primary Selection Accent (`brush_accent`)**: configurable accent token (`blue`, `emerald`, `amber`, `violet`), default `RGB(59, 130, 246)` (`#3B82F6`)
- **Semantic Text Colors**:
  - Primary Text: `RGB(241, 245, 249)` / `RGB(248, 250, 252)`
  - Secondary / Path / `.xcache` Telemetry: `RGB(148, 163, 184)`
  - Bookmark Item Count / Breadcrumb Accent: `RGB(96, 165, 250)`
  - Live-Updated (`ReadDirectoryChangesW`) Badge: `RGB(52, 211, 153)`
  - Error / Unpin Action Label: `RGB(248, 113, 113)`
- **Fonts (`CLEARTYPE_QUALITY`)**: Scaled dynamically with effective DPI (`Segoe UI` for UI/titles/small labels, `Consolas` for monospace paths/telemetry).

### Command Bar Registry (`DmCommandId` in `dm_settings.h`)
All top-bar actions use unified owner-drawn rectangles solved in `dm_ui_compute_layout` and hit-tested via `dm_ui_hit_test_toolbar` (plus dynamic overflow menu `>>` when space is constrained):

| Command ID | Enum | Token | Action |
| :--- | :--- | :--- | :--- |
| `101` | `DM_CMD_BACK` | `back` | Navigate backward in `DmNavHistory`. |
| `102` | `DM_CMD_FORWARD` | `forward` | Navigate forward in `DmNavHistory`. |
| `103` | `DM_CMD_UP` | `up` | Navigate to `dm_path_parent(current_folder)` or `DM_VIEW_HOME`. |
| `104` | `DM_CMD_HOME` | `home` | Return to Quick Access / Bookmarks homepage (`DM_VIEW_HOME`). |
| `105` | `DM_CMD_BOOKMARK` | `bookmark` | Pin/unpin current folder or prompt via `SHBrowseForFolderW`. |
| `106` | `DM_CMD_REFRESH` | `refresh` | Rescan active folder and preserve selection if enabled. |
| `107` | `DM_CMD_SORT` | `sort` | Popup menu for Name/Type/Modified/Size/Duration + Ascending + Folders First. |
| `108` | `DM_CMD_FILTER` | `filter` | Popup menu for All/Folders/Images/Videos/Animated/APNG. |
| `109` | `DM_CMD_TILE_SIZE` | `tile_size` | Cycle or choose Small / Medium / Large gallery tiles. |
| `110` | `DM_CMD_TOGGLE_NAV` | `toggle_nav` | Toggle collapsible left folder tree (`nav_rect`). |
| `111` | `DM_CMD_TOGGLE_INSPECTOR` | `toggle_inspector` | Toggle independently resizable right inspector (`inspector_rect`). |
| `112` | `DM_CMD_QUICKLOOK` | `quicklook` | Launch configured external `Bridge.exe` / `QuickLook.exe` (`Space` shortcut). |
| `113` | `DM_CMD_CUSTOMIZE_TOOLBAR` | `customize_toolbar` | Open native drag-reorderable Customize Toolbar dialog (`dm_dialogs.c`). |
| `114` | `DM_CMD_SETTINGS` | `settings` | Open native 11-category Settings window (`dm_dialogs.c`, `Ctrl+,`). |
| `115` | `DM_CMD_BROWSE_LOCATION` | `browse_location` | Open containing directory in Windows Explorer (`explorer.exe /select`). |
| `116` | `DM_CMD_DJV` | `djv` | Open selected media or detected image sequence in optional DJV viewer. |
| `117` | `DM_CMD_EVERYTHING` | `everything` | Launch optional Everything Search scoped to active folder / query. |
| `199` | `DM_CMD_SEPARATOR` | `separator` | Vertical separator in toolbar layout. |

### Shell Layout & Views (`dm_ui_layout.c` + `dm_main.c`)
1. **Top Chrome**:
   - Title/Context strip (`title_bar`), customizable command bar (`command_bar`), and location/search bar (`location_bar` holding clickable breadcrumb pills in `breadcrumb_rect`, toggleable inline edit `EDIT` control via click/`Ctrl+L`, and live search `EDIT` box in `search_rect` via `Ctrl+F`).
2. **Collapsible Left Navigation Tree (`nav_rect` + `nav_splitter_rect`)**:
   - Hosts Win32 `SysTreeView32` styled dark showing Quick Access bookmarks, logical Drives (`GetLogicalDrives`), optional Network entries, and lazy-expanded subdirectories. Dragging `nav_splitter_rect` resizes `settings.nav_width`.
3. **Central Gallery (`gallery_rect`)**:
   - **Bookmarks Homepage (`DM_VIEW_HOME`)**: Displays pinned Quick Access cards (with item count + unpin hit zone) plus available drive cards.
   - **Active Folder (`DM_VIEW_FOLDER`)**: Displays subfolders (`DM_MEDIA_FOLDER`) and media items sorted/filtered via `dm_navigation.c` (`.Xcache` directories are hidden from both tree and gallery). Eligible visible animated cards (`DM_MEDIA_WEBP`, `DM_MEDIA_GIF`, `DM_MEDIA_APNG`, `DM_MEDIA_VIDEO`) animate silently for the **first 5 seconds** (`DM_GALLERY_PREVIEW_MAX_MS = 5000`) under `dm_preview_scheduler.c` (capped at 4 concurrent decode jobs and 128 MB live buffer budget). Videos stop and hold their final frame cleanly rather than looping. Still images include `DM_MEDIA_PNG`, `DM_MEDIA_JPEG`, `DM_MEDIA_BMP`, `DM_MEDIA_TIFF`; `DM_MEDIA_AUDIO` renders an in-memory 48-bin waveform + animated L/R VU meter on hover/selection (`vu_phase` dirty-rect updates) without writing baked video thumbnails or playing gallery audio.
   - **Preparation Banner (`show_prep_banner`)**: When incremental folder `.Xcache` thumbnails are being baked, `dm_ui_compute_layout` reserves `38px` scaled `cards_top_offset` so `Preparing folder .Xcache: X / Y [Cancel]` never overlaps row 0 cards. Clicking `[Cancel]` immediately navigates back to the prior folder or Home while allowing already-started workers to finish safely.
   - Scroll calculations and hit testing share `layout.cards_top_offset` and `dm_ui_card_rect` / `dm_ui_hit_test_card` (plus right-click context menu for QuickLook, Browse Location, DJV, Everything) so click and hover targets stay locked at any DPI, density, or tile size.
4. **Optional Right Inspector (`inspector_rect` + `inspector_splitter_rect`) & Status Bar (`status_bar_rect`)**:
   - Shows selected item metadata, muted stage preview (`StretchDIBits` or audio waveform + L/R VU), codec/resolution/frame/sample summary, and `QuickLook`, `Reveal`, `Open DJV`, `Everything` action buttons. Dragging `inspector_splitter_rect` resizes `settings.inspector_width`.

### Double-Buffered Painting, Dirty Rects & Threading Contract
- `WM_ERASEBKGND` returns `1` and `WM_PAINT` draws everything into a persistent off-screen memory DC (`CreateCompatibleDC` / `CreateCompatibleBitmap`) resized only when client dimensions grow or change, blitting once per paint pass.
- Animation timer ticks (`ID_TIMER_ANIM = 2001`, 16ms–30ms cadence while visible/focused) call `InvalidateRect(hwnd, &rc, FALSE)` ONLY for visible gallery card rectangles whose decoded frame index or audio `vu_phase` actually changed plus the inspector stage rect when active — avoiding full-window repaints.
- Background thumbnail workers (`thumb_worker_proc`, opening thread-local DB handles cleanly against the folder-local hidden `.Xcache` or app fallback DB) and gallery preview/waveform workers validate a 3-token generation/epoch/request tuple (`folder_generation`, `view_epoch`, `request_id`) before committing bitmaps or frames, and drain `active_workers` cleanly on shutdown before closing SQLite.

### Native Settings & Toolbar Dialogs (`native/src/dm_dialogs.c`)
- **Settings Window (`dm_open_settings_dialog`)**: Dark Win32 modal-owner window covering all 11 categories (`General`, `Appearance`, `Navigation`, `Gallery Preview`, `QuickLook & Tools` including `djv_exe_path` & `everything_exe_path`, `Toolbar`, `Cache`, `Explorer`, `Shortcuts`, `Diagnostics`, `About`), category reset + full reset, browse dialogs (`SHBrowseForFolderW` / `GetOpenFileNameW`), instant `.xcache` purge (`dm_db_clear_all_thumbnails`), `HKCU` shell verb toggle (`dm_shell.c`), and `Apply` / `OK` / `Cancel` persistence to SQLite `app_settings`.
- **Customize Toolbar Dialog (`dm_open_toolbar_dialog`)**: Side-by-side available vs active commands (`101..117, 199`) with Add, Remove, Add Separator, Move Up/Down, pointer drag-reorder, and Reset Defaults.

---

## 2. Companion Web Setup Console (`src/App.tsx`, `src/index.css`)

- Separate React 19 + Tailwind CSS v4 target (`Plus Jakarta Sans` + `JetBrains Mono` with `tabular-nums`, dark slate `bg-slate-950` / `bg-slate-900` / `bg-blue-600`).
- Keep `npm run build` and `npm run lint` passing independently of native Windows builds.

---

## 3. Redesign implementation notes & source status

The baseline redesign specification passed Windows x64 CI on Run #32 (`457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`). Subsequent P0/P1/P2 features (APNG fail-fast, GIF cleanup hardening, JPEG/BMP/TIFF stills, non-baked audio waveform/VU meter, folder-local hidden `.Xcache` with cancelable prep banner, and optional Browse Location / DJV / Everything Search integrations) are implemented in `native/` and `tests/`, with pure-C17 suites (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) passing locally on Linux (`gcc -std=c17` + ASan/UBSan). Full Windows CI and interactive Win32 desktop verification remain required after pushing to GitHub.



## 2026-11-30 — Visual system extension

Use docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md as the contract for the next native visual pass. Preserve the Win32 back buffer, dirty-rectangle gallery invalidation, DPI-aware geometry, icon-only toolbar sizing and overflow. Adopt a professional media-workstation aesthetic, semantic theme tokens, five presets (Graphite Studio, Arctic Slate, Carbon Cyan, Forest Night, Warm Sand), automatic text contrast by default, Segoe UI Variable/Segoe UI and Cascadia Mono/Consolas fallbacks, and a consistent local 24-unit vector icon family with tooltips and accessibility names. Splash and skeleton states must use real progress and never freeze the UI thread. Cache GDI resources and rebuild only on theme/DPI changes; geometry code must not paint.


## 2026-11-30 — Drag/drop, media preview and native material extension

See Sections 14–15 of `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` for the full technical contract. Important specifics:
- OLE `IDropTarget`/`CF_HDROP` drag/drop; navigation, selection and bookmarks only; no implicit file copy/move/delete.
- Audio-only hover playback after a dwell delay; retain the existing waveform/VU focus animation; no audio for video/images.
- Static PNG path currently uses a nearest-neighbour routine misnamed as bilinear and 256 px poster in inspector fallback. Use libswscale Area/Bicubic/Lanczos as benchmarked, add a selected-still decode and resampler-version cache invalidation.
- Performance profiles govern poster pixels, live-preview edge/FPS/jobs and memory cap separately. Balanced default: 256 px posters, 320 px/15 fps, 2 jobs, 96 MiB preview budget.
- Surface materials: Solid fallback, Mica for main window, Acrylic for transient surfaces; DWM API only where available. Current opaque GDI fills must be revised carefully or the material will be hidden.
- Add actual folder/media/performance statistics; do not fabricate metadata or refresh expensive metrics every animation tick.


## Outbound file hand-off and Explorer reveal controls

- Support dragging selected original media files from the gallery into compatible Windows applications. Use OLE DoDragDrop, IDataObject and Unicode CF_HDROP; preserve original paths, multi-selection, copy semantics, Escape cancellation and the existing card focus animation.
- This is separate from inbound drop support: both directions are required.
- Add Ctrl+click on a card to reveal its source file in Explorer, with a Settings toggle because Ctrl+click normally means multi-select. Explicit controls retain their own actions.
- Add a right-click Show in File Explorer command with a folder-open/search icon. Both entry points call one Shell helper. Files are selected in their parent folder; folder items open the folder itself.
- Use original filesystem paths only, never thumbnail or .Xcache paths. See redesign specification Sections 16–17.

---

## 4. Implemented Visual Redesign & Interaction Reference (2026-12-01)

For further visual retouching of the native Win32 C17 UI (`native/src/dm_theme.c`, `dm_icons.c`, `dm_splash.c`, `dm_dialogs.c`, `dm_main.c`):

- **Semantic Theme Palette (`DmThemePalette` & `DmThemeGdiCache` in `dm_theme.h`)**:
  - Replaces legacy hard-coded `panel_bg`/`card_bg`/`border_subtle` fields with `window_bg`, `surface_1` (panels/chrome), `surface_2` (cards/inputs), `surface_3` (hover/breadcrumbs), `border`, `selection_bg`, `focus_ring`, `accent`, `accent_hover`, `accent_pressed`, `text_primary`, `text_secondary`, `text_muted`, `text_disabled`, `icon_primary`, `icon_secondary`, `icon_disabled`, `success`, `warning`, `error`, and `overlay_scrim`.
  - Five presets (`Graphite Studio`, `Arctic Slate`, `Carbon Cyan`, `Forest Night`, `Warm Sand`) plus editable `Custom` hex strings (`appearance.custom_bg_hex`, `custom_surface1_hex`, `custom_surface2_hex`, `custom_surface3_hex`, `custom_border_hex`, `custom_accent_hex`), automatic/manual `text_colour_mode` & `icon_colour_mode` with WCAG contrast checking (`dm_theme_pick_auto_foreground`), and cached GDI brushes/pens rebuilt only on theme or `WM_DPICHANGED`.
- **DWM Surface Materials & Font Profiles**:
  - `dm_theme_apply_window_material()` applies documented Win32 DWM attributes (`Solid`, `Mica`, `Acrylic`, `Tinted`) across `Window`, `Chrome`, `Panels`, or `Transient` scopes and falls back cleanly when unsupported (`dm_theme_probe_dwm_backdrop_support`). Chrome fills honor `fill_chrome_surface()` + `dm_theme_paint_tinted_rect()`.
  - Four font profiles (`Windows Fluent` / `Classic Windows` / `Compact Studio` / `Custom`) with `90%–130%` `font_size_pct` and `font_bold_ui` ClearType scaling.
- **Icons, Branding & Non-Blocking Splash (`dm_icons.c`, `dm_splash.c`, `resources/`)**:
  - Complete `DmIconId` GDI polyline/vector icon family paired with `/resources/icons/{source,16,20,24}/` PNGs and `/resources/branding/dynamic_media.ico` embedded via `resources/dynamic_media.rc`.
  - `DmSplashState` displays a compact theme-aware startup window updated via `dm_splash_set_stage()` without blocking `wWinMain`.
- **Gallery Card Overlays, Still LRU, & Audio Audition (`dm_ui_layout.c`, `dm_still_preview.c`, `dm_audio_preview.c`)**:
  - `dm_ui_compute_card_overlay_rects` computes per-card hover/selected controls: `Play/Pause`, `Loop` (`DM_LOOP_SOURCE`/`INFINITE`/`OFF`), `QuickLook`, and video-only `MUTED` badge or audio-only clickable `Speaker` toggle.
  - Still images (`PNG`, `APNG` 1-frame, `JPEG`, `BMP`, `TIFF`) use true area/bilinear resampling (`dm_resampler.c`, `resampler_ver = 2` cache busting) plus on-demand Inspector decoding into `DmStillPreviewCache` (2-slot, 32 MiB LRU, default 1280 px cap).
  - Audio cards (`DM_MEDIA_AUDIO`) combine 48-bin waveform + animated L/R VU bars with optional hover/click WASAPI audition (`dm_audio_preview.c`: 300 ms dwell, 5 s cap, 30% default volume, 100 ms fade-out).
- **Bidirectional OLE Drag & Drop + Shared Explorer Reveal (`dm_dragdrop.c`, `dm_drag_source.c`, `dm_shell_actions.c`)**:
  - Inbound drops highlight `Tree`, `Bookmarks`, `Gallery`, or `Inspector` non-destructively (navigate, select, pin bookmark).
  - Dragging beyond `SM_CXDRAG`/`SM_CYDRAG` triggers `dm_drag_source_begin_files()` (`DoDragDrop`, copy-only Unicode `CF_HDROP` over original filesystem paths).
  - Configurable `Ctrl+click` (`navigation.ctrl_click_reveals_explorer`) and right-click `Show in File Explorer` invoke `dm_shell_reveal_path_in_explorer()`.



## 2026-12-01 — Settings and panel control retuning

The Settings content pane now has a palette-aware custom scrollbar; push buttons in Settings/Customize Toolbar and main workspace panels use rounded inset fills. Appearance changes must refresh all child controls, including text/edit/list/combo controls. See [AUDIO_HOVER_AND_UI_RETUNING.md](AUDIO_HOVER_AND_UI_RETUNING.md).
