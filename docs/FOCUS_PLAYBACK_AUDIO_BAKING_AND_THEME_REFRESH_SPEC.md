# DM-DESKTOP — Focus Playback, Audio Hover, Video Cache Baking & Immediate Theme Refresh

**Project:** DM-DESKTOP — native Windows x64 media browser  
**Implementation language:** strict ISO C17 + Win32; React/Vite remains a separate setup console  
**Documentation status:** source-audited implementation contract and upgrade plan; this document does not itself implement native code  
**Audit snapshot:** main branch commit fd638558b206d703f039cd2b2b8fb855dc3ca8bd (2026-12-01)

## 1. Purpose and non-negotiable product behaviour

This specification consolidates four connected upgrades. The desktop application must:

1. Automatically audition an audio file when the pointer remains over its gallery card for the configured dwell interval. Audio playback is independent of video/animated-image playback and must never unmute a video.
2. Animate every eligible visual-media card in the gallery focus region: every card intersecting the visible gallery viewport, plus one complete additional gallery row immediately below the viewport as a warm-focus zone. There must be no fixed four-card playback ceiling.
3. Bake a compact, compressed preview for every eligible video in the opened folder, including videos that are not currently visible. The user can choose the baking frame rate and maximum pixel dimension independently of live gallery playback settings.
4. Apply theme changes immediately to the main window, every child control, settings dialogs, popups and custom-drawn surfaces. No mouse movement, hover, resize or unrelated timer tick may be required to make the selected theme appear.

These are separate subsystems with shared UI and scheduling boundaries. Do not solve one by weakening the reliability of another.

## 2. Current source audit — verified baseline

The following findings were checked against the current main-branch source snapshot:

| File / function | Current responsibility | Consequence |
|---|---|---|
| native/src/dm_main.c — pump_visible_previews | Iterates visible gallery entries and queues animatable cards only when dm_ui_card_is_visible returns true | There is no one-row-ahead warm-focus zone yet |
| native/src/dm_preview_scheduler.c — dm_scheduler_set_limits | Clamps concurrent decode jobs to 1–4 | This is worker concurrency, not a valid limit on the number of cards that may be active |
| native/src/dm_preview_scheduler.c — dm_scheduler_pop_next | Rejects work when active jobs or reserved/current frame memory reaches the configured budget | The existing full-frame reservation model can prevent additional visible cards from becoming ready |
| native/src/dm_settings.c / dm_settings.h | gallery.target_fps, gallery.max_preview_dim, gallery.concurrent_jobs and gallery.preview_memory_mb control live preview work | These must remain distinct from persistent video-cache bake settings |
| native/src/dm_settings.c / dm_settings.h | cache thumb_max_dim controls poster-thumbnail pixels | Poster size must not be silently reused as baked-video resolution |
| native/src/dm_main.c — WM_MOUSEMOVE / ID_TIMER_AUDIO_DWELL | Detects hovered audio cards and starts a dwell timer | Hover audition is already wired into the native window |
| native/src/dm_audio_preview.c | FFmpeg decode + WASAPI output; one service/stream; monotonic elapsed telemetry; playback ends at EOF or stop | Audio playback is not the same thing as the waveform/VU renderer |
| native/src/dm_main.c — refresh_theme_and_fonts | Resolves palette and rebuilds theme GDI resources/fonts | Palette refresh exists; child repaint propagation needs stronger guarantees |
| native/src/dm_main.c — WM_THEMECHANGED / WM_SYSCOLORCHANGE | Refreshes theme and calls InvalidateRect on the main HWND | The current path does not explicitly invalidate all child HWNDs; a child may retain old pixels until another event causes it to repaint |

### 2.1 Important corrections to older notes

