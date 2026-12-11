# AI Studio Handoff — Native Window Theme, Reliable 3D Mesh Preview & Settings Repaint

> **Combined execution order:** The authoritative combined work-package order, repository boundary and final release gates are in [`AI_STUDIO_FINAL_EXECUTION_PLAN.md`](AI_STUDIO_FINAL_EXECUTION_PLAN.md). Use this document for the detailed technical decisions within its relevant work packages.


**Date:** 2026-12-11  
**Repository:** `dvs-studio/dynamic-media`  
**Target:** Native Windows x64, strict C17 / Win32  
**Ownership:** AI Studio implementation handoff. This document records source-audited findings and a proposed coding sequence; it does not claim the fixes below are implemented.

## User outcome and scope

The user wants three things:

1. Every Dynamic Media window should visually follow the selected app theme, including the Windows title bar/caption and border where Windows permits it. The caption should use the same theme colour, not merely Windows' generic dark mode.
2. 3D files should display a useful thumbnail consistently so the user can identify and rename the file immediately. Full PBR/material/texture rendering is not required. If appearance data cannot be loaded, show the mesh geometry in a neutral studio style. If a complete mesh decode is impossible, show the best available shape representation (wireframe/edges/points/bounds) rather than an empty preview.
3. The Settings dialogue must repaint changed text/font colours automatically. The user must not need to scroll, hover, click, resize or otherwise provoke a repaint.

Do not change FTP scope. FTP remains AI Studio's separately assigned integration.

---

## 1. Native window theme matching

### Source audit

- `native/src/dm_theme.c` resolves theme palettes and currently calls `DwmSetWindowAttribute` for immersive dark mode (attribute 20) and the system backdrop type (attribute 38).
- The resolved palette already exposes `window_bg`, `surface_1/2/3`, `border`, `text_primary`, `accent` and dark/light state.
- `dm_theme_apply_window_material()` does not currently set DWM caption, caption-text or border colour attributes.
- The main window's theme refresh applies DWM material to the main HWND. The Settings and toolbar-customizer windows are separate top-level HWNDs and need the same treatment, not just themed client-area brushes.
- DWM caption colour and client-area material are separate concepts. A Mica/Acrylic backdrop is intentionally blended/translucent, so it cannot guarantee a pixel-identical client surface. The title bar can still use the palette's exact solid caption token.

### Recommended implementation

**Windows 11 (Build 22000+):** extend the dynamically resolved DWM API path and apply these documented attributes to every Dynamic Media top-level window:

- `DWMWA_BORDER_COLOR = 34`: `COLORREF` derived from `palette.border`.
- `DWMWA_CAPTION_COLOR = 35`: `COLORREF` derived from `palette.window_bg` (or a dedicated caption token if the design later adds one).
- `DWMWA_TEXT_COLOR = 36`: `COLORREF` derived from `palette.text_primary`.
- `DWMWA_USE_IMMERSIVE_DARK_MODE = 20`: continue setting from `palette.is_dark`.
- Keep `DWMWA_SYSTEMBACKDROP_TYPE = 38` handling independent.

Use `dm_rgb_to_colorref()` / `dm_rgb_to_colorref`-equivalent conversion consistently: palette values are `0x00RRGGBB`, DWM expects Win32 `COLORREF` (`0x00BBGGRR`). Check HRESULTs and fall back cleanly. DWM documents caption, border and caption-text colours as supported from Windows 11 Build 22000. Border colour should be reapplied when the window activation state changes; use a slightly adjusted inactive border only if the design explicitly defines one.

**Windows 10:** arbitrary per-window DWM caption colours are not available through these Windows 11 attributes. Dark-mode frame hinting is not the same as arbitrary theme matching. If exact title-bar matching is required on Windows 10, evaluate a custom non-client/title-bar implementation using `WM_NCCALCSIZE`, `WM_NCPAINT`, `WM_NCACTIVATE`, `WM_NCHITTEST` and `WM_GETMINMAXINFO`, or provide a clearly documented native-frame fallback. A custom frame must preserve resize borders, caption buttons, system menu/Alt+Space, keyboard navigation, accessibility, Snap Layout hover affordance, DPI changes and maximized-window work-area behaviour. Do not implement a custom frame casually.

### Windows shell integration options and recommended decision

The requested scope is per-application window chrome, not changing Windows' global accent colour or taskbar/system theme.

