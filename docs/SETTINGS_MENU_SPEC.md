## Audio loop and settings-panel refresh — 2026-12-10

- Gallery & Playback now includes `Loop audio preview until hover ends or playback is stopped`, persisted as `audio.preview_loop`.
- The selected-audio Inspector exposes the same loop setting and applies it live to the audio preview service.
- A settings-window-owned 1.5-second timer refreshes dynamic cache and appearance status labels on the active settings page. It invalidates only the settings content pane and does not rebuild the dialog or reload the main application. The timer is stopped when the settings window is destroyed.


# Dynamic Media — Complete Native Settings Menu Specification

**Purpose:** Detailed design contract for the Settings interface in the native Windows desktop application.
**Status:** Implemented in `native/src/dm_settings.c`, `native/src/dm_theme.c`, and `native/src/dm_dialogs.c` (78-key `resources/defaults.ini` + SQLite schema, pure-C17 settings/theme tests passing on Linux `-std=c17` + ASan/UBSan; Windows CI build & interactive Win32 dialog checks await push).
**Related document:** DESKTOP_REDESIGN_IMPLEMENTATION.md.

## 1. Settings window layout and behavior

Open Settings from the main command bar and with Ctrl+, (unless the shortcut is remapped later). Use a resizable native window with:
- A left category navigation list.
- A right scrollable settings panel for the active category.
- A category heading and short explanatory subtitle.
- Bottom actions: Apply, Save/Close, Cancel and Reset this category.
- A distinct Reset all settings action requiring confirmation.

Apply updates the current session immediately where safe but does not claim the change is saved until Save/Close. Save/Close persists changes and closes the dialog. Cancel discards unapplied edits. Reset this category restores only that category's defaults. Reset all changes preferences only; it must not delete bookmarks, source files, thumbnail cache or Explorer context-menu registration.

Use checkboxes for toggles, dropdowns/segmented choices for fixed options, sliders with visible values for ranges, and path fields with Browse buttons. All controls must be keyboard accessible, high-DPI aware and visually consistent with the dark native app.

## 2. General

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Startup page | Quick Access / Last opened folder | Quick Access | Choose initial view. |
| Remember last folder | Checkbox | On | Restore last valid folder at startup. |
| Restore window size and position | Checkbox | On | Restore a valid on-screen window geometry. |
| Start maximized | Checkbox | Off | Start maximized but preserve normal window dimensions. |
| Confirm before clearing cache | Checkbox | On | Protect against accidental thumbnail-cache purge. |
| Confirm before removing bookmark | Checkbox | On | Confirm bookmark removal. |
| Single-click folder navigation | Checkbox | Off | Default remains double-click to open folders. |
| Show status bar | Checkbox | On | Show path, item count, selection and activity. |

## 3. Appearance and layout

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Theme | System / Dark / Light | Dark | Dark is the initial product theme; implement other modes only when contrast is tested. |
| Accent color | Presets plus custom | Blue | Selection and focus accent with accessible contrast. |
| UI scale | System / 100% / 125% / 150% / 200% | System | Must cooperate with PerMonitorV2 DPI changes. |
| Density | Comfortable / Compact | Comfortable | Change card spacing and row height. |
| Gallery tile size | Small / Medium / Large / Auto | Medium | Reflow gallery while preserving image aspect ratio. |
| Navigation pane | Checkbox | On | Show/hide folder tree. |
| Inspector pane | Checkbox | On | Show/hide selected-item inspector. |
| Show filename | Checkbox | On | Display names with ellipsis when required. |
| Show media-type badge | Checkbox | On | VIDEO, GIF, WEBP, APNG or PNG. |
| Show preview metadata | Checkbox | On | Display concise duration/resolution information. |
| Toolbar labels | Icons / Icons and text / Automatic | Automatic | Use overflow when available width is insufficient. |

The application must retain usable minimum gallery width. As width decreases, collapse optional panes predictably rather than compressing cards beyond usability.