- Audio is no longer intended to stop after five seconds. The current audio service plays to EOF unless stopped. The five-second cap belongs only to the muted video gallery preview segment.
- The current audio hover delay is 1500 ms by default. This is a source/settings fact, not the desired responsiveness target in Section 4.
- The 1–4 scheduler setting is a bound on simultaneous worker jobs. It must not be exposed or described as a four-card active-preview limit.
- The current scheduler's memory reservation is based on retaining decoded frames for the preview segment. Merely removing the numeric worker clamp or raising the memory budget is not an acceptable unlimited-preview implementation.
- Existing folder preparation creates poster thumbnails and audio waveform data. It does not yet constitute a persistent compressed video-loop cache for every video.

## 3. Focus playback: viewport plus one-row heat zone

### 3.1 Focus-region definition

Calculate the focus region from the actual DPI-scaled gallery client rectangle and the final card rectangles after layout, filtering, sorting, resizing and scrolling.

Use three priority classes:

**HOT — visible focus**
- Every video, GIF, animated WebP and APNG card whose rectangle intersects the visible gallery viewport is HOT.
- A partially clipped card counts as visible if its intersection area is non-zero and it meets the minimum visibility threshold selected by the implementation (recommended: at least 1% of card area or a minimum 8 DIP intersection in both axes).
- Every HOT card must have a valid playback state and continue advancing frames while the application is active.
- Selection may raise scheduling priority but must not be the only way a card becomes animated.

**WARM — one row ahead**
- Include one complete row of eligible animated-media cards immediately below the bottom edge of the visible gallery viewport.
- WARM cards are part of the animation experience, not static thumbnails. They should be decoded/prepared before they enter HOT and should animate at a lower scheduling priority.
- The row is calculated from the gallery's real grid row height plus vertical spacing, not an assumed pixel constant.
- If the gallery uses variable-height rows, include cards whose top edge falls within the next row band determined by the layout engine.
- The warm band must not include the entire folder or multiple hidden pages.

**COLD — outside focus**
- Cards outside HOT and WARM do not continue decoding or advancing.
- Pause their playback state and release transient decoded frame buffers when safe.
- Keep their persistent compressed cache and small poster thumbnail; scrolling back must not force a complete video re-bake if the cache is still valid.

The requested warm zone is one row below the viewport. Do not silently substitute one row above, a fixed number of cards, or a percentage of the folder.

### 3.2 No four-card active-preview ceiling

Remove any code path that treats four as the maximum number of cards allowed to animate. Do not replace it with another arbitrary card count.

Keep bounded worker concurrency. A shared worker pool of 1–4 workers (or a separately profiled configurable pool) is acceptable because it limits simultaneous CPU-heavy decode tasks, not the number of playback states. A single worker pool must service many independent card playback states fairly.

The implementation must separate:

- **Active-card count:** every eligible HOT and WARM card; no hard-coded count ceiling.
- **Decode worker count:** bounded number of threads/tasks doing expensive decode operations at one moment.
- **Playback state count:** one lightweight state per HOT/WARM card.
- **Transient decoded memory:** small bounded frame rings or equivalent per-card working sets, not a complete five-second uncompressed frame sequence for every active card.
- **Persistent cache:** compressed preview clips on disk.

Do not create one thread per card. Do not open a new worker thread for every scroll event. Do not serialize all card animations onto the UI thread.

### 3.3 Streaming frame architecture

The recommended implementation is to make baked compressed preview clips the source for gallery playback after cache generation:

1. Each cache record identifies the compressed preview clip and its decode metadata.
2. Each active card owns a lightweight playback state: cache key, decoder/demux state or a safe shared decode handle, current timestamp/frame, loop mode, priority class, last presentation time, request generation and a small frame-ring reference.
3. The shared decode pool services frame requests for many cards. Each decoder context must be serialized; never concurrently call FFmpeg on the same context without an explicit safe design.
4. Keep only the current frame plus a small look-ahead ring (recommended 2–3 frames per active card) in transient memory. Recycle buffers after presentation.
5. The central gallery timer advances presentation clocks and invalidates only changed card rectangles. It must not perform blocking file I/O or full decode work.
6. Preserve frame timestamps and residual elapsed time. Do not drift by assuming every decoded frame has exactly 1/FPS duration.
7. Use fair round-robin or deficit-round-robin scheduling within each priority tier so one slow or corrupt file cannot starve later cards.