| Option | Windows support | Result | Recommendation |
|---|---|---|---|
| A. Native DWM caption attributes | Windows 11 Build 22000+ | OS-drawn title bar, caption text and border use the selected app palette | **Preferred**: exact solid colour match while preserving native caption buttons, resize, Snap Layout and accessibility |
| B. Custom non-client frame | Windows 10 and 11 | App draws its own caption/title area and border using the same palette tokens | Use only if exact matching is mandatory on Windows 10; high maintenance and accessibility/input risk |
| C. Native frame fallback | All supported Windows versions | Keep OS caption colours; apply dark-mode hint where supported and retain themed client area | Safe fallback if custom frame is not approved; explicitly document that Windows 10 cannot exactly match arbitrary app colours |

**Option A implementation details**

- Resolve DwmSetWindowAttribute dynamically as the existing code does; do not hard-fail startup if an attribute is unavailable.
- Use DWMWA_BORDER_COLOR (34), DWMWA_CAPTION_COLOR (35), and DWMWA_TEXT_COLOR (36) on Windows 11 Build 22000+. Values are COLORREFs; convert palette 0xRRGGBB to Win32 COLORREF ordering with RGB(r,g,b). Do not pass the packed palette integer unchanged.
- Bind caption to palette.window_bg (or a dedicated caption_bg token if introduced), border to palette.border, and caption text to palette.text_primary. Use a titlebar-specific contrast colour if its contrast calculation differs from body text.
- Keep DWMWA_USE_IMMERSIVE_DARK_MODE (20) and DWMWA_SYSTEMBACKDROP_TYPE (38) independent. Dark mode is a frame rendering hint, not a replacement for explicit caption/border/text colours.
- Apply after each top-level HWND is created and after every theme/palette change. Cover the main frame, Settings, toolbar customizer, top-level dialogs and future owned windows through a shared registration/apply helper.
- Reapply border state on WM_ACTIVATE/activation changes because DWM documents that the app is responsible for updating border colour when window state changes. Keep the same palette colour unless a deliberate inactive-state token is defined.
- Check every HRESULT. On unsupported OS/build or failed attributes, retain the native frame and themed client UI; log a bounded diagnostic and continue.

**Option B implementation details**

Use the documented Win32 custom-frame approach, not undocumented titlebar hacks. Prototype and test WM_NCCALCSIZE, WM_NCPAINT/client painting, WM_NCACTIVATE, WM_NCHITTEST, WM_GETMINMAXINFO, system-menu handling and DPI transitions. Preserve caption-button semantics, Alt+Space, keyboard access, accessibility/UI Automation, resize hit targets, Windows 11 Snap Layout hover affordance, maximized work-area bounds and multi-monitor DPI. If any regress, use Option C rather than shipping a partially working frame.

**Explicit exclusions**

- Do not write Windows personalization registry keys or change global accent/system colours.
- Do not assume Mica/Acrylic transparency can be pixel-identical to a solid theme swatch. The caption token can match exactly; backdrop materials remain independently composited.
- Do not claim exact Windows 10 titlebar matching under Option C.
### Scope and acceptance

- Theme change updates main window, Settings, toolbar customizer and every other Dynamic Media-owned top-level window.
- Active/inactive state and caption text maintain readable contrast.
- Windows 11: verify exact caption/border/text colours for all five presets and Custom palette.
- Windows 10: verify the documented fallback; do not claim arbitrary exact caption colour unless custom non-client painting is actually implemented.
- Do not modify Windows' global accent/system colour settings. The request is for Dynamic Media windows, not the user's entire Windows desktop.
- Verify Solid, Mica, Acrylic and Tinted modes independently; transparent material appearance must not be described as exact solid colour matching.

Reference: Microsoft DWM attributes: https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute

---

## 2. Reliable geometry-first 3D thumbnail pipeline

### Source-audited current implementation

Primary files:

- `native/src/dm_model_thumb.c`
- `native/include/dm_model_thumb.h`
- `native/src/dm_main.c` (model thumbnail scheduling and gallery display)
- `native/src/dm_db.c` / `native/include/dm_db.h` (thumbnail cache metadata)
- `tests/test_decoder_smoke.c` and model geometry fixtures in `tests/`

Current parser dispatch in `dm_model_parse_and_render()`:

| Format | Current path | Source limitation to investigate |
|---|---|---|
| GLB / glTF | `cgltf` then CPU triangle rasterizer | Only `cgltf_primitive_type_triangles` is accepted. It reads POSITION and optional indices, then applies node world transform. It does not currently convert TRIANGLE_STRIP or TRIANGLE_FAN. |
| FBX / OBJ | `ufbx` then CPU triangle rasterizer | External files are disabled in current options; this is acceptable for geometry-only preview, but import failures and scene/mesh edge cases need diagnostics and fixtures. |
| STL | Built-in binary/ASCII parser | Geometry only; verify malformed, large and unusual binary headers. |
| PLY | Built-in ASCII parser | Binary PLY is not supported by the current dispatch. |
| Other formats | No direct parser | Unsupported extensions return false unless the optional Blender fallback handles that extension. |

Important existing limits:

- Model source file limit: 128 MiB.
- Vertex limit: 600,000.
- Triangle limit: 800,000.
- Node-depth limit: 64.
- Thumbnail output is clamped to 128–1024 px.
- The geometry renderer is deliberately material-light: it uses a neutral base colour and simple lighting. It does not need texture images to render the mesh.
- The optional Blender fallback is off unless configured, has a 15-second process wait, and currently handles GLB/glTF, FBX and OBJ import commands. It is not a universal parser and should remain an optional fallback, not a mandatory dependency.
- Successful thumbnails are cached as PNG datastreams with `.xpng` extension. Cache freshness includes model metadata and parser/renderer version. Failed parses are not currently represented by a durable negative cache record.

### Thumbnail baking is the normal workflow; mesh fallback is the safety net

Do not turn the gallery into an on-demand 3D viewer for this task. The expected workflow is background thumbnail baking during folder preparation, with bounded parallel jobs so many model files can be processed without blocking navigation or starving still/video previews. Persist each completed preview in `.Xcache/model-thumbs` (`.xpng`) and display the cached image immediately on later visits. Selection and rename must remain usable while baking is pending.

Important source-truth distinction: the current native `dm_model_parse_and_render()` is already a geometry-only CPU thumbnail baker; it does not currently produce a fully textured/PBR render. The optional configured Blender process is the only current route that may produce a richer scene render for its supported import formats, and it is disabled unless explicitly configured. AI Studio must not describe the native path as a full appearance renderer.

Recommended bake/fallback order:
1. If a configured full-scene renderer is available and succeeds within its budget, use its rendered thumbnail.
2. Otherwise, or if that stage fails, use the native geometry thumbnail baker with a neutral studio material. Missing texture files, material maps, UVs, tangents or PBR appearance must not block this stage.
3. Extend native topology handling so glTF triangle strips/fans become triangles; if only lines/points are present, bake a wire/point thumbnail.
4. If triangles cannot be built but positions are readable, bake edges/point cloud/bounds. If positions cannot be decoded, show a clear format icon and failure reason.
5. Cache the successful quality tier and parser/renderer version. Do not cache a failed decode as a valid preview; preserve user-supplied thumbnail overrides.

Run the bake queue concurrently with a bounded worker pool (not one thread per model). Give interactive visible previews and navigation higher priority; pause/defer lower-priority bake work under memory pressure. Use per-file result states (queued, parsing, rendered, fallback-rendered, failed), cancellation/generation tokens on folder changes, atomic cache writes and progress counters. A failed rich render must not suppress the geometry fallback.

### Current direct native thumbnail format coverage

| Extension | Direct parser | Current detail / limitation |
|---|---|---|
| `.glb` | Yes (`cgltf`) | Binary glTF; triangle primitives only at present; extension/compression limitations below. |
| `.gltf` | Yes (`cgltf`) | JSON glTF; external buffer URIs are constrained by path-safety checks; triangle primitives only at present. |
| `.fbx` | Yes (`ufbx`) | Geometry triangles; external file reads are disabled in current parser options. |
| `.obj` | Yes (`ufbx`) | Geometry triangles; external file reads are disabled in current parser options. |
| `.stl` | Yes (built-in) | Both binary and ASCII. |
| `.ply` | Partial (built-in) | ASCII only; binary PLY is not currently supported. |
| `.dae`, `.3ds`, `.3mf`, `.usd/.usdz`, `.blend`, etc. | No direct parser | Not supported by the native dispatch today. Optional Blender fallback does not cover all of these. |

Optional configured Blender fallback currently attempts `.glb`, `.gltf`, `.fbx` and `.obj` imports only. It runs as a background process with a 15-second wait. It is a secondary renderer, not proof that those formats or all their extensions will always import.

