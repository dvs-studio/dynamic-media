# Dynamic Media — whole-folder compressed video preview cache and focus playback

Status: source-audited requirement and implementation plan, not implemented source code. This specification is based on current main source in dm_main.c, dm_decoder.c, dm_preview_scheduler.c, dm_settings.h and the .Xcache database/thumbnail helpers.

## User intent and behaviour contract

Dynamic Media must prepare a compact cached preview for every supported video file in the currently opened folder, not just the first few cards or the currently visible subset. Every video card that is in the active gallery viewport must play its preview loop. Cards outside that viewport must not keep decoding or rendering animation frames. The number of background worker threads is a resource setting; it must not become a hard cap on how many visible cards are allowed to animate.

Keep these as two separate systems:

1. **Folder-wide cache baking:** process every eligible video in the active folder, including off-screen entries. This is background preparation and should continue while the user scrolls. It stops only when the folder generation changes, the user explicitly cancels, the app exits, or a defined failure/space policy stops it.
2. **Viewport-focused playback:** animate every video card whose card rectangle intersects the visible gallery viewport. Cards outside the viewport are paused and their transient decoder/frame buffers are released or reduced. If the app is minimized/inactive and the user preference says pause inactive, pause all live playback.

The five-second muted preview segment is the existing gallery-preview contract and remains the default. Baking every video in a folder means every video file gets its own compact five-second preview cache; it does not mean transcoding the full original source video. Do not change the original media file.

## Source audit — why the current behaviour falls short

### Existing folder worker is poster baking, not video-preview baking

- dm_main.c thumb_worker_proc iterates app->entries from index zero through the entire folder entry array. It already prepares all eligible poster thumbnails and audio waveforms, subject to existing cache hits/failures.
- For video entries, that worker probes the source and calls dm_decode_thumbnail(). It stores only a single poster frame using dm_save_thumb_cache_file().
- dm_save_thumb_cache_file writes a small DmThumbHeader followed by raw BGRA pixel bytes. The current poster cache file is not compressed image data; it is raw pixels.
- There is no persistent encoded video-loop preview cache per video in the current source.

### Live animated preview is a separate viewport scheduler

- pump_visible_previews() enqueues only animatable cards for which dm_ui_card_is_visible() is true.
- It passes settings.target_fps and max_preview_dim into dm_scheduler_enqueue().
- DmSettings.concurrent_jobs is currently validated to 1–4. This caps simultaneous preview decode jobs, not the number of visible video cards that should ultimately be animated.
- DmPreviewScheduler also reserves memory based on estimated decoded BGRA frame buffers and a preview memory budget. This can prevent additional preview jobs from starting even when more video cards are visible.
- dm_decode_gallery_preview() clamps video preview duration to DM_GALLERY_PREVIEW_MAX_MS (the existing five-second segment) and samples at target_fps. It returns decoded frames in memory.
- WM_TIMER advances all ready, visible preview states. Off-screen previews may be paused/released according to pause_offscreen and restart_on_reenter.
- The current design therefore has a poster cache for all folder items, plus a separate limited-memory raw-frame live preview path. It does not persist a compressed animated preview for every video.

Do not misdescribe the current 1–4 concurrency setting as an explicit four-loop playback cap. It is a worker concurrency limit. The actual problem is that full-folder video clip baking is absent and the raw-frame/memory-budget live path can leave some visible cards waiting or not ready.

## Required folder-wide video bake

When a folder opens:

1. Enumerate every supported video entry in that folder after filtering hidden/system entries and excluding .Xcache internals.
2. For every video, check the video-preview cache metadata against source path, source modification time, source file size, cache format version, clip duration, cache FPS, output dimensions, codec and quality settings.
3. Skip valid cache hits. Queue every missing or stale preview, regardless of whether its card is currently visible.
4. Prioritize visible and selected cards first, then process the rest of the folder in a stable order. Priority must not discard lower-priority files.
5. Use a bounded worker pool. Do not spawn one thread per video. A folder with 100+ videos must still have a complete queue and visible progress.
6. Decode only the preview segment needed, scale and sample frames, encode a compact muted preview clip, then atomically publish it into the folder's hidden .Xcache.
7. Continue through per-file failures and record them as failed/skipped with a reason. One corrupt or unsupported file must not abort the whole folder bake.
8. Display total eligible videos, cache hits, queued, completed, failed, current file and progress. Keep the Cancel action responsive.
9. A scroll, selection change or card focus change must not cancel folder-wide baking. Folder navigation, explicit Cancel and shutdown must invalidate the active folder generation safely.
10. Preserve completed cache entries when the user cancels; do not delete valid previews just because the remaining queue was cancelled.