If using separate FFmpeg contexts per active card, they must not imply one thread per card. Context creation, packet/frame ownership, teardown and decoder calls must be serialized through the worker pool or otherwise demonstrably thread-safe.

### 3.4 Resource pressure without silently stopping cards

The phrase “no limit” means no arbitrary four-card cap. It does not mean ignoring finite CPU, GPU, RAM or decoder capacity.

When the HOT/WARM population grows, adapt quality instead of silently freezing cards:

1. Protect all HOT cards first.
2. Reduce WARM cadence before HOT cadence.
3. Reduce transient frame-ring depth before dropping cards.
4. If still necessary, reduce decode resolution per card using a documented adaptive scale tier.
5. Preserve all HOT/WARM playback states and keep advancing them at the best sustainable cadence.
6. Surface an unobtrusive “Preview quality reduced under load” state and expose diagnostic counters: HOT count, WARM count, active workers, queued frame requests, dropped/deferred frame count, current/budget memory and effective FPS.
7. Restore the requested quality gradually after load falls; avoid oscillating every timer tick.

Never allocate a complete 5-second raw frame set for every active card. Never let a large folder force unbounded allocations. Use overflow-checked arithmetic and per-frame allocation failure handling.

Recommended cadence policy:
- HOT: requested live preview FPS from gallery settings; under pressure, degrade only as necessary and report effective cadence.
- WARM: target approximately 50–70% of HOT cadence by default, with a minimum useful cadence of 4 FPS while resources permit. The warm row must visibly animate.
- Selected card: highest priority within HOT, but must not starve other visible cards.
- Background cache bake: lower priority than HOT/WARM presentation and yield during sustained interactive load.

### 3.5 Scroll, resize and focus transitions

Recompute focus membership after:
- vertical/horizontal gallery scroll;
- mouse wheel, scrollbar drag, keyboard navigation or page movement;
- window resize and DPI change;
- navigation/inspector pane open/close or resize;
- tile-size change;
- filter, sort or search change;
- folder switch or watcher-driven list refresh;
- window activation/deactivation and minimize/restore.

On a scroll event:
1. Recalculate HOT/WARM membership immediately using current card rectangles.
2. Promote newly visible WARM cards to HOT without restarting from the beginning if their decoder state is valid.
3. Demote cards that leave HOT but remain in the warm row.
4. Pause/release cards leaving WARM.
5. Queue new WARM work at lower priority.
6. Cancel stale queued work using folder-generation + per-entry request-generation tokens.
7. Keep the folder-wide cache bake queue independent from the viewport queue.

On window deactivation/minimize, respect the existing pause-inactive preference and stop visual decode/presentation work. Audio hover playback must stop or fade according to the audio policy. On restore, recompute focus membership and resume from a defined timestamp or restart policy without accepting stale worker results.

### 3.6 Looping rules

- Preserve the existing five-second maximum source segment for video gallery previews.
- Video remains muted at all times.
- Apply the configured Source / Loop / Infinite / Off policy to the cached five-second clip; do not accidentally turn gallery preview into full-length video playback.
- GIF/WebP/APNG retain their own frame-delay and embedded loop metadata behaviour, with the explicit loop-mode override already specified elsewhere.
- Reuse decoded state and cache files across loop boundaries. Do not reopen or re-transcode the source on every loop.
- Invalid timestamps, zero-duration frames and single-frame media must not create busy loops.

## 4. Audio autoplay on hover

### 4.1 User-facing behaviour

Audio autoplay applies only to entries classified as DM_MEDIA_AUDIO. It must never play video audio, even if a video contains an audio stream.

