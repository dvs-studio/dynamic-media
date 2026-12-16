# Dynamic Media — Standalone 3D Animation Viewer

## Purpose
`resources/viewer/index.html` is the optional offline full-preview lightbox. Its renderer and supported model loaders are embedded into the single HTML file. It is separate from gallery thumbnails and the native C17 Bone Presenter.

## Use
Open this file directly in Edge, or use Dynamic Media's Full Preview command for FBX/BVH. Click **Open Model…** or drag a file into the viewport. For glTF with external .bin resources, choose the main glTF and companion files together.

## Formats
| Format | View | Animation |
|---|---|---|
| FBX | 3D mesh scene | Embedded rig and animation clips |
| BVH | Bones-only hierarchy | BVH motion clip |
| GLB | glTF 2.0 binary model | Embedded skins and clips |
| glTF | glTF 2.0 model | Skins/clips; select external resources with the main file |

Bundled BVHLoader supports single-root skeletons. Required Draco/Meshopt compressed glTF is not decoded.

## Controls
- Left-drag orbit; right-drag pan; wheel zoom. Touch orbit and two-finger pan/zoom.
- Reset View fits current mesh/bone bounds.
- Skeleton overlay, Wireframe, Grid/Axes.
- Clip selector, Play/Pause, Loop, speed and timeline scrub. Playback starts paused.

## Offline and material behavior
The HTML bundles MIT-licensed Three.js r128 with FBXLoader, BVHLoader, GLTFLoader, OrbitControls, NURBSUtils and NURBSCurve. No CDN, server, npm install or additional script file is used.

External image textures are replaced by a neutral swatch. This is a geometry/rig/animation inspection viewer, not a PBR/material viewer.

## Verification
Windows CI checks that the installed HTML exists, is a complete bundle, contains the required loaders, has no CDN imports and its inline JavaScript passes Node syntax validation. Manually test representative model exporter variants and Edge/WebGL interaction.

## 2026-12-16 — Replay runtime integration and explicit camera controls

The standalone presenter now bundles the matching Three.js r149 runtime and offline loader modules reused from the Replay universal media player project. Supported formats are FBX, BVH, GLB/glTF 2.0, OBJ/MTL, STL, PLY, 3DS and LightWave LWO. Draco decoder assets are embedded for compressed glTF. The HTML has no runtime CDN dependency. Select companion files together when opening a model with external resources; the native Edge launch enables local-file access for adjacent resources.

Imported materials and available local image textures are no longer replaced globally by a neutral texture. This remains a geometry / material / rig inspection viewer, not a complete PBR authoring environment.

Normal clip selection, playback and timeline scrubbing do not reposition the camera. Two camera actions are explicit and user-triggered:

- **Turntable** rotates the camera around the current target.
- **Action Framing** samples the selected clip at 48 points, calculates animated bounds, then smoothly tracks the clip with a camera distance intended to keep those sampled bounds in view. This analysis only runs when requested. Manual pointer interaction exits the active camera mode.

Changing clips clears the preceding action-framing sample set. Reset View restores the ordinary initial model fit. The inspector scrollbar has a custom theme.

The HTML remains a standalone preview tool launched by the native application. The manual Animated Preview / XCache bake dialogue, persistent animated frame-cache format, transactional cache replacement, and directory-wide bake queue are not implemented by this presenter update; they remain separate follow-on work. Action Framing is the camera-analysis primitive intended for that future bake pipeline, not an export or cache operation.