### Why valid-looking GLB files can fail

The current code is not a full glTF renderer. The Khronos glTF 2.0 specification permits primitive modes POINTS, LINES, LINE_LOOP, LINE_STRIP, TRIANGLES, TRIANGLE_STRIP and TRIANGLE_FAN. Current code skips every primitive except TRIANGLES. Therefore a valid model whose geometry uses strips/fans or non-triangle primitives may produce no triangles.

Compression is another likely cause:

- `KHR_draco_mesh_compression` stores compressed geometry that must be decompressed by a Draco decoder. A parser alone cannot reconstruct the positions/indices if the asset requires this extension and no uncompressed fallback is present.
- `EXT_meshopt_compression` compresses glTF buffer views; it likewise needs a meshopt decoder before accessors can be read.
- Some assets may use instancing, quantized attributes, sparse accessors, multiple scenes, unusual node transforms, or extension-specific geometry paths. These must be tested explicitly instead of being assumed to work because the file extension is `.glb`.
- A missing or unreadable texture image should **not** prevent geometry preview. Keep geometry buffers and image/material loading as separate stages. A missing external geometry buffer is different: there may be no positions available to draw.

### Required architecture: geometry must win over appearance

Refactor the thumbnail path into independent stages:

1. **Container/scene parse:** parse the model and record format, version, used/required extensions, scene roots, node count, primitive count, buffer count, and warnings.
2. **Geometry acquisition:** load positions and indices needed for a silhouette. Do not require images, texture decoders, UVs, tangents, PBR extensions, environment maps, animation or skin evaluation for a static file-identification thumbnail.
3. **Topology normalization:** convert TRIANGLES, TRIANGLE_STRIP and TRIANGLE_FAN into triangles. Handle non-indexed geometry. For LINES/LINE_STRIP/LINE_LOOP and POINTS, use a wire/point renderer if there are no triangles. Skip unsupported topology per primitive, not by failing the whole model.
4. **Scene traversal:** respect the selected/default scene and traverse its root nodes once. Apply each node's accumulated world transform. Avoid duplicate rendering of nodes referenced by multiple scenes. Handle multiple mesh instances. If the scene graph is invalid, report it and attempt a bounded safe fallback over reachable mesh nodes.
5. **Geometry-only rasterization:** use generated flat normals when normals are absent; use neutral matte studio material; compute robust bounds; normalize scale and centre; use a fixed three-quarter camera, simple key/fill/rim lighting and depth buffer. No texture reads are required.
6. **Fallback shape:** if triangles cannot be produced but positions are available, draw line edges, point cloud or a bounding-box silhouette. If no positions can be decoded, show a neutral format-specific file placeholder with a visible preview-failure reason rather than a blank tile. Never invent a mesh.
7. **Optional full appearance:** texture/material decoding may enrich the thumbnail later, but it must be a separate optional stage. If it fails, retain the already-created geometry thumbnail.
8. **Cache:** persist geometry fallback just like any other thumbnail; include parser version, geometry-renderer version, source identity and fallback quality level in cache metadata. Bump the relevant model-thumbnail version when behavior changes. Do not cache a failed result as a successful image.

### Parser and decoder options

**Preferred first option — keep strict C17 and extend current libraries:**

- Keep `cgltf` for glTF/GLB and add `cgltf_validate()` diagnostics after parsing.
- Add topology conversion for TRIANGLE_STRIP and TRIANGLE_FAN, plus line/point fallback.
- Inspect `extensionsUsed` and `extensionsRequired`. Detect Draco and meshopt explicitly and return structured unsupported-extension diagnostics instead of a generic blank result.
- Add a compatible meshopt decoder only if it can be integrated without violating the project's strict C17/no-C++ build contract. If the upstream decoder requires C++, isolate it behind an optional helper process or decline it with a clear diagnostic; do not silently enable CXX for the main app.
- Draco is a separate decoder dependency; because the common implementation is C++, do not pull it into the C17 core without an explicitly approved isolation plan.
- Keep `ufbx` for FBX and OBJ. It is a portable C99/C++11 single-source loader and is extensively tested/fuzzed upstream.
- Add binary PLY if real files in the user's corpus require it. Do not add formats just to inflate a support list.

**Second option — optional Blender headless fallback:**