When the pointer enters an audio card:
1. Record the canonical source path and a monotonically increasing hover/request token.
2. Start a configurable dwell timer.
3. If the pointer remains on the same audio card until the timer expires, the application is active and not minimized, and autoplay is enabled, start the audio stream.
4. If the pointer leaves, changes card, starts a drag, changes folder, deactivates the window or disables the feature before the timer expires, cancel the pending start.
5. If another audio card becomes the hover target, stop/fade the previous stream and start the new card only after its own dwell interval.
6. When playback reaches EOF, stop naturally and leave the card's waveform/VU idle.
7. A speaker overlay may provide explicit play/stop override; it must not create multiple simultaneous streams.

### 4.2 Recommended defaults and controls

The current code default is 1500 ms. For responsive hover audition, change the recommended default to **300 ms**, with a user-adjustable range of **100–2000 ms**. Keep migration of existing saved values deterministic; do not silently reset a user's explicit preference.

- Autoplay on hover: On by default, user can turn it off.
- Hover dwell: 300 ms recommended default.
- Gain: 30% application gain by default, adjustable 0–100%.
- Stop fade: 100 ms default, adjustable 0–300 ms.
- Playback length: to EOF; no five-second audio cap.
- Simultaneous streams: exactly one.
- Source: original audio file through FFmpeg decode and WASAPI output; no audio playback cache and no modification of the original.
- Visual feedback: existing non-baked waveform plus left/right RMS/VU activity; distinguish Loading, Playing, Stopping, EOF/Idle, Error and Unavailable states.

If a user moves away from the audio card, stop promptly and apply the configured fade. Do not wait for EOF after pointer exit. Do not leave sound playing behind another folder or another application focus state unless a separate explicit background-audio preference is deliberately introduced (not part of this task).

### 4.3 Robustness requirements

- Use request tokens so a late decode/open from an earlier hover cannot start after the pointer has moved to another card.
- Recheck token, window activation, current hover identity and feature enabled state immediately before WASAPI Start.
- Ensure every FFmpeg packet/frame/codec/format and WASAPI COM object is released exactly once on EOF, cancellation, device removal and decode failure.
- Handle no default audio endpoint, endpoint changes, unsupported formats and corrupt files without crashing the gallery.
- Avoid allocating per-sample heap buffers in the hot render loop where reusable conversion buffers can be used safely.
- Keep the UI thread non-blocking; decoder and WASAPI work remains on the audio service thread.
- Do not confuse elapsed-time telemetry with a playback timeout.

### 4.4 Audio acceptance tests

- Hover an audio card for less than dwell: no audio starts.
- Hover beyond dwell: one stream starts.
- Move away before dwell: no delayed playback.
- Move away during playback: configured fade and stop occur.
- Move directly from audio A to audio B: A stops and B starts only after its dwell.
- Rapidly move A → B → A: stale requests never start.
- Let a long audio file play beyond five seconds: it continues to EOF.
- Hover a video with an audio track: no sound.
- Minimize/deactivate the app: audio stops/fades.
- Disable autoplay while a file is playing: stop/fade immediately.
- Test no audio device, endpoint removal and corrupt input.

## 5. Video preview baking: independent FPS and pixel dimensions

### 5.1 Do not conflate the three existing pixel/FPS controls

The current settings model already contains separate values:
- gallery.target_fps — live gallery playback decode target;
- gallery.max_preview_dim — live gallery preview dimension;
- cache.thumb_max_dim — poster-thumbnail maximum dimension.

The new persistent video cache must add its own settings. Do not overload or silently repurpose any of the three existing controls.

Add a distinct cache-bake profile and independent values:
- video.cache_preset
- video.cache_fps
- video.cache_max_dim_px
- optionally video.cache_codec and video.cache_quality when the UI exposes safe codec-specific choices.

Recommended initial defaults:
- preset: Balanced;
- bake FPS: 8;
- maximum long-edge dimension: 240 px;
- segment duration: 5 seconds (fixed existing gallery contract);
- audio: disabled / stripped;
- output: compressed preview clip, not raw BGRA frames.

