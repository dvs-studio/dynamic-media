# Dynamic Media — Narrow GitHub Actions Update Request

**Purpose:** Define the smallest additive CI/package changes needed to validate the desktop redesign. This is not permission to replace or restructure the existing workflow.

## 1. Preserve the current Windows workflow

Keep .github/workflows/windows-build.yml and its current:
- push, pull_request and workflow_dispatch triggers and branch filters.
- windows-latest runner and MSVC x64 environment initialization.
- CMake and Ninja configuration.
- Pinned vcpkg baseline, x64-windows triplet, binary cache and existing dependency strategy.
- Strict C17 configure and compile.
- Test, install, DLL/self-check, portable ZIP and artifact-upload stages.
- Artifact name Dynamic-Media-Windows-x64 and current retention policy.

Do not change compiler, generator, triggers, runner, action versions, cache semantics or artifact naming. Do not rewrite the whole workflow.

## 2. Add test coverage through existing CTest

The workflow already has a CTest step that runs all registered tests with output on failure. Keep it. Add the new C17 unit/integration test executables and add_test registrations in CMakeLists.txt. The existing workflow step will then pick them up without a separate test workflow.

Add tests for:
- APNG versus still-PNG identification and frame order/composition/timing.
- FFmpeg candidate-extension discovery and actual video-stream probing.
- First-five-second playback boundary, timestamp scheduling, silent/no-audio behavior and stale preview request rejection.
- Folder history, parent/ancestor paths, folder-versus-media classification, sorting and address-path normalization.
- QuickLook command-line quoting for full paths containing spaces and Unicode. Test argument construction without requiring QuickLook to be installed on CI.
- Settings fallback/default loading, SQLite persistence, malformed value handling and reset isolation.
- Toolbar stable IDs, order/visibility/separator validation, overflow calculation and DPI-aware layout logic.
- Existing .xcache, bookmarks, still PNG, GIF and WebP behavior.

Prefer pure C17 logic tests for scheduler, paths, quoting and layout so tests do not require an interactive Windows desktop. Use WIN32-conditional tests only where required.

## 3. Include the handoff documents in the portable install

Update the CMake install file list to include the following documents in package/docs:
- docs/DESKTOP_REDESIGN_IMPLEMENTATION.md
- docs/SETTINGS_MENU_SPEC.md
- docs/WORKFLOW_UPDATE_REQUEST.md
- docs/GUI_RETOUCHING.md
- docs/AI_HANDOVER.md
- docs/BUILD_AND_RELEASE.md
- docs/DEPENDENCIES.md

Continue installing resources/defaults.ini. Do not package the React/Vite source tree inside the native portable release.

## 4. Add one focused package-content verification step

After the existing Install application step and before archive creation, add one additive PowerShell verification step. Keep the existing executable/DLL/self-check step intact.

Required file checks should include:
- package/resources/defaults.ini
- package/docs/DESKTOP_REDESIGN_IMPLEMENTATION.md
- package/docs/SETTINGS_MENU_SPEC.md
- package/docs/WORKFLOW_UPDATE_REQUEST.md
- package/docs/GUI_RETOUCHING.md
- package/docs/AI_HANDOVER.md
- package/docs/BUILD_AND_RELEASE.md
- package/docs/DEPENDENCIES.md

After the application has implemented and loads the new defaults schema, also verify these two values exist in installed resources/defaults.ini:
- gallery_preview_seconds=5
- gallery_preview_muted=1

Do not add these value assertions before the defaults loader and matching defaults.ini entries are implemented in the same feature branch. A test against a currently unused defaults.ini would provide false confidence.

## 5. Dependency changes only when proven necessary

Do not add a new vcpkg dependency merely because APNG is specified. First verify whether the currently configured FFmpeg build can decode a multi-frame APNG fixture. Only if that test fails should AI Studio evaluate the smallest maintained APNG-capable dependency and update vcpkg.json, CMake discovery/linking, docs/DEPENDENCIES.md and runtime DLL checks together.

If a new dependency introduces a runtime DLL, add only its matching filename pattern to the existing required-DLL check. Retain the current package copy strategy.

QuickLook and Bridge are optional external Windows applications. Never download, install or require them in GitHub Actions.

## 6. CI acceptance

A successful run must show:
1. MSVC + Ninja configures and compiles the strict C17 native app.
2. All current and new CTest tests pass.
3. The executable and required runtime DLLs install.
4. The packaged executable self-check passes with isolated System32 PATH.
5. All required docs and defaults are present in the install.
6. Portable ZIP is non-empty and the existing artifact upload succeeds.

Do not create a new separate web-build job for this native desktop work. The React/Vite console remains a distinct target; npm checks may be run separately only when its source is modified, and must not be presented as proof of native app verification.

## 7. Change discipline

Make the smallest additive workflow edit. Do not reorder unrelated steps, rename the workflow, modify action versions, change triggers or runner, switch compiler/generator, delete vcpkg cache, remove tests or weaken self-checks. Record the exact YAML diff and actual run URL in docs/BUILD_DIAGNOSTICS.md after Windows validation.
