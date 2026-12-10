## Implementation update — 2026-12-10

The native media-open and geometry-thumbnail work now includes these implemented paths:

- Double-click/Enter use Windows default file associations. Space sends the selected file path to QuickLook/Bridge for any non-folder file.
- The gallery right-click menu is composed with the Windows Shell `IContextMenu`, preserving native shell actions while adding Dynamic Media-specific actions.
- Existing GLB/glTF, FBX and OBJ parsers already extract mesh triangles without requiring texture decoding. Missing material/image data therefore does not block the geometry thumbnail.
- Binary STL, ASCII STL and ASCII PLY now feed the same deterministic geometry rasterizer using neutral studio material values. Binary PLY, COLLADA, 3DS and other formats remain outside the direct parser until implemented.
- Geometry regression fixtures are included in `test_model_geometry`.

QuickLook is an external application handoff, not an internal universal decoder. The app now sends a generic full path; actual format support depends on the QuickLook/Bridge plugins installed on Windows.



# DM-DESKTOP — Final Media Compatibility and Preview Completion Specification

**Target:** Windows x64 native C17/Win32. **Status:** source-audited requirements only; no source implementation is claimed.

## 1. Source-audited findings

| Area | Current source fact | Required result |
|---|---|---|
| DJV | trigger_djv_selected resolves selected path, but image-sequence detection can replace it with a generated pattern | Open With always sends the exact selected image; sequence opening is a distinct action |
| PNG | libpng emits BGRA; area/bilinear resamplers already use alpha-weighted/premultiplied intermediates | Fix the display stage; do not blindly replace the resampler |
| GDI draw | blit_bgra_fit uses StretchDIBits with BI_RGB/SRCCOPY | This is not source-alpha compositing and can expose transparent pixels' hidden RGB/matte |
| Other files | folder enumeration skips DM_MEDIA_UNKNOWN | Add opt-in Show other files and explicit OTHER classification |
| 3D | DmMediaKind has no model type; decoder rejects unknown types | Add actual parser and thumbnail renderer for supported formats |
| Inbound OLE | CF_HDROP is parsed into bookmark/navigation/open-select actions; fixed item cap; mixed parents rejected; unsupported items skipped | Real copy/move into explicit destination, progress and cancellation |
| OLE effects | IDropTarget advertises DROPEFFECT_LINK without creating a link | Advertise only the operation actually performed |
| Outbound OLE | IDataObject exposes CF_HDROP; SetData is E_NOTIMPL; DoDragDrop offers COPY only | Correct effect negotiation and result reporting |
| Keyboard | Alt+Left/Right/Up exists; Shift navigation absent | Add Shift+Left/Right/Up before plain arrow selection |
| Preview | Existing focus spec requires visible HOT plus one WARM row | No fixed active-card count and no permanently frozen visible card due to queue pressure |

## 2. DJV Open With exact selected image

Make “Open selected image with DJV” pass the exact active/selected image path to the configured djv.exe:
- Resolve current selected item; never silently choose the first file.
- Reject folders, audio and non-images with a clear status.
- Canonicalize path, preserve Unicode/long paths, spaces, brackets and apostrophes.
- Preserve CreateProcessW, safe quoting, configured path priority, auto-detection fallback and handle cleanup.
- Share one selected-item resolver across toolbar, Inspector and right-click menu.

Keep “Open image sequence with DJV” separate. It may pass the detected pattern only after explicit action/confirmation. Sequence FPS is not encoded by filename; expose an FPS setting or label any assumption. Never let sequence detection override ordinary single-image Open With.

## 3. Transparent PNG — root cause and repair contract

The decoder emits BGRA and supports tRNS/palette/grayscale-alpha transformations. Current resamplers already weight colour by alpha and unpremultiply correctly. However, blit_bgra_fit sends the pixels through StretchDIBits with BI_RGB/SRCCOPY. This copies 32-bit values but does not blend source alpha over the gallery surface. This is a source-grounded reason transparent PNGs can have dirty/blurry/fringed results even after resampler improvements.

Pixel contract:
- Decoded/cache BGRA is straight alpha unless explicitly typed otherwise.
- Filtering may use premultiplied intermediates.
- AlphaBlend with AC_SRC_ALPHA requires premultiplied input.
- Opaque StretchDIBits requires a pre-composited opaque buffer.

Preferred fix:
1. Identify actual backdrop (theme surface, selected surface or checkerboard).
2. Resize using alpha-aware filter.
3. Source-over composite: output = source_colour * source_alpha + backdrop_colour * (1 - source_alpha).
4. Set output alpha to 255, then StretchDIBits/BitBlt.
5. Reuse bounded scratch buffers; never allocate a new full buffer on every card paint if avoidable.
6. Apply to gallery, Inspector, high-resolution stills, Shell images and custom 3D thumbnails.