## 4. Navigation and folders

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Show drives in navigation | Checkbox | On | Show fixed/removable drive roots reported by Windows. |
| Show network locations | Checkbox | On | Include reachable network locations without blocking startup probes. |
| Show hidden items | Checkbox | Off | Respect Windows hidden/system attributes and preference. |
| Show folders in gallery | Checkbox | On | Folders are navigable but never decoded as media. |
| Sort by | Name / Type / Date modified / Size | Name | Apply consistently. |
| Sort direction | Ascending / Descending | Ascending | Persist separately from sort key. |
| Folders first | Checkbox | On | Keep directory entries before files by default. |
| Watch current folder | Checkbox | On | Use ReadDirectoryChangesW for current folder. |
| Restore selection after refresh | Checkbox | On | Preserve selected item by normalized full path where possible. |
| Recent address history | Numeric limit | 20 | Bounded local history; never upload paths. |

Back, Forward, Up, Home, breadcrumb navigation and editable address entry remain core functions. Do not bury them behind settings switches.

## 5. Gallery and playback

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Animate eligible gallery items | Checkbox | On | Autoplay visible eligible cards. |
| Preview segment duration | Fixed/read-only | 5 seconds | Product requirement. No setting may extend gallery video playback beyond five seconds. |
| Gallery preview audio | Fixed/read-only | Always muted | Product requirement. No audio toggle; do not decode/output gallery audio. |
| Target preview frame rate | 12 / 15 / 24 fps | 15 fps | Scheduling target; source timestamps govern actual frame presentation. |
| Concurrent preview jobs | 1 / 2 / 4 / 6 | 4 | Upper concurrency bound; profile before raising defaults. |
| Maximum preview dimension | 240 / 320 / 480 px | 320 px | Longest edge, aspect ratio preserved. |
| Loop animated images in preview window | Checkbox | On | Applies to GIF/WebP/APNG according to supported loop metadata; videos never loop. |
| Pause off-screen cards | Checkbox | On | Off-screen cards stop consuming decode work. |
| Pause when app inactive/minimized | Checkbox | On | Suspend gallery preview while not visible. |
| Show muted video badge | Checkbox | On | Communicate silent preview. |
| Restart when card re-enters view | Checkbox | On | Restart first-five-second segment from zero. |

The segment duration and muted behavior are fixed product contracts. Do not add a setting allowing audio, full-length gallery video or video looping.

## 6. QuickLook and optional external tools

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Enable QuickLook handoff | Checkbox | On | Enables Spacebar handoff for selected files. |
| QuickLook executable | Full path field + Browse + Auto-detect | Not configured | Full QuickLook.exe path for compatible MSI/ZIP distributions. |
| QuickLook Bridge helper | Full path field + Browse + Auto-detect | Not configured | Full Bridge.exe path for supported running-instance/Store integrations. |
| Preferred method | Automatic / Bridge / QuickLook.exe | Automatic | Prefer supported Bridge integration; direct EXE only when compatible. |
| Test QuickLook | Button | — | Test using selected file and report success/failure. |
| DJV executable (`integrations.djv_exe_path`) | Full path field + Browse + Auto-detect | Not configured | Optional `djv.exe` / `djv_view.exe` for still/image-sequence review after user confirmation. |
| Everything executable (`integrations.everything_exe_path`) | Full path field + Browse + Auto-detect | Not configured | Optional `Everything.exe` for instant path/query launch (`-path` / `-search`). |
| Spacebar action | Fixed: Preview selected file | Space | Sends full absolute path. |

All external executables/helpers (`QuickLook.exe`, `Bridge.exe`, `djv.exe`, `Everything.exe`) are optional user-installed programs. Never assume PATH or bundle them into Dynamic Media or CI. Store Unicode-safe full paths and construct arguments via explicit quoting for `CreateProcessW`.

