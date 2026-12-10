## Inspector audio controls and looping — 2026-12-10

The selected-audio Inspector now exposes:
- Hover preview delay slider from 100 to 2000 ms. Dragging updates the timer immediately; release persists the new delay. A pending hover audition is rescheduled to the new delay.
- Loop toggle, persisted as `audio.preview_loop`. The setting is applied to the audio service immediately and is shared by hover audition and manual Inspector playback.
- Play/Stop button for the currently selected audio file.

When Loop is enabled, the FFmpeg audio worker seeks back to the stream start and flushes the decoder/resampler when it reaches EOF. Leaving the hovered audio item or pressing Stop cancels the loop. Hover playback still uses the original media file; it does not create a permanent audio cache.


# Audio Hover Playback & Native UI Retuning

**Date:** 2026-12-01  
**Scope:** DM-DESKTOP native Win32/C17 application only.

## Audio hover playback

- Audio files (`DM_MEDIA_AUDIO`) are auditioned directly from the original file through FFmpeg decoding and WASAPI output. Audio playback does not create a thumbnail, waveform, or playback cache file.
- Hover dwell is configurable through `audio.hover_delay_ms`, defaulting to **1500 ms**. Accepted values are 100–10000 ms.
- Once playback begins, it continues until the source reaches EOF or the user moves away, changes the hovered audio card, deactivates the window, or explicitly stops playback. The old five-second cap is removed from the audio path.
- The audio service remains single-stream. Switching cards invalidates the prior request token and stops the prior stream; leaving the card uses the existing stop/fade behaviour.
- Existing volume and stop-fade settings remain. Video and all non-audio media remain muted.
- The legacy `audio.preview_duration_ms` key is ignored during migration so older settings stores remain readable without retaining a playback cap.

## Settings control propagation

- The settings dialog resolves one preview palette and applies it to the settings window, category content pane, labels, edits, list boxes, checkboxes and combo-box controls.
- Native visual styles are disabled for settings controls where necessary so parent `WM_CTLCOLOR*` handlers can apply selected foreground and surface colours consistently.
- Appearance mode and custom text/icon colour edits refresh all child controls immediately, not only the page background.
- Push buttons in Settings and Customize Toolbar are owner-drawn with rounded corners, a subtly darker fill, a low-contrast edge and transparent outer padding.

## Scrollbar and workspace buttons

- The Settings content pane uses an application-drawn vertical scrollbar with a rounded thumb, palette-aware track, wheel scrolling, page clicks and thumb dragging.
- Main toolbar, overflow, gallery overlay and Inspector action buttons use rounded GDI drawing. The outer inset remains transparent so the button edge does not create a rectangular padded border.
- Default button fill is a small darkening of the surrounding panel surface; hover, pressed and selected states remain distinct and use the semantic accent palette.

## Verification boundary

The requested verification is compile-only. A successful compile does not establish Windows visual correctness, playback-device compatibility, settings persistence on an existing profile, or interaction quality at every DPI. Those require manual Windows desktop validation and are not claimed by a compile-only check.


## 2026-12-01 — Audio autoplay responsiveness and immediate theme refresh follow-up

The current source already has a single FFmpeg/WASAPI audio service, audio-card hover dwell timer and EOF-based playback. The current saved/default dwell is 1500 ms; the requested upgrade target is 300 ms by default, configurable from 100–2000 ms. Preserve any existing explicit user value during migration. Keep one stream, 30% default gain, 100 ms fade, stop/fade on pointer exit or window deactivation, and playback to EOF. This is only for DM_MEDIA_AUDIO. Video remains muted and retains its separate five-second visual preview.

The theme refresh follow-up is specified in [FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md](FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md), Section 6. In particular, the main HWND invalidation in WM_THEMECHANGED / WM_SYSCOLORCHANGE is not enough to guarantee immediate child-control repaint. Implement a central palette-generation transaction, notify open dialogs, rebuild GDI resources safely, and invalidate/redraw all child HWNDs immediately without waiting for mouse movement.

The responsive 300 ms dwell and guaranteed all-child theme repaint are target changes, not claims about the currently deployed source. Validate both on Windows.
