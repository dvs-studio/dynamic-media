# DM-DESKTOP — Image Sequence to Video Export

**Target:** native Windows x64, strict ISO C17/Win32, using the repository's existing FFmpeg integration.
**Status:** detailed implementation specification. This document does not claim the workflow is implemented.

## 1. User workflow

Add a right-click command named **Render Image Sequence to Video…** when the user right-clicks:
- a recognized image-sequence member; or
- a folder/selection that contains a confidently detected numbered image sequence.

Do not show it for an unrelated single still unless the user explicitly chooses a multi-image selection. The command opens a sequence review dialog before any encoding starts.

The workflow has four stages:
1. Detect and preview the proposed sequence.
2. Choose Simplified Preset or Manual settings.
3. Confirm output path and start.
4. Show a persistent, non-blocking progress/loader window while FFmpeg runs in the background; allow cancellation and report success/failure only after process exit and output validation.

The gallery remains usable during encoding. The loader must not be a modal UI-thread wait loop.

## 2. Sequence detection and review

Reuse existing filename/sequence recognition where safe, but do not reuse DJV launch behaviour as the encoder's input contract. Build an explicit sequence model containing:
- canonical parent directory;
- filename prefix, numeric frame token and extension;
- detected start/end frame and actual frame count;
- detected frame-number padding;
- natural sort order;
- missing-frame ranges;
- source dimensions, pixel formats and alpha presence where probeable;
- selected input list and source fingerprint.

Never infer sequence membership from extension alone. Avoid grouping unrelated files with similar names. Require a confidence threshold and show the exact first/last frame, count, FPS assumption and any gaps in the review dialog. Let the user adjust start/end and frame rate.

Default missing-frame policy should be **Stop and report**. Optional Skip Missing may be offered with a clear warning that timing/duration changes. Never silently duplicate a prior frame or synthesize black frames. Explicitly selected image lists must preserve the user's order unless they choose natural-sort ordering.

Support image2 numbered patterns when the set is truly regular. For irregular names or sparse frame numbers, write a temporary concat manifest in the app's cache/temp directory; escape paths according to FFmpeg concat-demuxer syntax and test Unicode, quotes, backslashes, drive letters and spaces. Do not build a shell command by concatenating untrusted paths.

## 3. Simplified preset dialog

The first dialog should be compact and understandable. Recommended controls:
- output filename and Browse destination;
- frame rate dropdown plus Custom FPS;
- preset selector;
- output sizing selector;
- optional audio track checkbox and file picker (off by default);
- estimated duration and frame count;
- Advanced… opens Manual settings;
- Render and Cancel.

Recommended presets (show only codecs actually available in the linked FFmpeg build):
- **Balanced MP4** — H.264 if available, broadly compatible pixel format, sensible quality/bitrate.
- **High Quality MP4** — H.264/H.265 only when encoder is present; higher quality and larger output.
- **Compact WebM** — VP9 only when available; compact web-oriented output.
- **Editing / Intermediate** — a suitable intra-frame or lossless-capable codec only if present and explain large file size.

Do not promise H.264, H.265, VP9, AV1, AAC or any encoder merely because FFmpeg is linked. At startup or dialog construction, query avcodec_find_encoder and muxer availability for each preset. Hide unavailable choices or clearly disable them with a reason. Never silently switch to a different codec/container. If no supported preset is available, direct the user to Manual mode and explain the installed encoder capability.

Provide a short human-readable summary such as “MP4 · 1920×1080 · 30 FPS · H.264 · balanced quality”. Do not expose CRF, GOP, pixel format or muxer flags in the simplified dialog.

## 4. Output sizing: Auto-size and Ignore source-size differences

Make these two behaviours explicit and separate; avoid an ambiguous single “ignore size” toggle.

**Auto-size output (default):**
- Inspect all frames, not just the first.
- If dimensions are identical, use their native dimensions.
- If dimensions vary, compute a deterministic output canvas from the largest source width and height, rounded to encoder-compatible even dimensions when required.
- Preserve aspect ratio. Default fit is contain/pad, centered on the canvas; never stretch faces/artwork.
- Preserve alpha only for an explicitly selected alpha-capable output. Most MP4 presets composite onto a configurable background (default black) because common H.264 formats do not preserve alpha.
- Show final output dimensions before confirmation.

**Ignore source-size differences:**
- Permit mixed input dimensions instead of rejecting the sequence.
- Normalize each frame to the chosen output canvas using the selected fit policy: Contain, Cover/Crop or Stretch (Stretch requires explicit warning).
- User can choose Auto-size canvas or a manual width/height.
- Explain that “Ignore source-size differences” does not mean discarding image data or ignoring output dimensions; it means the frames may have different input sizes and will be normalized.

**Manual output size:**
- Width/height fields with aspect-lock toggle.
- Optional even-dimension enforcement for codecs that require it.
- Fit mode and background colour for letterboxing.
- Validate dimensions and maximum pixel count before launch; reject zero, negative, overflow and unreasonable sizes.

## 5. Manual dialogue

Manual mode exposes only settings supported by the installed FFmpeg build:
- container/muxer and codec;
- frame rate (integer or rational, e.g. 24000/1001);
- output width/height and aspect lock;
- input-size mismatch policy;
- fit mode (contain, cover/crop, stretch);
- pixel format and alpha policy;
- quality mode (constant-quality/CRF when supported, target bitrate, or lossless where supported);
- quality value with codec-specific range and help;
- preset/speed profile where supported;
- GOP/keyframe interval;
- optional audio file, codec, sample rate and bitrate;
- overwrite behaviour and destination.