Recommended validated ranges:
- bake FPS: integer 1–30;
- max dimension: integer 128–1920 px;
- preserve source aspect ratio; the configured dimension is the maximum long edge, not a forced square output;
- never upscale a source whose native dimensions are smaller than the requested maximum;
- round output dimensions to encoder-compatible even values where required, without changing aspect ratio beyond normal rounding tolerance.

These defaults are a starting profile and must be profiled on representative low-spec Windows hardware before declaring them optimal.

### 5.2 Presets plus manual pixel/FPS controls

The user must have both convenient presets and explicit manual control.

Suggested bake presets:
| Preset | Max long edge | FPS | Intended use |
|---|---:|---:|---|
| Economy | 160 px | 6 | Lowest storage/CPU cost |
| Balanced | 240 px | 8 | Recommended general gallery cache |
| High | 480 px | 15 | More detail and smoother motion |
| Custom | User value | User value | Explicit manual control |

UI behaviour:
- A preset dropdown selects a starting pair of values.
- Display a numeric “Baked preview size (px)” input and “Baked preview FPS” input in the same section.
- Users can manually edit either numeric value without having to accept a preset's fixed dimensions.
- Editing either value changes the effective preset label to Custom, while preserving the user's typed values.
- Selecting a named preset repopulates both values and persists them.
- Show a short explanation that the pixel value is the maximum long edge and aspect ratio is preserved.
- Do not hide the numeric controls behind a vague “Custom quality” toggle. Manual values must remain discoverable.
- Validate on edit and on settings load; reject malformed, negative, overflowed or out-of-range values without corrupting the last valid setting.
- Provide a reset-to-preset action that is explicit and does not reset unrelated gallery, appearance or cache settings.

Keep live preview controls in their own group. The live target FPS may remain 8–30; the cache-bake FPS is independently 1–30. A user lowering bake FPS must not make already-open live previews slower unless they separately change the live setting.

### 5.3 Folder-wide bake queue

For each opened folder:
- Enumerate every supported video entry, not only visible cards.
- Check the folder-local .Xcache/video-previews record before decoding.
- Skip a valid cache entry whose source identity and bake settings fingerprint match.
- Queue missing, stale, corrupt or incompatible cache entries.
- Continue baking while the user scrolls; viewport changes must not cancel or rebuild the folder bake queue.
- Cancel only on explicit user cancel, folder generation change according to the documented ownership policy, application shutdown, or a defined safety/storage failure.
- One file failure must not abort the remainder of the folder queue.
- Report progress as completed / total and current filename; support cancellation.
- Use bounded background bake workers and low priority relative to HOT/WARM playback.
- Never modify, rename, re-encode in place or delete the original media file.

The folder-wide bake queue and viewport playback queue are independent. A file can be baked while off-screen, and a visible file can use a valid cached clip immediately.

### 5.4 Encoded cache format and lifecycle

The current poster cache is a header plus raw BGRA pixels. It is not an encoded animated preview. Add a separate video-preview cache format.

- Store compressed clips under the folder's hidden .Xcache/video-previews directory (or the established fallback cache root when the folder is not writable).
- Use the linked FFmpeg build's actually available encoders. Probe encoder availability at runtime/build validation; do not assume AV1, VP9, HEVC or any other optional encoder exists.
- Select a broadly compatible low-overhead fallback supported by the shipped FFmpeg build. Keep codec choice explicit in metadata and file extension.
- Use codec-aware quality controls. Do not reuse a single CRF value across unrelated codecs.
- Strip audio and subtitles; retain only the short muted visual preview.
- Preserve timestamps and requested frame rate as far as the source allows; variable-frame-rate input must not be treated as constant-frame-rate merely because the target is an integer.
- Write to a unique temporary file, flush/close successfully, validate it by reopening/probing, then atomically rename into the cache destination.
- A crash or cancellation must never leave a partial file looking valid.
- Metadata should include source canonical path, size, high-resolution modification time where available, optional content fingerprint, source dimensions, duration/segment bounds, output dimensions, codec, FPS, encoder parameters, schema version and settings fingerprint.
- Invalidate only the affected video cache when source identity or relevant bake settings change. Changing UI theme, toolbar, font or audio gain must not invalidate video clips.
- Clean old versions using bounded LRU/size policy; never delete source media or bookmarks.
- Treat network drives, removable media, read-only folders and fallback cache paths explicitly.