## Compact encoded preview format

The preview cache must be a real encoded video stream, not an array of uncompressed BGRA frames written to disk.

- Store each clip beneath the active folder's hidden .Xcache, in a dedicated video-previews subdirectory. Do not place cache files beside original videos.
- Use an internal FFmpeg decode/scale/FPS/encode pipeline. Do not shell out to an external FFmpeg executable or download encoders at runtime.
- Prefer AV1 when a suitable encoder is available and performance is acceptable. Probe actual linked FFmpeg encoder availability at runtime/build time; do not assume a particular libaom or SVT-AV1 encoder is compiled in. Fall back to VP9, then HEVC where available, then H.264 or another supported compact fallback.
- Use a container compatible with the selected codec. A Matroska preview container is a practical multi-codec option; do not hardcode a misleading extension.
- The gallery preview has no audio. Do not encode audio streams, source metadata, subtitles, attachments or unused streams.
- Strip nonessential metadata. Use a low-resolution output, a short clip, configurable FPS and a high-compression quality target.
- Keep the source's aspect ratio. Do not upscale small videos. Avoid odd dimensions when the selected pixel format requires even width/height.
- Use an atomic temporary output then rename after successful encoder flush and validation. A truncated or zero-byte file must never be registered as a cache hit.
- Record actual encoded byte size and chosen codec/encoder so the app can show cache savings and diagnose fallback behaviour.

### Ultra-light default profile

Recommended first default for the user-requested lightweight cache:
- Preview segment: existing 5 seconds, muted.
- Cache FPS: 8 fps default, manually editable from 1–30 fps.
- Maximum long edge: 240 px default, user-adjustable.
- Codec selection: best available compact codec, AV1 preferred when supported; capability-probed fallbacks.
- Quality: high-compression/low-bitrate default. For AV1/VP9 use a codec-appropriate CRF/quality target around the high-compression end (initial AV1 test target CRF 40–45); do not reuse the same numeric CRF across codecs without calibration.
- Pixel format: broadly compatible 4:2:0 where suitable.
- No audio, no subtitles, no metadata baggage.

This is a recommended starting profile, not a promise that every five-second video will have a fixed byte size. Measure output size and visual acceptability on representative clips. The user must be able to choose a different FPS and compression/quality setting.

## Settings and cache invalidation

Add a distinct Video Preview Cache settings group. Do not overload the existing live target_fps setting.

- video_cache_enabled — enable/disable folder-wide encoded video preview caching.
- video_cache_fps — custom cache FPS, default 8, valid range 1–30.
- video_cache_max_dim — long-edge cap, default 240 px, valid range appropriate to the existing preview system.
- video_cache_codec — Auto (default) or an explicitly available encoder option. Only show encoders actually supported by the linked FFmpeg build.
- video_cache_quality — Ultra-light default plus a Custom control. Store a codec-aware quality value/bitrate target; do not present one CRF number as equivalent across unrelated codecs.
- video_cache_duration_seconds — default 5 seconds to preserve the current gallery contract. Keep this distinct from full-source duration.
- video_cache_concurrent_jobs — bounded background encode workers, separate from visible playback count and existing decode worker count.
- Provide a folder bake progress/cancel control and a clear cache usage readout.

Invalidate/rebuild a cache record when the source mtime/size changes, cache version changes, selected FPS/resolution/codec/quality/duration changes, or the previous file fails validation. A cache setting change should not silently reuse a preview encoded with incompatible parameters.

Keep max_cache_size_mb and existing .Xcache cleanup policy. Track last access and remove least-recently-used preview clips when the cache limit is exceeded. Never remove source files.

## Focus playback — no four-card playback ceiling

- Define focused cards as all card rectangles intersecting the visible gallery viewport, not only the selected card and not only the first four visible videos.
- Every visible video with a valid cached preview must be eligible to animate at the configured preview FPS.
- A visible-card count greater than concurrent_jobs must not leave later visible cards permanently static. Use a shared, bounded decoder/worker pool and time-sliced scheduling to feed every visible card.
- Do not create one decoder thread per card. Avoid decoding the entire cached clip into full-size BGRA arrays for every card at once.
- Prefer streaming/decode-on-demand from the compact cache with a small per-card frame queue (for example, current/next frame buffers) and shared scheduling. If decoded frames are retained, account them against memory and release promptly.
- Off-screen cards must stop receiving frame updates and release decoder state/transient frames. On re-entry, reopen the cached clip and resume from the start or prior time according to the selected restart preference.
- Selected/hovered visible cards may receive priority, but other visible cards must continue to animate.
- If memory pressure rises, reduce decode buffer depth or quality/fps within explicit settings and show the fallback state; do not silently impose a fixed four-visible-card cap.
- If window inactive/minimized and pause_inactive is enabled, pause all playback. Background folder baking can continue unless the user pauses/cancels it.