Use codec-specific controls and ranges. Do not reuse a CRF scale across unrelated codecs. Validate codec/muxer compatibility with FFmpeg before enabling Render. Present a final command summary in human language, not raw shell syntax. Advanced users may optionally expand a read-only diagnostic command/argument preview.

## 6. FFmpeg process architecture

The repository already links FFmpeg libraries for video decode/probe. Prefer libavformat/libavcodec/libavfilter/libswscale APIs for an in-process encoder if the required encoder and muxer components are available in the current vcpkg build. This avoids external executable discovery and command-line injection. However, if the project chooses the user's/system FFmpeg executable or a packaged ffmpeg.exe, use CreateProcessW with a correctly constructed Windows argv and no cmd.exe/shell intermediary.

Before implementation, audit current vcpkg FFmpeg features and linked libraries. The existing manifest currently lists avcodec, avformat, swscale, swresample and zlib; it does not establish that every desired encoder, muxer or libavfilter feature is enabled. Check actual encoder/muxer availability at runtime and adjust vcpkg features deliberately. Update DEPENDENCIES.md, vcpkg.json, CMake link targets and package DLL closure together if new libraries/features are needed. Do not download FFmpeg or codecs at runtime.

For external-process mode:
- use CreateProcessW, explicit executable path, correctly quoted argv and a controlled working directory;
- never pass through cmd.exe, PowerShell or ShellExecute command strings;
- use inheritable pipes or a dedicated progress pipe for machine-readable progress;
- drain stderr continuously to avoid pipe deadlock;
- create a Job Object, assign the process and terminate the job on cancellation/app exit;
- close every process, thread, pipe and Job Object handle;
- use a unique temporary output path and atomic final rename after validation.

For library mode:
- own and free AVFormatContext, AVCodecContext, AVFrame, AVPacket, AVIOContext, SwsContext, SwrContext and filter graph resources on every error path;
- send/receive packets/frames correctly, flush encoder, write trailer and close IO;
- handle timestamps, rational FPS, pixel-format conversion, colour metadata and alpha policy;
- check every FFmpeg return code and propagate readable errors.

## 7. Background loader, progress and cancellation

The loader is a normal non-blocking window/panel:
- sequence name and output path;
- current stage (Scanning, Preparing, Encoding, Finalizing, Validating);
- progress bar and percentage when measurable;
- current frame / total frames, elapsed time and optional estimated remaining time;
- Cancel button;
- expandable diagnostic details.

Use FFmpeg machine-readable progress (for CLI, -progress pipe:1 with -nostats) or frame counters from the library encoder. Do not parse localized human console text for primary progress. If progress cannot be measured, show indeterminate animation and truthful stage text rather than a fake percentage.

All scanning, probing, encoding and validation run off the UI thread. UI receives compact progress messages through the app's existing worker/message queue. Never call SendMessage with pointers whose lifetime ends before the receiver handles them; use owned messages or a synchronized result queue. Protect against stale window/job IDs.

Cancellation must be cooperative first. For library mode, stop accepting frames, flush/close safely where possible and remove incomplete temporary output. For CLI mode, request graceful termination, wait a bounded period, then terminate the Job Object. Keep the incomplete temporary file separate from any existing destination. Never delete or overwrite the user's previous output on cancel/failure.

When the process exits:
1. check exit code;
2. confirm output exists and is non-empty;
3. probe the output using FFmpeg and verify a video stream, expected dimensions, frame rate/time base and plausible duration;
4. optionally decode first/middle/last frames as a smoke check;
5. atomically move temp output to final destination;
6. only then show Completed and enable Open Output Folder / Play Video.

On failure, preserve diagnostic log, remove only the incomplete temporary artifact, and show a concise actionable error. Never report success merely because the progress reached 100%.

## 8. Output safety and file naming

- Default output name derives from sequence stem and chosen container.
- Never overwrite without explicit confirmation.
- If destination is the same folder as input, ensure generated output cannot be re-detected as an input frame.
- Exclude output/temp/manifest files from sequence enumeration.
- Write manifests and temporary files under a unique .Xcache/jobs or app temp job directory, not among source frames.
- Clean abandoned job files on next startup only after checking no active process owns them.
- Preserve source frames; encoding is non-destructive.
- Record a job ID, source fingerprint, settings and output metadata for diagnostics, not a permanent copy of the user's media list unless required.

## 9. Tests and acceptance

Unit tests:
- numbered sequences with varied padding, prefix, extension and start number;
- gaps, duplicate numbers, natural sort, mixed explicit selection and false-positive grouping;
- Unicode/long paths, quotes and spaces in manifest/argv;
- identical and mixed image dimensions, odd dimensions and alpha;
- rational FPS and frame count/duration calculations;
- unavailable codec/muxer and invalid setting ranges;
- output collision and cancel/failure cleanup.

Integration tests using generated tiny fixtures:
- render a short PNG sequence to each available test preset;
- verify stream, dimensions, FPS, duration and decode first/middle/last frames;
- confirm source frames remain unchanged;
- simulate missing encoder, invalid input, disk-full/write failure, cancel during scan/encode/finalize and process crash;
- ensure an existing destination survives failed/cancelled jobs;
- verify UI remains responsive while encoding and progress updates do not freeze gallery playback.

Definition of done:
- right-click command appears only for valid sequence contexts;
- simplified and manual dialogs both work;
- Auto-size and Ignore source-size differences have distinct, understandable behaviour;
- all output presets are runtime-verified against actual encoders/muxers;
- background loader reports truthful progress and cancellation works;
- successful output is probed before atomic finalization;
- tests and Windows CI/package checks pass;
- docs distinguish implemented, partial and unverified items.