### 5.5 Cache/playback relationship

After a valid baked clip exists:
- Gallery playback should use the compressed cache as its preferred source.
- If baking is pending, a visible card may use a low-resolution live source decode as a temporary fallback; replace it with the baked clip when ready without a flash or stale frame.
- A cache decode failure should mark that cache entry invalid and enqueue a single rebuild, with backoff to prevent endless retry loops.
- Do not simultaneously retain a full five-second decoded source frame set and a second full decoded cache frame set.
- Looping repeats the five-second cached segment; no audio is present in the cache.

## 6. Immediate theme refresh — eliminate mouse-movement dependency

### 6.1 Source-grounded likely failure

The main window currently refreshes the palette/GDI cache and then invalidates its own HWND for WM_THEMECHANGED and WM_SYSCOLORCHANGE. The current path does not explicitly request an immediate redraw of every child HWND. A child edit, combo, list, button or separately owned dialog can therefore retain old painted pixels until Windows later invalidates it due to pointer movement, focus, hover or another event.

This is a strong source-grounded lead, not a proven single root cause. The implementing agent must trace the complete settings-apply path and child-dialog paint handlers before finalizing the fix.

### 6.2 Required central refresh transaction

Create one central theme-apply transaction used by:
- custom palette text/hex edits;
- preset selection;
- text contrast mode changes;
- light/dark/system appearance changes;
- system WM_THEMECHANGED, WM_SYSCOLORCHANGE and WM_SETTINGCHANGE notifications;
- DPI/font scale changes where GDI resources depend on DPI.

The transaction must:
1. Update the canonical settings values.
2. Resolve the final semantic palette exactly once.
3. Increment a monotonically increasing theme_generation.
4. Rebuild cached brushes, pens and fonts before any repaint uses them.
5. Reapply DWM backdrop/material using the resolved palette and safe solid fallback.
6. Notify open native child dialogs and popup windows that the palette generation changed.
7. Update child-control text/background/icon colours from the same palette generation.
8. Invalidate the main window and all child HWNDs.
9. Request an immediate, non-erasing redraw; do not wait for the next WM_MOUSEMOVE or gallery timer.
10. Persist settings after validation, without writing every intermediate invalid hex keystroke.

For a normal theme change, use the equivalent of RedrawWindow with RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE, followed by an immediate update where needed. Use no-erase/double-buffered painting to avoid flashing. Do not use RDW_ERASE indiscriminately.

### 6.3 Child controls and dialogs

- Audit every Settings category control, owner-drawn button, edit, combo, list, checkbox, scrollbar, toolbar overflow popup, context menu, inspector action and transient modal/modeless dialog.
- Child controls must obtain foreground/background/edge colours from the current palette generation, not stale copied RGB values.
- For controls using WM_CTLCOLOR*, ensure the correct handler is reached and returns a brush whose lifetime is valid.
- For owner-drawn controls, repaint the entire control from current semantic tokens; do not depend on hover state to refresh its fill.
- Recreate fonts only when font family/scale/DPI changes; theme-only colour changes should not needlessly recreate fonts.
- Delete old GDI objects only after they have been deselected from every DC/control that may still reference them.
- When a dialog is open while the main theme changes, refresh that dialog too. When a new dialog opens, initialize it from the current generation.
- Handle WM_THEMECHANGED, WM_SYSCOLORCHANGE and relevant WM_SETTINGCHANGE notifications; do not rely only on one message.
- Respect Windows high-contrast/accessibility settings where appropriate, while keeping the app's own custom palette behavior predictable.