- Keep the existing user-configured Blender executable path and opt-in switch.
- Expand its use only after confirming the installed Blender version supports the target importer/extension.
- Import in background mode, set an emission/flat neutral material or render an unlit silhouette, fit bounds automatically, render a small transparent/solid-background PNG, and exit.
- Add a strict timeout, unique per-job temporary directory, process cleanup, no UI-thread wait, no network access, and safe command construction. The current fixed temp filename based on thread ID and 15-second wait need review for collisions and slow complex scenes.
- Never require Blender to be installed for normal Dynamic Media use.

**Third option — broader format library:** Assimp offers wider format coverage but its core is C++; it conflicts with the current strict C17-only architecture unless isolated into a separate optional helper executable. Treat it as a decision, not an automatic dependency addition.

References:
- glTF 2.0 geometry/topology: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
- cgltf feature/extension list: https://github.com/jkuhlmann/cgltf
- Draco extension requirements: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_draco_mesh_compression
- meshopt extension: https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Vendor/EXT_meshopt_compression
- ufbx documentation: https://ufbx.github.io/

### Diagnostic instrumentation required before claiming broad support

For each failed file, record:

- file extension, size and format signature;
- parser stage reached;
- cgltf parse/validate/load-buffer result;
- `extensionsUsed` and `extensionsRequired`;
- scene/root/node/mesh/primitive counts;
- primitive mode, POSITION accessor count/type/component type/normalization;
- indices count and bounds;
- decoded vertex/triangle counts before and after limits;
- first structured error and fallback selected;
- elapsed parse/raster/cache time.

Do not log user file contents or dump arbitrary asset buffers. Keep logs bounded and path handling privacy-conscious.

### Regression corpus and acceptance

Build a checked-in small fixture set (with licenses/attribution recorded) covering:

- GLB with embedded binary buffer and no material;
- GLB with valid mesh but missing/broken texture image (must still show geometry);
- external-buffer glTF with safe relative `.bin`;
- multiple meshes and multiple node transforms;
- non-indexed geometry;
- TRIANGLES, TRIANGLE_STRIP and TRIANGLE_FAN;
- POINTS and LINES fallback;
- Draco-required model and meshopt-compressed model (either decode or report exact unsupported extension and show any uncompressed fallback);
- sparse/normalized/quantized accessors;
- empty scene, no mesh, malformed buffer, truncated file, unsafe URI, over-limit file and over-budget geometry;
- FBX binary/ASCII, OBJ with missing MTL, binary/ASCII STL, ASCII/binary PLY as supported.

Acceptance: every fixture either produces a valid nonblank geometry thumbnail or a clear, accurate unsupported/corrupt reason. A broken image texture never suppresses a valid mesh. Test thumbnail caching and invalidation. Verify that a model can be selected and renamed immediately even if full material preview is unavailable. No full PBR implementation is required.

---

## 3. Settings dialogue automatic repaint / text-colour defect

### Source-audited current behaviour

In `native/src/dm_dialogs.c`:

- Settings `WM_CREATE` installs timer ID `0xD350u` at 1500 ms.
- `WM_TIMER` refreshes the cache status label when Cache is active and the contrast status label when Appearance is active.
- The timer then calls `InvalidateRect(st->content_pane, ...)` and `UpdateWindow(st->content_pane)`.
- The timer does **not** explicitly invalidate and synchronously repaint the child controls whose text is drawn using `WM_CTLCOLORSTATIC` / `WM_CTLCOLOREDIT`.
- Theme resource refresh updates palette brushes and invalidates the content pane and top-level dialogue, but the timer path is weaker and does not force a child-control repaint.
- Static child text uses transparent background handling. A parent-pane invalidation alone is not a reliable guarantee that every child control will receive a new paint message immediately.

This is consistent with the reported symptom: the colour value is updated, but the visible text remains stale until scrolling or another action invalidates the actual child control.

### Required correction

Create one shared function, e.g. `settings_invalidate_and_paint_tree(st)`, and use it from:
- the Settings timer;
- `WM_DM_THEME_CHANGED` / `WM_THEMECHANGED` / `WM_SYSCOLORCHANGE`;
- preset/custom HEX/text-colour/icon-colour changes;
- Apply and Reset actions;
- any label update that changes foreground colour.

The helper should:

