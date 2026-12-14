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