### 6.4 Avoid repaint regressions

- Do not redraw every child at 16 ms gallery timer cadence.
- Theme generation changes only when a theme-related value actually changes.
- Batch multiple related control edits into one refresh transaction where practical.
- Preserve the existing back buffer and dirty-rectangle rendering for animation.
- Theme refresh is a rare full UI repaint; normal preview frames remain targeted invalidations.
- Recompute layout only if font metrics, font scale or DPI changed, not for a pure colour-only edit.

### 6.5 Theme acceptance tests

- Change each preset while the pointer remains stationary: every surface updates immediately.
- Edit a custom primary text colour and background colour: all affected labels, controls, icons and buttons update without mouse movement.
- Change theme while Settings is open: Settings and main window both update.
- Change theme while a popup/overflow/context menu is open: it closes safely or repaints with the new palette; no stale GDI brush use.
- Change Windows system theme/high contrast while app is open: system-following mode updates immediately.
- Resize or change DPI after theme update: fonts and cached resources remain correct.
- Repeat 100 theme changes under GDI handle monitoring: no monotonic GDI object leak, stale brush or crash.
- Confirm no flicker, black rectangles or one-frame old-colour flash.

## 7. Settings persistence and migration

Add the new settings through the existing DmSettings defaults, validation, INI parsing and SQLite key/value persistence path. Use stable keys:
- video.cache_preset
- video.cache_fps
- video.cache_max_dim_px
- optionally video.cache_codec and video.cache_quality only after codec support is verified.

Do not rename or repurpose:
- gallery.target_fps
- gallery.max_preview_dim
- gallery.concurrent_jobs
- gallery.preview_memory_mb
- cache.thumb_max_dim
- audio.hover_delay_ms
- audio.preview_volume_pct
- audio.stop_fade_ms.

Migration requirements:
- Existing profiles with no new keys receive safe Balanced defaults.
- Existing valid values survive application upgrade.
- Invalid values fall back to defaults and are reported in diagnostics.
- Preset selection and manual overrides serialize consistently.
- Resetting Gallery/Cache settings resets only the corresponding new keys.
- Theme or audio setting changes never trigger a video-cache rebuild.
- Include defaults.ini entries and settings round-trip tests.

## 8. Implementation map for the coding agent

Read AGENTS.md, AI_HANDOVER.md, SETTINGS_MENU_SPEC.md, VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md, AUDIO_HOVER_AND_UI_RETUNING.md, VISUAL_REDESIGN_AND_LOOPING_PREVIEW_SPEC.md, BUILD_DIAGNOSTICS.md and IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md before editing.

Inspect current source again; do not assume the audit snapshot remains current after other commits.

### Phase A — establish and test current behavior
- Trace the hover card hit-test, timer cancellation, audio service token checks and all stop paths.
- Trace the settings Apply path, theme palette generation, WM_CTLCOLOR/WM_DRAWITEM and child HWND ownership.
- Instrument focus membership and scheduler queue/worker/memory decisions for a folder containing more than four simultaneously visible videos.
- Record current effective FPS, decode worker count, active-card count and memory reservations.

### Phase B — settings and theme refresh
- Add the independent bake preset/FPS/pixel settings to DmSettings, defaults.ini, parse/save/validate/reset paths and Settings UI.
- Make numeric pixel/FPS controls editable with clear units and validation.
- Implement the central theme-generation transaction and all-child immediate redraw.
- Add focused tests before starting the video-cache encoder work.

### Phase C — focus playback scheduler
- Replace viewport-only membership with HOT + one-row WARM focus region.
- Remove any per-card active-preview ceiling; keep bounded worker concurrency.
- Replace full-segment raw frame retention with streaming/small frame rings fed by the compressed cache.
- Add fair scheduling, adaptive quality and diagnostics.
- Preserve stale-result rejection, folder generations, shutdown ordering and safe decoder cleanup.

