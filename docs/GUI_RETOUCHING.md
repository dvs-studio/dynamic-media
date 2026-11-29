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
| `199` | `DM_CMD_SEPARATOR` | `separator` | Vertical separator in toolbar layout. |

### Shell Layout & Views (`dm_ui_layout.c` + `dm_main.c`)
1. **Top Chrome**:
   - Title/Context strip (`title_bar`), customizable command bar (`command_bar`), and location/search bar (`location_bar` holding clickable breadcrumb pills in `breadcrumb_rect`, toggleable inline edit `EDIT` control via click/`Ctrl+L`, and live search `EDIT` box in `search_rect` via `Ctrl+F`).
2. **Collapsible Left Navigation Tree (`nav_rect` + `nav_splitter_rect`)**:
   - Hosts Win32 `SysTreeView32` styled dark showing Quick Access bookmarks, logical Drives (`GetLogicalDrives`), optional Network entries, and lazy-expanded subdirectories. Dragging `nav_splitter_rect` resizes `settings.nav_width`.
3. **Central Gallery (`gallery_rect`)**:
   - **Bookmarks Homepage (`DM_VIEW_HOME`)**: Displays pinned Quick Access cards (with item count + unpin hit zone) plus available drive cards.
   - **Active Folder (`DM_VIEW_FOLDER`)**: Displays subfolders (`DM_MEDIA_FOLDER`) and media items sorted/filtered via `dm_navigation.c`. Eligible visible animated cards (`DM_MEDIA_WEBP`, `DM_MEDIA_GIF`, `DM_MEDIA_APNG`, `DM_MEDIA_VIDEO`) animate silently for the **first 5 seconds** (`DM_GALLERY_PREVIEW_MAX_MS = 5000`) under `dm_preview_scheduler.c` (capped at 4 concurrent decode jobs and 128 MB live buffer budget). Videos stop and hold their final frame cleanly rather than looping.
   - Scroll calculations and hit testing share `layout.cards_top_offset` and `dm_ui_card_rect` / `dm_ui_hit_test_card` so click and hover targets stay locked at any DPI, density, or tile size.
4. **Optional Right Inspector (`inspector_rect` + `inspector_splitter_rect`) & Status Bar (`status_bar_rect`)**:
   - Shows selected item metadata, muted stage preview (`StretchDIBits`), codec/resolution/frame summary, and QuickLook/Refresh/Open actions. Dragging `inspector_splitter_rect` resizes `settings.inspector_width`.

### Double-Buffered Painting, Dirty Rects & Threading Contract
- `WM_ERASEBKGND` returns `1` and `WM_PAINT` draws everything into a persistent off-screen memory DC (`CreateCompatibleDC` / `CreateCompatibleBitmap`) resized only when client dimensions grow or change, blitting once per paint pass.
- Animation timer ticks (`ID_TIMER_ANIM = 2001`, 16ms–30ms cadence while visible/focused) call `InvalidateRect(hwnd, &rc, FALSE)` ONLY for visible gallery card rectangles whose decoded frame index actually advanced plus the inspector stage rect when active — avoiding full-window repaints.
- Background thumbnail workers (`thumb_worker_proc`) and gallery preview workers (`preview_worker_proc`) validate a 3-token generation/epoch/request tuple (`folder_generation`, `view_epoch`, `request_id`) before committing bitmaps or frames, and drain `active_workers` cleanly on shutdown before closing SQLite.

### Native Settings & Toolbar Dialogs (`native/src/dm_dialogs.c`)
- **Settings Window (`dm_open_settings_dialog`)**: Dark Win32 modal-owner window covering all 11 categories (`General`, `Appearance`, `Navigation`, `Gallery Preview`, `QuickLook`, `Toolbar`, `Cache`, `Explorer`, `Shortcuts`, `Diagnostics`, `About`), category reset + full reset, browse dialogs (`SHBrowseForFolderW` / `GetOpenFileNameW`), instant `.xcache` purge (`dm_db_clear_all_thumbnails`), `HKCU` shell verb toggle (`dm_shell.c`), and `Apply` / `OK` / `Cancel` persistence to SQLite `app_settings`.
- **Customize Toolbar Dialog (`dm_open_toolbar_dialog`)**: Side-by-side available vs active commands with Add, Remove, Add Separator, Move Up/Down, pointer drag-reorder, and Reset Defaults.

---

## 2. Companion Web Setup Console (`src/App.tsx`, `src/index.css`)

- Separate React 19 + Tailwind CSS v4 target (`Plus Jakarta Sans` + `JetBrains Mono` with `tabular-nums`, dark slate `bg-slate-950` / `bg-slate-900` / `bg-blue-600`).
- Keep `npm run build` and `npm run lint` passing independently of native Windows builds.

---

## 3. Redesign implementation notes & source status

The baseline redesign specification in `DESKTOP_REDESIGN_IMPLEMENTATION.md` and `SETTINGS_MENU_SPEC.md` has been implemented in the native C17 codebase (`native/include/*.h`, `native/src/*.c`) and tested across 5 CTest executables (`tests/*.c`). Because development runs inside a Linux environment without MSVC/Windows SDK/vcpkg libraries, pure-C17 tests (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) are verified locally via `gcc -std=c17`, while Win32 GDI rendering, FFmpeg/SQLite linking, and runtime UI interaction remain pending Windows GitHub Actions build and Windows verification.