## Cache metadata and safety

Each cache record should include:
- normalized source path or stable source key;
- source file size and last-write timestamp;
- cache schema/version;
- source preview segment duration;
- encoded cache FPS and output dimensions;
- codec/container/encoder name and quality mode;
- encoded file relative path, byte size and validation status;
- last-access timestamp and optional checksum.

Validate file existence, nonzero size, container/codec probe, expected duration and metadata before accepting a hit. Use relative paths within .Xcache and reject path traversal. Keep all writes under the current folder's cache root. Do not expose internal cache files as gallery media.

## Tests and acceptance criteria

1. Open a folder containing at least 12 videos, including a mixture of short/long and varied aspect ratios. Confirm the bake queue counts all supported videos, not just visible cards.
2. Confirm a valid cache hit is skipped and each missing/stale video gets a preview clip.
3. Confirm a folder with more than four simultaneously visible video cards shows every visible card animating, even though background encode/decode worker count remains bounded.
4. Scroll so previous cards leave the viewport: they stop updating and release transient decoder/frame state. Newly visible cards activate.
5. Confirm scrolling does not cancel the whole-folder bake queue.
6. Cancel folder baking: completed clips remain valid; unprocessed clips remain queued for next entry/retry.
7. Change a source video and confirm only that video's cache becomes stale.
8. Change cache FPS, dimensions, codec or quality and confirm affected preview clips rebuild.
9. Verify FPS by probing frame timestamps/count; verify muted/no-audio stream and actual encoded size.
10. Compare cache size and visual quality for AV1/VP9/fallback profiles. Record the encoder actually used.
11. Test malformed source, unsupported codec, disk full, encoder failure, shutdown during bake, folder switch and cache eviction.
12. Ensure the app remains responsive and no unbounded worker/thread creation occurs.

## Implementation boundary

This document is a specification. The current source has not yet implemented persistent compressed video preview clips, a full-folder video bake queue, or custom video_cache_fps. Update source, tests, Settings UI, bookmarks, changelog and handover before marking any of these features implemented.


## 2026-12-01 — Expanded focus heat zone, no active-card ceiling and manual bake controls

The consolidated requirements now live in [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md). This addendum is authoritative where earlier wording is less specific.

- HOT: every eligible animated-media card intersecting the visible gallery viewport.
- WARM: one complete additional gallery row immediately below the viewport. WARM cards are part of the animation experience and must animate/pre-decode at lower priority; they are not static thumbnails.
- COLD: all cards beyond the WARM row pause and release transient decoded buffers while retaining valid persistent cache.
- There is no four-card or other fixed active-card ceiling. The current 1–4 setting is bounded decode-worker concurrency only. Remove full-five-second raw-frame reservations as the mechanism that silently prevents later visible cards from becoming active. Use compressed cached clips, small per-card frame rings, fair shared workers and adaptive cadence/resolution.
- Add independent video.cache_fps (1–30; recommended Balanced default 8) and video.cache_max_dim_px (128–1920; recommended default 240 px maximum long edge). Provide presets plus always-discoverable numeric FPS and pixel inputs. Preserve aspect ratio and do not upscale.
- Continue folder-wide baking for every eligible video, including off-screen entries, regardless of scroll. Baking is not the same as live viewport playback. Use compressed five-second muted clips, atomic cache writes and source/settings fingerprint invalidation.

Do not mark these upgrades implemented until the automated multi-card, one-row warm-zone, cache, settings persistence and Windows desktop tests in the consolidated spec pass.

## Image sequence encoder integration

Folder-wide preview baking and user-requested sequence-to-video export are separate jobs. The former creates compact gallery cache previews; the latter creates a user-selected full output video with explicit codec, FPS, dimensions and optional audio. Both must use fair background scheduling and must not starve HOT/WARM gallery playback. See IMAGE_SEQUENCE_TO_VIDEO_SPEC.md.