### Phase D — folder-wide video cache baker
- Implement folder enumeration and incremental cache validation.
- Add encoded five-second muted preview generation with configurable FPS and max long-edge pixels.
- Add atomic output, metadata/fingerprint validation, cancel/progress, failure isolation and cache cleanup.
- Make scroll/viewport changes independent from folder bake cancellation.

### Phase E — audio polish
- Change the default hover delay to the recommended 300 ms while retaining user configurability.
- Preserve EOF playback, single-stream ownership, 30% default gain and 100 ms stop fade.
- Verify video remains silent and stale hover requests cannot start.

### Phase F — verification and handover
- Add regression tests listed below.
- Run focused CTest targets, then all native tests under Windows MSVC x64 + Ninja.
- Verify install, runtime self-check, DLL closure and portable ZIP.
- Manually test on Windows at multiple DPI scales and with more than four visible video cards.
- Update implementation status only after code and tests actually pass. Keep documentation-only, compile-only, full CI and manual UI outcomes separate.

## 9. Required automated regression coverage

### Focus/scheduler
- 1, 4, 5, 8, 12 and 20 animated video cards inside HOT/WARM region.
- More than four visible cards all acquire playback states; no fixed four-card cutoff.
- One full row below viewport enters WARM; second row below remains COLD.
- Scrolling promotes WARM to HOT without restart flash.
- Scroll reversal and rapid wheel/scrollbar drag do not accept stale results.
- Selected card priority does not starve other visible cards.
- Worker count remains bounded independently of active-card count.
- Memory remains bounded with a large HOT/WARM population.
- Under pressure WARM cadence/resolution degrades before HOT cards are stopped.
- Window minimize/deactivate pauses according to settings; restore recomputes focus.
- Folder switch invalidates stale decode jobs but does not corrupt a completed cache.

### Video baking
- Bake every eligible video in a folder with more files than the number of worker slots.
- Scroll during baking; queue continues.
- Cancel and restart; valid completed cache files are reused.
- Source modification, source replacement and FPS/pixel changes invalidate only affected preview clips.
- Theme, font, audio and toolbar changes do not invalidate video cache.
- Invalid encoder availability, disk full, read-only folder, corrupt source and interrupted temp file fail safely.
- Verify encoded file can be reopened and contains no audio stream.
- Verify output dimensions preserve aspect ratio and never exceed configured max long edge.
- Verify actual frame rate/PTS metadata and five-second maximum segment.
- Cache cleanup never touches original files or unrelated database records.

### Settings/theme/audio
- FPS and pixel settings survive restart and settings migration.
- Preset selection followed by manual edit becomes Custom and preserves the entered value.
- Theme updates repaint all child controls without pointer movement.
- Audio autoplay dwell, cancellation, EOF, fade, device failure and video-muted cases pass.

## 10. Definition of done

The task is complete only when:
- Every eligible HOT card and the one-row WARM band animate; there is no four-card active-preview cap.
- No one-thread-per-card implementation exists; worker concurrency and transient memory remain bounded.
- Folder baking covers every supported video independently of scroll position.
- The user can set cache FPS and maximum pixel dimension numerically, in addition to selecting presets.
- The baked cache is genuinely compressed, validated, incremental and audio-free.
- Audio hover autoplay is responsive, one-stream-only and plays to EOF; video remains muted.
- Every theme change appears immediately on every affected native surface without requiring mouse movement.
- Settings persist and migrate safely.
- Automated tests, full Windows CI and manual Windows UI checks are recorded separately and pass.

**Do not mark this specification as implementation.** The source audit confirms existing audio audition and theme infrastructure, but the HOT/WARM scheduler, unlimited active-card policy, persistent compressed video cache baker, independent bake FPS/pixel settings and guaranteed all-child theme refresh still require implementation and verification.
