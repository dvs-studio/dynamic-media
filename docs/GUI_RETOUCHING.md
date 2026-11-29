# GUI Architecture & Retouching Guide — Dynamic Media

This document describes the exact layout geometry, visual tokens, Win32 controls, threading boundaries, and retouching guidelines for **Dynamic Media** (`native/src/dm_main.c`) and its separate web setup console (`src/App.tsx`).

---

## 1. Native Win32 C17 GUI (`native/src/dm_main.c` + `resources/app.manifest`)

### Window, Manifest, & DPI Awareness
- **Window Class**: `DynamicMediaMainWindowClass` (`WS_OVERLAPPEDWINDOW`, initial dimensions `1200x780`).
- **DPI Manifest**: `resources/app.manifest` declares `PerMonitorV2` DPI awareness and Common Controls v6.
- **Retouching Note (DPI Scaling)**: Current layout coordinates in `dm_main.c` use fixed pixel constants (`58px` header, `340x96` bookmark cards, `180x172` media cards, `400px` inspector pane). When retouching for 150%–200% high-DPI displays, scale pixel constants using `MulDiv(px, GetDpiForWindow(hwnd), 96)` and handle `WM_DPICHANGED` to recreate `font_ui`, `font_title`, and `font_mono`.

### Visual Tokens & Typography
- **Canvas Background (`brush_bg`)**: `RGB(17, 19, 24)` (`#111318`)
- **Card / Header / Footer Surface (`brush_card`)**: `RGB(25, 28, 36)` (`#191C24`)
- **Hairline Border Pen**: `RGB(42, 48, 60)` (`#2A303C`, `PS_SOLID`, `1px`)
- **Primary Selection Accent (`brush_accent`)**: `RGB(59, 130, 246)` (`#3B82F6`, `2px` border on selected media card)
- **Semantic Text Colors**:
  - Primary Title Text: `RGB(241, 245, 249)` / `RGB(248, 250, 252)`
  - Secondary / Path / `.xcache` Telemetry: `RGB(148, 163, 184)`
  - Bookmark Item Count Link: `RGB(96, 165, 250)`
  - Live-Updated (`ReadDirectoryChangesW`) Badge: `RGB(52, 211, 153)`
  - Unpin Action Label: `RGB(248, 113, 113)`
- **Fonts (`CLEARTYPE_QUALITY`)**:
  - `font_ui`: `Segoe UI`, `-14`, `FW_NORMAL`
  - `font_title`: `Segoe UI`, `-16`, `FW_SEMIBOLD`
  - `font_mono`: `Consolas`, `-12`, `FW_NORMAL`, `FIXED_PITCH`

### Top Header Controls (`y = 0..58`)
Created as child `BUTTON` windows in `WM_CREATE`:

| Control ID | Constant | Bounds (`x, y, w, h`) | Behavior |
| :--- | :--- | :--- | :--- |
| `1001` | `ID_BTN_HOME` | `170, 14, 92, 30` | Stops `DmWatcher`, increments `folder_generation`, returns to `DM_VIEW_HOME`. |
| `1002` | `ID_BTN_ADD_BOOKMARK` | `270, 14, 110, 30` | Opens `SHBrowseForFolderW`, adds bookmark to `xcache.db`, opens folder. |
| `1004` | `ID_BTN_TOGGLE_SHELL` | `388, 14, 136, 30` | Toggles user-scoped `HKCU` Windows Explorer context menu (`Explorer Menu: ON/OFF`). |
| `1003` | `ID_BTN_CLEAR_CACHE` | `532, 14, 110, 30` | Calls `dm_db_clear_all_thumbnails` and clears in-memory thumbnail bitmaps. |

Right-aligned `.xcache` telemetry renders in `draw_header` at `x = 620 .. width - 16`.

### Views & Hit-Testing Sync Rules
1. **Bookmarks Homepage (`DM_VIEW_HOME`)**:
   - Renders `340x96` cards (`gap = 16`, starting `x = 20`, `y = 74 + 42 - scroll_y`).
   - `handle_mouse_click` MUST stay aligned with `paint_home_view` coordinates:
     - Top-right region (`mx >= x + card_w - 72 && my <= y + 36`) triggers `dm_db_remove_bookmark` (`Unpin`).
     - Remainder of card triggers `open_folder`.