## 7. Toolbar customization

Provide a dedicated customization dialog plus a right-click toolbar “Customize…” command.

Available commands should include:
- Back, Forward, Up, Home.
- Address/breadcrumb and Search.
- Add Bookmark and Refresh.
- Sort, Filter and Tile Size/View Mode.
- Toggle Navigation and Toggle Inspector.
- QuickLook, Browse Location, Open with DJV, and Everything Search.
- Settings and Customize Toolbar.

The dialog must contain:
1. Available commands list.
2. Current visible toolbar ordered list, including separators.
3. Overflow/hidden commands list.
4. Drag reorder with insertion marker.
5. Show/hide controls.
6. Keyboard Move Up/Move Down alternatives.
7. Add/remove separator.
8. Restore Default.
9. Preview, Apply, Save and Cancel.

Default order is Navigation, Location/Search, Bookmark/Refresh, Gallery controls, Pane toggles, Customize/Settings. Hidden toolbar commands remain accessible through menus/shortcuts. Persist stable command IDs, not localized labels or screen coordinates. Validate duplicates, unknown commands and invalid separator placement.

## 8. Cache and storage

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Cache location | Automatic / Portable | Automatic | Preserve LOCALAPPDATA and portable.flag logic. |
| Maximum cache size | Numeric MB | 2048 MB | Enforce only after implementing safe measured cleanup. |
| Automatically clean obsolete cache | Checkbox | On | Remove stale cache entries under documented rules. |
| Retain poster thumbnails | Checkbox | On | Controls persistent poster thumbnail cache. |
| Show cache telemetry | Checkbox | On | Display cache count/size. |
| Clear thumbnail cache | Button | — | Remove thumbnail files and matching DB rows safely. |
| Clear preview-frame cache | Button | — | Only enabled if a distinct preview-frame cache is actually implemented. |
| Open cache folder | Button | — | Open resolved cache path in Explorer. |

Clearing thumbnails must not delete bookmarks, app settings or original media. Keep database and filesystem cleanup consistent.

## 9. Windows Explorer integration

| Setting | Control | Default | Required behavior |
|---|---|---|---|
| Explorer context menu | Checkbox | Off unless already installed | Register/unregister existing Dynamic Media command. |
| Context-menu label | Read-only | Bookmark in Dynamic Media | Keep existing user-facing action. |
| Integration status | Status indicator | Actual detected state | Never show ON unless actual HKCU registration exists. |
| Repair integration | Button | — | Recreate only this application's HKCU keys. |

All registry access must remain scoped to HKCU. Do not require admin rights or write broad HKLM/HKCR integration.

## 10. Keyboard shortcuts

Initially provide a searchable read-only shortcut reference. Do not expose user-editable remapping until conflict detection exists.

| Shortcut | Action |
|---|---|
| Space | QuickLook/Bridge preview for selected file. |
| Esc | Close current Dynamic Media dialog or dismiss in-app transient panel. |
| Alt+Left | Back. |
| Alt+Right | Forward. |
| Alt+Up | Parent folder. |
| Alt+Home | Quick Access. |
| Ctrl+L | Focus address field and select current path. |
| Ctrl+F | Focus current-folder search. |
| F5 | Refresh current folder. |
| Ctrl+, | Open Settings. |
| Arrow keys | Move selection through gallery grid/list. |
| Enter | Open selected folder; use the defined default open action for selected file. |

Space must not launch QuickLook while an address/search/edit control has keyboard focus. Resolve the selected path from the current item model, not an outdated array index.

## 11. Advanced and diagnostics

Provide safe diagnostic information:
- Current FFmpeg/libwebp/giflib/libpng decoder versions.
- Preview queue count and active worker count.
- Cache path, item count and storage size.
- Current folder watcher state.
- Open diagnostic log folder.
- Copy diagnostic summary.
- Reset application layout.
- Restore application preferences.