Alternative: correctly premultiply then use AlphaBlend. Do not send straight-alpha data to AlphaBlend.

Add deterministic fixtures: opaque RGB, RGBA, palette+tRNS, grayscale-alpha, fully transparent, low-alpha edge pixels, and fully transparent pixels with hidden RGB magenta/green/blue/black/white. Render against dark, light and checkerboard backdrops at native/downscaled/upscaled/DPI sizes. Compare to reference compositor. No fringe, blur, channel swap, upside-down rows or lost alpha. If output changes, bump only the still-render cache version and regenerate stale PNGs incrementally.

## 4. Show other files with Windows Shell

Add Settings:
- Show other files (default Off).
- Use Shell thumbnails for other files (default On when feature enabled).
- All files or Other files filter.
- Continue hiding Dynamic Media .Xcache/transient files.
- Add distinct OTHER display kind; do not overload DM_MEDIA_UNKNOWN if it is the All filter sentinel.

For OTHER files:
1. SHCreateItemFromParsingName.
2. IShellItemImageFactory::GetImage with SIIGBF_THUMBNAILONLY.
3. If unavailable, request SIIGBF_ICONONLY.
4. Shell icon fallback through SHGetFileInfoW or system image lists; evaluate SHIL_JUMBO for large icons.
5. Generic application icon only if Shell lookup fails.

Run Shell extraction off UI thread on COM-initialized workers. Third-party providers may be slow. Copy HBITMAP to app-owned memory, release HBITMAP/COM resources, post generation-tagged results and reject stale folder/item requests. Cache canonical path, size, high-resolution mtime, target dimensions/DPI, Shell source and file association identity where available. Label SHELL_THUMBNAIL separately from SHELL_ICON. Never auto-open unknown files on hover/selection.

## 5. 3D model thumbnail system

Initial support target: GLB/glTF 2.0, FBX binary/ASCII where tests pass, OBJ+MTL. Add STL/PLY only after parser fixture support. Never advertise an extension merely because a library lists it.

Recommended C-compatible parser candidates:
- cgltf: https://github.com/jkuhlmann/cgltf — small C99-style glTF parser.
- ufbx: https://github.com/ufbx/ufbx — C99/C++11 FBX loader; also OBJ support, upstream tests/fuzzing and malformed-input handling.
- Assimp: https://github.com/assimp/assimp — broad formats but implementation is C++; optional isolated/prebuilt dependency only. Do not enable CXX at top level.

Validation references:
- https://github.com/KhronosGroup/glTF-Validator
- https://github.com/KhronosGroup/glTF-Sample-Assets
Respect licenses and asset-specific attribution. Pin exact dependency commits.

Convert parser output to app-owned scene graph: nodes/transforms, meshes/positions/normals/indices, optional UV/tangents, materials/base colour/opacity/textures, bounds and import warnings. Render deterministic three-quarter thumbnails using bounded CPU rasterization and neutral studio lighting. Handle multi-mesh/degenerate bounds. Cap vertices, indices, recursion, bytes, allocations and elapsed time. Resolve external resources only beneath model folder after canonical containment checks; no implicit network. Run on workers.

Optional Blender fallback: user-configured, off by default, background CLI with safe args, unique temp output, strict timeout/resource budget. Never required for startup or CI; never launch on UI thread. Documentation: https://docs.blender.org/manual/en/latest/advanced/command_line/render.html

### .xpng cache

Define .xpng as a standard PNG datastream with usual PNG signature but custom cache extension; it is not a new image codec. Store under .Xcache/model-thumbs/<cache-key>.xpng. SQLite metadata stores model identity/path/size/mtime/fingerprint, parser/renderer versions, dimensions, alpha semantics, schema and user-override flag. Write temp, close, decode/probe, atomically rename. Never write beside or alter original model. UI theme/audio/toolbar changes should not invalidate model render unless baked appearance deliberately includes them.

### Per-model custom PNG

Right-click commands: “Set Custom Thumbnail…” and “Reset to Generated Thumbnail”. Copy chosen PNG into cache; never change original image/model. Store override per exact model identity, preserve alpha and validate dimensions/bytes. Cache cleanup must not delete user overrides. If model changes, mark stale but do not erase the user's choice.

## 6. Windows Explorer model thumbnails are separate

In-app preview is not Explorer integration. First diagnose current third-party handlers: Explorer thumbnail settings; extension-handler/CLSID registration; COM server path/architecture/interfaces; competing providers. Back up registry values. Never replace providers or global associations without explicit user consent.