2. **Active Folder Gallery & Live Preview (`DM_VIEW_FOLDER`)**:
   - Left thumbnail grid occupies `x = 18 .. split_x` (`split_x = client.right - 400`, clamped `>= client.right / 2`), using `180x172` cards (`gap = 14`, `y = 72 - scroll_y`).
   - Right preview inspector occupies `split_x + 8 .. client.right - 16`, `y = 70 .. client.bottom - 34`.
   - Video, animated WebP, animated GIF, and PNG frames blit via `StretchDIBits(..., HALFTONE, SRCCOPY)` from 32-bit top-down BGRA buffers (`biHeight = -h`).
   - Animated frames advance via `WM_TIMER` (`ID_TIMER_ANIM = 2001`) using each frame's decoded `delay_ms` (clamped `>= 16ms`).

### Worker Threading & Shutdown Contract
- Background workers (`thumb_worker_proc`, `preview_worker_proc`) NEVER touch Win32 GDI handles or UI controls directly; they post `WM_DM_THUMB_READY` (`WM_APP + 1`) and `WM_DM_PREVIEW_READY` (`WM_APP + 3`).
- `ReadDirectoryChangesW` (`dm_watcher.c`) posts `WM_DM_FILE_CHANGED` (`WM_APP + 2`) on media creation/modification/removal.
- Workers increment/decrement `app->active_workers` (`InterlockedIncrement`/`InterlockedDecrement`) and check `folder_generation`; `wWinMain` drains `active_workers` before calling `free_entries` and `dm_db_close`.

### Recommended GUI Retouching Tasks
1. **Double-Buffered `WM_PAINT`**: Paint into an off-screen `CreateCompatibleDC` / `CreateCompatibleBitmap` backbuffer before `BitBlt` to eliminate flicker during scrolling and high-FPS video playback.
2. **Dark Owner-Drawn Toolbar Buttons**: Replace standard light Win32 `BS_PUSHBUTTON` buttons with `BS_OWNERDRAW` (`WM_DRAWITEM`) matching `#191C24` / `#2A303C` / `#3B82F6` dark studio styling.
3. **Inspector Playback Controls**: Wire `ID_BTN_PLAY_PAUSE` (`1005`) and `ID_BTN_REFRESH_FOLDER` (`1006`) (already reserved in `dm_main.c`) inside the bottom bar of the right inspector pane.
4. **Per-Monitor DPI Scaling**: Add `WM_DPICHANGED` handling and scale card/font dimensions dynamically.

---

## 2. Companion Web Setup Console (`src/App.tsx`, `src/index.css`)

- Separate React 19 + Tailwind CSS v4 target (`Plus Jakarta Sans` + `JetBrains Mono` with `tabular-nums`, dark slate `bg-slate-950` / `bg-slate-900` / `bg-blue-600`).
- Keep `npm run build` and `npm run lint` passing independently of native Windows builds.


---

## 3. Source-audited redesign target

The geometry and control table above document the current implementation at the audit baseline. They are not the target final layout. The authoritative design is DESKTOP_REDESIGN_IMPLEMENTATION.md.

Core visual and interaction repairs:
- Replace the fixed four-button header with a responsive command bar using stable command IDs, toolbar order/visibility preferences, separators and overflow.
- Recalculate geometry on WM_SIZE and WM_DPICHANGED. Use one layout model for painting, hit-testing and keyboard focus.
- Add drag-reorderable toolbar commands, show/hide, separators, overflow and reset-to-default, persisted through SQLite app_settings.
- Introduce a collapsible left folder tree, breadcrumb/address bar, Back/Forward/Up/Home, central responsive gallery and independently resizable optional inspector.
- Double-buffer WM_PAINT. Normal animation ticks invalidate only the card/inspector rectangles that actually changed. Do not erase or repaint the entire client area for each frame.
- Add independent per-card preview state and a bounded scheduler. Gallery playback is restricted to the first five seconds and is always silent.
- Add APNG support separately from still PNG. Verify actual FFmpeg demuxer/decoder support before promising any candidate video format.
- Integrate optional QuickLook with a configured QuickLook.exe or Bridge.exe path; Spacebar passes the selected file's complete absolute path.
- Implement the real Settings window from SETTINGS_MENU_SPEC.md. Reserved control IDs or database helpers do not count as implemented UI until wired and tested.

Main source audit points:
- native/src/dm_main.c:46-70 app state; :186-232 preview workers; :332-422 folder enumeration; :559-652 gallery/inspector paint; :656-718 mouse selection; :720-744 fixed buttons; :882-892 timer invalidation; :912-942 direct painting.
- native/src/dm_paths.c:49-69 current extension whitelist.
- native/src/dm_decoder.c:129-221 PNG; :223-315 WebP; :316-453 GIF; :454-575 FFmpeg video; :576-617 decoder dispatch/thumbnail.
- native/include/dm_types.h:10-17 media-kind enum and frame/result data.
- native/src/dm_db.c:534-574 SQLite settings helpers.