Do not expose a hardware-decoding toggle until such a code path exists and is tested. Advanced settings must never bypass the scheduler's concurrency or memory limits.

## 12. About

Show Dynamic Media version, native C17/build information, license notices, third-party dependency notices, repository/project link and credits. Identify QuickLook as an optional independent application with its own project/license.

## 13. Persistence, namespacing and defaults precedence

Use the existing SQLite app_settings table and dm_db_get_setting/dm_db_set_setting functions. Suggested key namespaces:
- general.*
- appearance.*
- navigation.*
- gallery.*
- quicklook.*
- toolbar.*
- cache.*
- explorer.*
- advanced.*

Store scalar values as strings with validated parsing. Store toolbar layout as a validated sequence of stable command IDs and separators. Validate every loaded value and fall back if malformed.

Load preferences in this order:
1. Built-in safe fallback defaults.
2. Installed resources/defaults.ini.
3. User overrides from SQLite app_settings.

SQLite user overrides take precedence over shipped defaults. Saving updates SQLite. Reset-to-defaults removes/replaces only preference keys. It must not purge bookmarks or thumbnail rows.

The current defaults.ini contains only thumb_max_dim, max_anim_frames, live_watch_enabled and xcache_mode, and the current main program does not load it. Add the loader before treating defaults values as active behavior. Document all implemented keys and their defaults.

## 14. Settings acceptance checklist

- [ ] Every category above exists in the native Settings window.
- [ ] Every setting is connected to real application behavior; no decorative/inert controls.
- [ ] Apply, Save/Close, Cancel, category reset and full reset have distinct correct behavior.
- [ ] Preferences persist after app restart.
- [ ] Invalid/missing values safely fall back.
- [ ] Reset never deletes bookmarks, thumbnails or source files.
- [ ] Toolbar order, visibility and separators persist and restore.
- [ ] QuickLook/Bridge paths are validated and Unicode-safe.
- [ ] Gallery remains exactly five seconds and always muted.
- [ ] Settings window is keyboard accessible and PerMonitorV2 DPI aware.


## 2026-11-30 — Appearance and continuous preview extension

See docs/VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md. Extend existing settings categories and SQLite persistence. Appearance adds five theme preset cards, semantic custom palette editor with HEX/RGB/native picker, text colour mode Automatic (default)/Light/Dark/Custom, icon colour mode, Segoe UI Variable/Segoe UI font selection and 90–130% font sizing, plus live preview. Preserve Apply, Save & Close, Cancel and reset semantics.

Gallery & Playback adds Source / Loop / Infinite / Off policy. Infinite repeats already-decoded frames; for video this is the existing five-second muted segment, not the entire source. Optional boundary blending comes later and is off by default. Migrate gallery.loop_animated_images and existing appearance.theme/accent_color safely. New controls must be functional and persisted, not decorative.


## 2026-11-30 — New interaction and appearance controls

Extend existing settings with the full detail in `VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md` Sections 14–15:

**Appearance & Layout:** Material Appearance enable; Solid/Mica/Acrylic mode; optional custom tint and scope; Windows Fluent / Classic Windows / Compact Studio / Custom font combination; UI font scale; continue automatic text contrast by default. Mica/Acrylic must fall back to solid when unsupported.

**Gallery & Playback:** retain Source/Loop/Infinite/Off for image/video preview (infinite video repeats only the predecoded five-second muted segment). Add Efficient/Balanced/High/Custom quality profile. Balanced recommended default: poster bake 256 px, live preview 320 px at 15 fps, 2 concurrent jobs and 96 MiB preview memory budget. Keep poster resolution distinct from selected inspector still-image resolution.

**Audio Preview:** `audio.hover_preview_enabled` defaults on; playback only for `DM_MEDIA_AUDIO` after approximately 300 ms hover, 5-second sample cap, 30% app gain, one stream, fade/stop on leave. Add mute and volume controls. Preserve current focus waveform/VU animation. Video remains muted and all non-audio media stays silent.

