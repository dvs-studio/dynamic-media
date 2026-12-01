
# DM-DESKTOP — Final Media Workflow Completion

You are the senior native Windows C17 engineer completing the remaining media-browser features.

## Read first

Read AGENTS.md and current docs/AI_HANDOVER.md, BUILD_AND_RELEASE.md, DEPENDENCIES.md, BUILD_DIAGNOSTICS.md, GUI_RETOUCHING.md, IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md, MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md, AI_SKILLS_AND_EXTERNAL_REFERENCE_REPOS.md, FOCUS_PLAYBACK_AUDIO_BAKING_AND_THEME_REFRESH_SPEC.md, VIDEO_PREVIEW_CACHE_AND_FOCUS_PLAYBACK_SPEC.md and SETTINGS_MENU_SPEC.md. Re-audit source and CI; docs do not prove implementation.

## Architecture

- Native stays strict ISO C17 + Win32. No React/WebView/Electron replacement.
- Do not enable C++ at top-level CMake.
- Preserve SQLite .Xcache, settings and HKCU-only/reversible Shell integration.
- Shell, COM, model, image, video, encoder and filesystem work stays off UI thread.
- Generation tokens reject stale worker results.
- Never alter original model/image files except explicit transfer.

## Mandatory tasks

1. **DJV Open With:** open exact selected/active image with configured djv.exe. Do not substitute sequence pattern. Add separate explicit Open Image Sequence. Preserve Unicode/long-path-safe launch.

2. **Transparent PNG:** decode/resampler already alpha-aware. Fix GDI presentation: blit_bgra_fit uses StretchDIBits/BI_RGB/SRCCOPY, not alpha compositing. Composite against surface or use correctly premultiplied AlphaBlend. Add hidden-RGB and low-alpha fixtures.

3. **Show other files:** add setting and explicit OTHER classification. Folder scan skips DM_MEDIA_UNKNOWN. Use Shell IShellItemImageFactory asynchronously: real thumbnail first, icon fallback. Cache source distinction. Never auto-launch unknown files.

4. **3D thumbnails:** implement GLB/glTF, FBX and OBJ first; STL/PLY only with tests. Evaluate/pin cgltf and ufbx. Convert to common scene and deterministic bounded renderer. Add .xpng PNG-payload cache and per-model Set/Reset Custom Thumbnail. Never alter original files. Blender optional.

5. **Explorer thumbnails:** diagnose existing providers first. Optional Dynamic Media IThumbnailProvider + IInitializeWithStream x64 COM DLL is separate, opt-in, HKCU-reversible; do not overwrite another provider silently.

6. **Real file transfer:** inbound CF_HDROP currently navigates/selects/bookmarks; outbound COPY-only; inbound reports LINK. Implement explicit destinations and actual copy/move, accurate effects, progress/cancel/collision handling, mixed parents/directories/Unicode/long paths and safe partial cleanup. Default Copy; Move explicit; source stays until verified. No silent truncation. Preserve distinct navigation/bookmark.

7. **Shift navigation:** Shift+Left Back, Shift+Right Forward, Shift+Up parent. Handle before plain arrow selection, only main workspace focus. Preserve Alt and edit controls.

8. **Preview continuity:** every visible eligible preview HOT; one row below WARM; further rows COLD. No fixed active-card ceiling. Bounded workers allowed, but no visible/WARM card permanently freezes because queue/memory is full. Fair scheduling, small frame rings, compressed cache and adaptive quality (WARM first). Baking independent of viewport.

## References

Follow docs/AI_SKILLS_AND_EXTERNAL_REFERENCE_REPOS.md. Clone only needed references outside production:
- https://github.com/microsoft/Windows-classic-samples
- https://github.com/ufbx/ufbx
- https://github.com/jkuhlmann/cgltf
- https://github.com/KhronosGroup/glTF-Validator
- https://github.com/KhronosGroup/glTF-Sample-Assets
- https://github.com/assimp/assimp (optional C++ caveat)
- https://github.com/github/awesome-copilot
- https://github.com/anthropics/skills

Pin versions and read licenses. Do not package skill repositories or download dependencies at runtime.

## Implementation order

1. Re-audit current source and CI.
2. Fix exact DJV path and PNG alpha presentation with focused tests.
3. Add Show other files and Shell fallback.
4. Implement Shift shortcuts.
5. Implement real copy/move transfer.
6. Add model parsers, renderer, xpng cache and custom image override.
7. Integrate HOT/WARM no-frozen-card scheduler and existing independent bake FPS/pixel controls.
8. Update dependencies/settings/cache schema/tests/docs beside source changes.
9. Run focused tests, full Windows MSVC x64 + Ninja CTest, install, DLL closure, self-check and ZIP.
10. Manually test DJV, PNG, Shell previews, Explorer transfer, shortcuts, 3D models and >4 visible previews.

## Report

List exact source files, fully/partially implemented features, pinned dependencies/licenses, cache/settings migration, test results, full CI/package and manual checks. Separate implemented, partial, untested and documentation-only items. Do not mark complete because a UI control exists.

## Image sequence video export — mandatory task

Read docs/IMAGE_SEQUENCE_TO_VIDEO_SPEC.md. Implement the right-click Render Image Sequence to Video workflow with sequence review, Simplified Preset and Manual dialogues, Auto-size and Ignore source-size differences, actual FFmpeg capability discovery, background loader/progress/cancel, output validation and atomic finalization. Audit current FFmpeg vcpkg features; do not assume encoders are available. Keep the native app strict C17/Win32 and never block the UI thread.