1. Invalidate the Settings parent and content pane.
2. Enumerate all descendants of the content pane (including nested labels, edit controls, owner-drawn buttons and combo/list controls) and invalidate each child.
3. Repaint the parent background first, then repaint the child tree. Use a carefully tested combination such as `RedrawWindow(... RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW)` on the relevant subtree; avoid relying on `UpdateWindow(content_pane)` alone.
4. Ensure `WM_CTLCOLORSTATIC`, `WM_CTLCOLOREDIT`, `WM_CTLCOLORLISTBOX` and owner-draw paths read the current `preview_palette`, not a stale copy.
5. Keep the 1500 ms timer for dynamic status refresh only if still needed. Do not poll/rebuild all controls every tick. Theme changes should repaint immediately from the event path; timer should only refresh changing status text and its affected controls.
6. Avoid recreating controls/fonts/brushes on every timer tick. Recreate GDI resources only when the palette/font generation actually changes, and delete old resources after controls no longer reference them.
7. Do not use `RDW_UPDATENOW` in a tight loop or for the entire main application. Restrict synchronous redraw to the Settings dialogue subtree and only on a real update.

Also inspect whether custom owner-draw controls cache foreground colours in state. If they do, update that cached state before invalidation.

### Acceptance tests

- Change text colour mode (Auto/Light/Dark/Custom) and custom HEX while Settings remains open. Every visible label updates without mouse movement, scrolling or resizing.
- Switch Settings categories repeatedly; no stale colour remains when returning to a page.
- Change theme preset and font settings; visible children update immediately.
- Verify Cache/Appearance dynamic labels still refresh every 1.5 seconds without rebuilding the app or losing unsaved draft values.
- Test at 100%, 125%, 150% and 200% display scaling, window resize, and both dark/light palettes.
- Check for flicker, CPU churn, GDI handle leaks and controls that repaint with old palette after Apply/Cancel.
- Add a Windows UI regression/manual checklist; CTest alone cannot prove repaint behaviour.

---

## 4. AI Studio programming workflow (execute in this order)

1. Read this handoff, `docs/GUI_RETOUCHING.md`, `docs/SETTINGS_MENU_SPEC.md`, `docs/MEDIA_COMPATIBILITY_DRAG_TRANSFER_AND_3D_THUMBNAILS.md`, and current source before editing.
2. Create a short source map of all top-level HWND creation sites and route them through one shared theme-apply helper. Implement Windows 11 caption/border/text colours first; document Windows 10 fallback.
3. Trace Settings child-control creation, parent procedures, `WM_CTLCOLOR*`, owner-draw, timer and theme-notification paths. Implement one descendant repaint helper and focused tests/checklist.
4. Add structured model diagnostics without changing the thumbnail cache format yet. Reproduce failures using a licensed minimal fixture corpus.
5. Fix glTF topology support and geometry-first parsing. Ensure material/image failures never abort geometry. Add points/lines/bounds fallback.
6. Add compression decoders only after extension telemetry proves which formats are actually failing. Preserve strict C17. Prefer optional isolated helpers over changing the main language/toolchain.
7. Review Blender fallback timeout/temp isolation and only extend supported importers when version compatibility is tested.
8. Bump model parser/renderer cache version when generated output semantics change. Preserve custom PNG overrides.
9. Add tests for all cases above; run pure C17 static/unit checks, then the full Windows x64 Actions workflow (MSVC compile, all CTest, install, self-check, package and artifact upload).
10. Manually verify on Windows 10 and Windows 11, including title-bar colours, all top-level dialogs, transparency modes, theme changes, font colour changes without interaction, and a corpus of real GLB/FBX/OBJ/STL/PLY files.
11. Update `README.md`, `docs/AI_CHANGELOG.md`, `docs/IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md` and this handoff with exact commit, CI run, test count, unsupported extensions and manual verification status. Do not mark a behaviour manually verified based only on CI.

## 5. Status boundary

**Implemented in existing source:** palette resolution, DWM dark-mode/backdrop support, a settings-local 1500 ms timer, geometry-only CPU thumbnail rendering for the currently dispatched formats, GLB/glTF via cgltf, FBX/OBJ via ufbx, STL and ASCII PLY, .xpng caching, optional Blender fallback.

**Not yet implemented by this handoff:** arbitrary Windows 11 caption/border/text palette binding, Windows 10 custom caption strategy, reliable all-child Settings repaint, robust glTF topology/compression coverage, geometry fallback for non-triangle primitives, and the expanded fixture/diagnostic suite.

Do not describe the three requested issues as fixed until source changes, Windows CI and manual desktop acceptance have all been recorded.
