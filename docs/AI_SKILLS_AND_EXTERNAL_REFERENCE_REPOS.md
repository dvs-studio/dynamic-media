
# DM-DESKTOP — AI Skills and External Reference Repositories

Use these references as learning material, not a command to copy entire projects into Dynamic Media. Clone only needed repositories to a temporary folder; inspect licenses and pin commits before adopting.

## Useful repositories

| Repository | Purpose |
|---|---|
| https://github.com/microsoft/Windows-classic-samples | Microsoft Win32 desktop, Shell, COM and OLE examples |
| https://github.com/ufbx/ufbx | C-compatible FBX loader; also OBJ |
| https://github.com/jkuhlmann/cgltf | Compact C99 glTF parser |
| https://github.com/KhronosGroup/glTF-Validator | Khronos glTF/GLB validator and diagnostics |
| https://github.com/KhronosGroup/glTF-Sample-Assets | Curated glTF assets; respect asset-level credits/licenses |
| https://github.com/assimp/assimp | Broad 3D format study; C++ implementation, optional only |
| https://github.com/github/awesome-copilot | Community AI agents, skills and instruction patterns |
| https://github.com/anthropics/skills | Agent Skill examples and skill-creator workflow |
| https://docs.blender.org/manual/en/latest/advanced/command_line/render.html | Optional Blender background-render CLI |

## AI skills to inspect

**GitHub Awesome Copilot:** clone https://github.com/github/awesome-copilot. Inspect skills/agents/instructions for C, Win32, Shell/COM/OLE, codecs, testing and review. Community contributions must be audited; AGENTS.md remains authoritative.

**Anthropic Skills:** clone https://github.com/anthropics/skills. Read skills/skill-creator/SKILL.md to learn skill creation, testing and refinement. Skills are agent guidance, not runtime code or permissions.

**OpenAI skills:** https://github.com/openai/skills is marked deprecated by its current README. Do not treat it as authoritative current Codex skill distribution; use the platform's current documented skill mechanism.

## Suggested project skills

Use the agent platform's supported location (check discovery rules; .github/skills may suit GitHub-oriented agents).

| Skill | Scope |
|---|---|
| win32-shell-thumbnails | IShellItemImageFactory, SHGetFileInfo, system image lists, IThumbnailProvider, COM |
| ole-file-transfer | IDataObject, IDropTarget, IDropSource, CF_HDROP, copy/move effects |
| png-alpha-pipeline | libpng BGRA, alpha filtering, premultiplication, GDI compositing |
| 3d-model-thumbnailing | cgltf, ufbx, OBJ/MTL, transforms, renderer and xpng cache |
| media-cache-scheduler | Folder-wide baking, HOT/WARM/COLD, fair workers |
| win32-c17-review | ISO C17, Win32 messages, COM/GDI/FFmpeg lifetime review |

Every SKILL.md defines activation triggers, files to read, workflow, APIs, safety boundaries, permitted edits and acceptance tests. AGENTS.md outranks third-party skills.

## Temporary clone commands

~~~powershell
$root = Join-Path $env:TEMP "dm-desktop-reference"
New-Item -ItemType Directory -Force -Path $root | Out-Null
Set-Location $root

git clone --depth 1 https://github.com/microsoft/Windows-classic-samples.git
git clone --depth 1 https://github.com/ufbx/ufbx.git
git clone --depth 1 https://github.com/jkuhlmann/cgltf.git
git clone --depth 1 https://github.com/KhronosGroup/glTF-Validator.git
git clone --depth 1 https://github.com/KhronosGroup/glTF-Sample-Assets.git
git clone --depth 1 https://github.com/assimp/assimp.git
git clone --depth 1 https://github.com/github/awesome-copilot.git
git clone --depth 1 https://github.com/anthropics/skills.git
~~~

Clone only sources needed in the current phase. Record exact SHA. Never package reference clones or download dependencies, skills, plugins or models at runtime.

## Dependency choice and governance

Prefer cgltf for GLB/glTF and ufbx for FBX/OBJ; both fit the C-compatible architecture. Assimp is broad but implemented in C++; do not enable CXX at top level. Blender is optional user-configured fallback, never required for startup/CI.

Before adoption: verify upstream, read license/NOTICE and asset licenses, pin SHA, inspect Windows support, tests/fuzzing and malformed-input handling, isolate under third_party or pinned vcpkg, preserve notices, document versions/licenses/DLLs in docs/DEPENDENCIES.md and add licensed fixtures. Never remove copyright or download dependencies at runtime.

Evaluate each AI skill with source explanation, architecture-preserving plan and seeded regression review. Score API accuracy, safety, license awareness, testability and docs-versus-code distinction.