Optional Dynamic Media provider: separate x64 COM DLL implementing IThumbnailProvider + IInitializeWithStream, proper class factory/lifetime, validated cached-PNG read, bounded work and HBITMAP output. Explicit opt-in, reversible per-user registration, preserve existing provider. Verify with fresh Explorer process after cache refresh. Do not block in-app thumbnails on this project.

## 7. Real two-way drag-and-drop transfer

Current inbound CF_HDROP flow mainly navigates/selects/bookmarks, rejects mixed-parent lists, skips unsupported types and has a fixed item limit. It advertises LINK without making links. Current outbound IDataObject exposes CF_HDROP and COPY only; SetData is E_NOTIMPL.

Target zones:
- Blank gallery in folder: current folder destination.
- Folder card/tree folder: that folder destination.
- Bookmarks: preserve bookmark workflow.
- Separate Open/Navigate gesture: navigation, not copy.
- Inspector on folder: that folder destination.

Default Copy. Move only explicitly requested and allowed by source. LINK only if a real link is created. Advertise correct OLE effects through DragEnter/Over/Drop; support preferred/performed drop effect Shell formats where appropriate. Support mixed parents, multiple files and folders. Remove silent truncation with dynamically sized bounded lists and clear failure if safety limit is exceeded.

Use IFileOperation or carefully tested CopyFileExW/move worker:
- Progress and cancellation.
- Rename/Skip/Replace-with-confirmation/Cancel conflict choices.
- Unicode/long paths, nested folders, reparse-point loop protection.
- Partial destination cleanup only; never delete source during Copy.
- Cross-volume Move verifies destination completion before source removal.
- Do not silently copy .Xcache internals.
- Per-item results and errors; no long I/O on UI thread.

Outbound must only offer effects that can actually be completed. Correct IDataObject refcounts, HGLOBAL/STGMEDIUM ownership, SetData, EnumFormatEtc and cancellation. Virtual file formats (FileGroupDescriptorW/FileContents TYMED_ISTREAM) are optional later phase.

## 8. Shift navigation

- Shift+Left: Back.
- Shift+Right: Forward.
- Shift+Up: Parent folder.
- Preserve Alt+Left/Right/Up.
Inspect Shift before plain arrow selection. Intercept only when main workspace has focus; do not take keys from search/address edits or dialogs. Return after navigation so gallery selection does not also move.

## 9. No active-card ceiling / prevent frozen visible previews

Keep existing HOT/WARM requirement:
- HOT = every eligible animated card intersecting viewport.
- WARM = one complete row below viewport, actively animating/preparing at lower priority.
- COLD = farther rows; pause/release transient frames.
- No four/six/other fixed active-card ceiling.
- Shared worker pool remains bounded; one thread per card prohibited.
- Use fair workers, small streaming frame rings and compressed cache, not full five-second raw frames for every card.
- Full queue means deferred, not permanent failed/frozen. Queue all HOT/WARM demand.
- Degrade WARM FPS/resolution first, then gradually adjust HOT. Never silently drop visible cards.
- Recover after temporary stalls; only true decode/cache failure is permanent.
- Recompute after scroll, resize/DPI, tile/pane changes, filter/sort/search, folder switch and activation.

Expose HOT/WARM/COLD counts, active/queued workers, frame queue depth, memory, effective FPS, misses, cache hits and actual decode failures.

## 10. Settings, security and Definition of Done

Suggested keys:
- navigation.show_other_files (false)
- shell.use_thumbnails_for_other_files (true when enabled)
- models.generate_thumbnails
- models.preview_size_px (suggest 256)
- models.blender_fallback_enabled (false)
- models.blender_exe_path
- shell.register_3d_thumbnail_provider (false, explicit opt-in)

Update defaults.ini, INI/SQLite load/save, validation, resets and tests. Per-model overrides are cache metadata. Pin dependency versions/licenses; no runtime downloads. Validate model/file paths and all sizes/counts. No network model resources. Shell/COM/model/file work off UI with generation tokens. Audit GDI/COM/HGLOBAL/STGMEDIUM/FFmpeg/heap/process lifetimes. Never overwrite silently.

Done means: exact DJV target; PNG output matches reference compositor; unknown file Shell fallback async; real supported 3D formats create valid .xpng; per-model override/reset works; Explorer provider only claimed after fresh-process verification; drag tests prove copy/move effects; keyboard shortcuts work; 1/4/5/8/12/20 HOT/WARM previews all advance with no fixed cap; focused tests, full Windows CI/package and manual checks recorded separately.

## Image sequence video export

See IMAGE_SEQUENCE_TO_VIDEO_SPEC.md for the detailed sequence-to-video workflow and tests. The right-click command is distinct from DJV sequence opening. Use FFmpeg runtime capability checks, safe input manifests, explicit sizing policy, preset/manual dialogs, background progress/cancel and validated atomic output. No UI-thread encoding.