**Drag/drop:** no preference is needed for basic Explorer drop; all default operations are navigation/select/bookmark, never implicit file transfer. Settings may expose “Enable drag and drop” only if it genuinely disables the OLE target.


## Audio hover playback update — 2026-12-01

This update supersedes any earlier five-second audio sample or 300 ms dwell wording in this specification. `audio.hover_preview_enabled` remains on by default. The configurable `audio.hover_delay_ms` now defaults to **1500 ms** (range 100–10000 ms). Once started, audio plays to EOF or until hover leaves / the user stops it. Audio is streamed directly from the original file and does not use a playback cache. The existing volume and stop-fade controls remain. Video preview timing and mute rules are unchanged.


## 2026-12-01 — Whole-folder compressed video preview cache settings

Add a distinct Video Preview Cache group. The current target_fps remains the live preview sampling setting; do not silently reuse it as the persistent cache FPS.

- Enable video preview cache: on/off.
- Cache FPS: custom integer, default 8 fps, range 1–30.
- Cache maximum long edge: default 240 px; avoid upscaling smaller source video.
- Codec: Auto by default; only expose encoders detected in the linked FFmpeg build.
- Compression: Ultra-light default with codec-aware quality/bitrate setting and Custom mode. AV1 is preferred if available and fast enough; test VP9/HEVC/H.264 fallbacks. Do not equate CRF numbers across codecs.
- Preview duration: default existing five-second muted segment.
- Background bake worker count: bounded and separate from number of visible cards allowed to animate.
- Show folder bake progress, cache hits, completed/failed count, current file, cache bytes and Cancel.

Changing source timestamp/size or cache FPS/dimension/codec/quality/duration invalidates only the affected cache record. Scrolling must not cancel baking. See docs/VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md.


## Addendum — Independent video cache bake settings and responsive audio audition

See [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md), Sections 4, 5 and 7. Add these controls to the native Gallery & Playback / Cache settings UI:

| Setting | Control | Recommended default | Validation / behavior |
|---|---|---:|---|
| Video cache preset | Dropdown: Economy / Balanced / High / Custom | Balanced | Preset fills FPS and max-pixel values; manual edits switch effective label to Custom |
| Video cache FPS | Integer input, FPS | 8 FPS | 1–30; independent of gallery live target FPS |
| Baked preview max dimension | Integer input, px | 240 px | 128–1920; maximum long edge, preserve aspect ratio, never upscale |
| Audio autoplay on hover | Checkbox | On | DM_MEDIA_AUDIO only; videos remain muted |
| Audio hover delay | Integer input, ms | 300 ms target | 100–2000; existing stored 1500 ms values must migrate without silently overwriting user choices |
| Audio preview volume | Integer/slider, % | 30% | 0–100; one stream only |
| Audio stop fade | Integer input, ms | 100 ms | 0–300 |

Suggested cache presets: Economy 160 px / 6 FPS; Balanced 240 px / 8 FPS; High 480 px / 15 FPS. Keep the FPS and pixel numeric fields visible and editable; do not hide them behind Custom-only UI. Selecting a named preset repopulates both. Editing either field selects Custom while preserving the entered value.

Do not repurpose gallery.target_fps, gallery.max_preview_dim or cache.thumb_max_dim. New persistent keys are video.cache_preset, video.cache_fps and video.cache_max_dim_px. Add defaults.ini, SQLite/INI load-save, validation, migration, category reset and settings round-trip tests. Theme/audio/toolbar changes must not invalidate video cache.

## Image sequence video export settings

The export dialog is job-scoped by default; do not clutter global Settings with every codec control. Persist only user convenience defaults (last preset, last FPS, last output folder, sizing preference) if appropriate. See IMAGE_SEQUENCE_TO_VIDEO_SPEC.md for preset/manual controls, sizing and validation.
