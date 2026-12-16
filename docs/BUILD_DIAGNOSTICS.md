## Final standalone viewer verification — 2026-12-14

<badge not included> **Windows CI green:** [Run #142](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334) on final source commit [`6e51ea66c56bdfd4eae91e3e0afe784060af4269`](https://github.com/dvs-studio/dynamic-media/commit/6e51ea66c56bdfd4eae91e3e0afe784060af4269).

- Full MSVC x64 + Ninja configure/build: passed.
- CTest: 6/6 passed.
- Install, runtime DLL checks and packaged `DynamicMedia.exe --self-check`: passed.
- Installed standalone viewer checks: file exists, complete embedded bundle, loader identifiers present, no CDN includes and inline JavaScript passes `node --check`.
- Portable Windows ZIP and diagnostics artifacts uploaded.
- Final hardening: viewport remains a drag/drop target after a model is loaded; native Edge uses an isolated temporary profile with `--allow-file-access-from-files`, ensuring local model/companion-buffer reads are enabled even when the user's regular Edge session is already running.
- Intermediate run #140 exposed an incomplete brace edit in the Edge profile launch block; final source corrected the scope and duplicate startup declarations. Run #142 verifies the corrected revision end-to-end.
- **Manual GPU/WebGL interaction is still required.** CI validates JS syntax/package integrity and native pipeline, not live interactive rendering across exporter variants.

Artifact: [Dynamic-Media-Windows-x64.zip](https://github.com/dvs-studio/dynamic-media/actions/runs/49321850334/artifacts/16774426149). Viewer: [`resources/viewer/index.html`](https://github.com/dvs-studio/dynamic-media/blob/main/resources/viewer/index.html). Standalone guide: [`VIEWER_STANDALONE.md`](VIEWER_STANDALONE.md).

# Standalone 3D viewer repair — 2026-12-14

## Previous behavior and root cause
The old `resources/viewer/index.html` was not a functioning 3D parser/viewer. It only drew a grid/ellipse animation, displayed URL-supplied model metadata and pointed users to the separate native Bone Presenter.

## Implemented repair
- Single-file HTML bundle containing Three.js r128 plus matching FBXLoader, BVHLoader, GLTFLoader, OrbitControls, NURBSUtils and NURBSCurve.
- Local file chooser/drag-drop: FBX, BVH, GLB and glTF 2.0. glTF external buffers can be selected with the main glTF file.
- Actual WebGL scene rendering, fit camera, orbit/pan/zoom, mesh/vertex/bone/clip stats, skeleton overlay, wireframe/grid, clip selector, Play/Pause, loop, speed and timeline scrub. Playback starts paused.
- BVH displays a bones-only hierarchy; FBX/glTF show model geometry and skeletal animation when the file contains them.
- Textures intentionally replaced with a neutral swatch; no external images or PBR dependencies.
- Native Edge launch adds `--allow-file-access-from-files` for local model and companion buffer reads.
- CI package checks validate viewer file presence and size, loader markers, no remote script/style includes and JavaScript syntax with Node.

## Known limitations / validation
- Required glTF Draco/Meshopt compression is not decoded.
- Three.js r128 BVHLoader supports a single-root hierarchy.
- Texture/PBR appearance is intentionally out of scope.
- A green CI run verifies the C17 build, tests, packaging and inline JS syntax, not interactive WebGL on a user's machine. Test representative FBX rigged clips, BVH, GLB/glTF skinned animation, clip switching/scrubbing/looping, large files and local Unicode/space paths in Edge.

## Links
- Implementation commit: https://github.com/dvs-studio/dynamic-media/commit/478f1fec10a17802a7a0f26a56bb74a887960ddd
- Viewer path: `resources/viewer/index.html`
- Workflow with bundle validation: `.github/workflows/windows-build.yml`

# Windows CI verification update — 2026-12-14

## Current status: GREEN — full Windows release pipeline passed

Latest `main` commit: [`32fcae7663f147cceff36029db46daad88584d99`](https://github.com/dvs-studio/dynamic-media/commit/32fcae7663f147cceff36029db46daad88584d99).

- Workflow: [Run #136](https://github.com/dvs-studio/dynamic-media/actions/runs/49276524129)
- Result: **success**
- CMake/vcpkg configure: passed
- MSVC x64 + Ninja full application build/link: passed
- CTest: **6/6 passed (100%)**
- Install: passed
- Runtime DLL/dependency checks: passed, including Assimp
- Packaged `DynamicMedia.exe --self-check`: passed
- Packaged docs/gallery defaults: passed
- Portable Windows ZIP: created and uploaded
- CI diagnostics artifact: uploaded

CTest results from the run log:
```text
test_paths_and_formats       Passed
test_navigation_quicklook    Passed
test_settings_and_layout     Passed
test_decoder_smoke           Passed
test_model_geometry          Passed
test_db_and_xcache           Passed
100% tests passed, 0 tests failed out of 6
```

### Run #135 failure and exact correction

Run [#135](https://github.com/dvs-studio/dynamic-media/actions/runs/49193912549) configured and built successfully, but one assertion in `test_model_geometry` failed. The reader correctly rejected a required Draco extension, but the error string did not contain the exact case-sensitive substring `Draco` required by the test:

```text
glTF requires KHR_draco_mesh_compression (unsupported by built-in reader; switch renderer to Blender)
CHECK FAILED: strstr(d_draco.failure_reason, "Draco") != NULL
```

Commit [`32fcae7663f147cceff36029db46daad88584d99`](https://github.com/dvs-studio/dynamic-media/commit/32fcae7663f147cceff36029db46daad88584d99) changed the diagnostic to explicitly say “the Draco extension” and “the Meshopt extension”. This is a diagnostic-contract correction; it does not claim that the built-in reader gained Draco or Meshopt decoding.

### Concurrent run classification

- #114/#115: genuine vcpkg dependency failures; corrected by compatible source/version pins.
- #119/#124: CTest/model-geometry failures after configuration/build; fixed in subsequent source and fixture changes.
- #125: genuine MSVC compile failure from stale palette member; corrected.
- #126/#132/#133/#135: genuine failures on intermediate source/test revisions; #135's remaining case-sensitive diagnostic mismatch was corrected in #136.
- #127–#131 and #134: cancelled/superseded by newer pushes; not independent failures.
- #136: latest complete run; every required step passed.

### Local source inspection note

A fresh local clone was attempted, but the local execution environment could not resolve GitHub DNS. The current source, test, workflow, and commit diff were therefore reviewed via GitHub repository file/commit APIs rather than claiming an unavailable local build. The full Windows CI run is the verified build evidence.

### Remaining distinction

The built-in model reader still does not decode required Draco/Meshopt compressed geometry; it now rejects those files with explicit diagnostics and directs users to the Blender renderer. Manual Windows UI interaction/DPI acceptance remains a separate task.

The detailed troubleshooting sequence and conversation transcript are in [CONVERSATION_LOG.md](CONVERSATION_LOG.md).

---

# Latest Windows source/test troubleshooting — 2026-12-13

## Current diagnosis

The dependency chain is now resolving far enough to compile the native project. The Minizip compatibility pin in `vcpkg.json` is confirmed by [run #124](https://github.com/dvs-studio/dynamic-media/actions/runs/49059669445): CMake/vcpkg configuration succeeded and the full native build completed. The next failures were source/test defects, not dependency installation.

### Failure A — MSVC C2039 in theme cache hash

[Run #125](https://github.com/dvs-studio/dynamic-media/actions/runs/49062837171), commit `07ba995a01ec98da146018fcfb48e6251404c76b`, failed while compiling `native/src/dm_theme.c`:

```text
native/src/dm_theme.c(465): error C2039:
'selection_border' is not a member of 'DmThemePalette'
native/include/dm_theme.h(11): note: see declaration of 'DmThemePalette'
```

Root cause: a cache-hash update referenced `pal->selection_border`, but `DmThemePalette` has no such member and the rest of the theme implementation does not consume it. This was an incomplete struct/API change, not a missing external dependency.

**Repair:** commit `7a3e4b6dfb2838d23af630074a78669a6d0affb5` removes only the stale hash reference. The valid cache-key components (`selection_bg`, `focus_ring`, `overlay_scrim`, fonts, font size and compact metrics) remain included. No unsupported or unused palette field was invented merely to silence the compiler.

### Failure B — invalid Draco test fixture / unsupported required extension policy

[Run #124](https://github.com/dvs-studio/dynamic-media/actions/runs/49059669445), commit `649c4416a8cd7abb5b29c7c66dcd3d5a6ff66466`, compiled and linked successfully, then failed only CTest 6/6:

```text
6/6 Test #6: test_model_geometry ... Failed
CHECK FAILED (tests/test_model_geometry.c:306): !render_fixture_ex(gltf_draco, &d_draco)
83% tests passed, 1 tests failed out of 6
```

The previous fixture set top-level `extensionsUsed` and `extensionsRequired` to `KHR_draco_mesh_compression`, but the primitive itself contained an ordinary `POSITION` accessor and no `primitive.extensions.KHR_draco_mesh_compression` object. The built-in reader correctly found ordinary renderable geometry, so the test's expected failure was not justified by the fixture.

There was also a real policy gap: the built-in reader only emitted the unsupported-Draco/meshopt diagnostic if no geometry was rendered. A file declaring a compression extension as **required** must not be silently treated as supported by rendering an ordinary fallback accessor.

**Repairs:**
- Commit `17cb0d5d5a2b024fdb5d4d4aec0e35f84474ca53` makes `load_gltf_geometry()` reject a required `KHR_draco_mesh_compression` or `EXT_meshopt_compression` immediately, with a specific actionable error, before loading buffers or attempting ordinary fallback geometry. This accurately reflects the built-in reader's capabilities.
- Commit `0ebc56d3eca37ffd8cbdf71e7288310fe23c6f69` changes the test to a compressed-only primitive: required extension declaration, primitive-level extension object, bufferView and no ordinary POSITION accessor. It checks both the Draco failure text and the recorded `extensions_required` diagnostic. The opaque one-byte payload is intentional: this is a rejection/diagnostics test, not a Draco decoder test.

### Dependency chain history

- Run #114: registry's pinned kubazip 0.3.7 archive SHA-512 mismatch.
- Run #115: kubazip 0.3.15 source hash fixed; newer Minizip target broke Assimp 6.0.4 configuration.
- Manifest pins corrected kubazip 0.3.15#1 and compatible Minizip 1.3.1#1, while preserving the project's direct dependency versions.
- Run #124 proves the current manifest can configure and compile the entire native project; only the invalid Draco test expectation failed.

## Current repair verification

- Theme hash repair: source committed; Windows CI verification pending.
- Required compression handling and fixture repair: source/test committed; Windows CI verification pending.
- Latest combined workflow: [run #128](https://github.com/dvs-studio/dynamic-media/actions/runs/49097958363), commit `0ebc56d3eca37ffd8cbdf71e7288310fe23c6f69` (queued at time of this update).
- Earlier theme-only workflow [#126](https://github.com/dvs-studio/dynamic-media/actions/runs/49097927333) was still running configuration; intermediate workflow #127 was cancelled. Do not treat either as the final combined validation.

**Required green gate:** configure/vcpkg; full MSVC C17 build; all six CTest suites; install; packaged DLL verification including Assimp; `DynamicMedia.exe --self-check`; packaged docs/gallery defaults; portable ZIP and artifact upload. The 5/6 CTest result from run #124 is not a release pass.

---

# Windows CI Build Diagnostics — Dynamic Media

**Current status:** Prior native baseline passed Windows CI in [Run #48714096519](https://github.com/dvs-studio/dynamic-media/actions/runs/48714096519) (`ff18baef1814eaabdca2f463538432005b6452be`, 6/6 CTest; Run #78 earlier on `59874bde`). Later Run #114 failed in vcpkg dependency installation (`kubazip 0.3.7` hash mismatch) and Run #115 failed configuring `assimp 6.0.4#2` against Minizip 1.4; manifest fixes (`504152f3f2a9fc3290c4214d05ff641be2c9b4c1` + `kubazip 0.3.15#1` + `minizip 1.3.1#1` + explicit port overrides) were queued in Run #119, followed by local native C17 bug fixes (theme GDI hash invalidation, Bone Presenter DPI/frame-step/file URI resolution, glTF 8-corner AABB & ufbx >44-vertex n-gons, Explorer COM variant lookup, mouse-leave hover-audio stop, click model info load, font-change refresh, sort-safe worker lookup, overlay dblclick guard, WASAPI dead retry removal, and Settings focus/DPI preservation). Pure-C17 Linux ASan/UBSan + `-O2` suites pass; **Windows MSVC x64 CI (`assimp`, 6/6 CTest, `--self-check`, ZIP) remains pending**.  
**Last inspected:** 2026-12-13  
**Branch:** `main`

## Failed run

- **Workflow:** Dynamic Media - Windows Build
- **Run:** [GitHub Actions run #1](https://github.com/dvs-studio/dynamic-media/actions/runs/46256502329)
- **Run ID:** `46256502329`
- **Commit under test:** `5ce048b9a79506292ea4855e10e0dba3882303ee`
- **Job:** Build Dynamic Media (Windows x64)
- **Job ID:** `141326202724`
- **Failed step:** `Configure project` (step 8)

## Exact failure

```text
CMake Error at CMakeLists.txt:3 (project):
  Generator

    Visual Studio 17 2022

  could not find any instance of Visual Studio.

-- Configuring incomplete, errors occurred!
```

The workflow had explicitly selected `-G "Visual Studio 17 2022" -A x64`.

## Diagnosis

This was a CMake generator / Visual Studio instance discovery failure during configuration. It was not a C17 source compilation error or linker failure.

The run established that:
- Checkout and MSVC developer environment initialization succeeded.
- `cl.exe` was available and reported MSVC compiler version `19.52.37029` for x64.
- CMake 4.5.1 and Ninja were installed.
- vcpkg setup completed and all declared dependencies installed successfully (approximately 19 minutes).
- CMake then failed because it could not discover a Visual Studio instance for the explicitly requested Visual Studio generator.

Having `cl.exe` on PATH does not guarantee CMake can discover a Visual Studio IDE instance. The workflow only needs the MSVC command-line compiler environment, which is already initialized by `ilammy/msvc-dev-cmd@v1`.

## Decision and implemented correction

**Decision:** Keep MSVC and the strict ISO C17 project, but use Ninja as the CMake generator in Windows CI. This is the smallest change that directly addresses the observed failure without changing the compiler or dependencies.

**Implemented:** Commit [`ec75d1d`](https://github.com/dvs-studio/dynamic-media/commit/ec75d1d4fa1b99c80bad485e5d2dbf4a62749b5d) updates `.github/workflows/windows-build.yml`:

- Replaces the Visual Studio generator and `-A x64` with `-G Ninja`.
- Explicitly selects `ninja` as the CMake make program.
- Removes any existing `build/` directory before configuring, avoiding a cached generator mismatch.
- Sets `CMAKE_BUILD_TYPE=Release`, because Ninja is single-configuration.
- Verifies `ninja --version` before configuration.
- Uses standard Ninja build and CTest commands without multi-configuration flags.
- Preserves MSVC x64 initialization, vcpkg toolchain, x64-windows triplet, pinned manifest baseline, dependency declarations, C17 project settings, tests, install, runtime self-check, archive, and artifact upload.

No C or CMake source code was changed as part of the original `ec75d1d` generator correction.

### Follow-up pre-run hardening (2026-11-29)

Before re-running Windows CI with Ninja + Release, inspecting the codebase against Ninja single-config rules uncovered four additional issues that are now fixed locally:

1. **Ninja `rc.exe` flag leak (`CMakeLists.txt`)**: `target_compile_options(... /W4 /utf-8 /std:c17)` without `$<$<COMPILE_LANGUAGE:C>:...>` can pass C flags to `rc.exe` under Ninja when compiling `resources/dynamic_media.rc`. Fixed by wrapping compiler flags in `$<$<COMPILE_LANGUAGE:C>:...>`.
2. **Release `NDEBUG` stripping `assert()` (`tests/*.c`)**: Because Ninja uses `-DCMAKE_BUILD_TYPE=Release`, `NDEBUG` disables standard `assert()` calls in CTest binaries. Replaced `assert()` with a Release-safe `DM_CHECK()` macro in all three test executables.
3. **PowerShell double backslashes (`.github/workflows/windows-build.yml`)**: Normalized `\\` to `\` inside PowerShell `run:` blocks while keeping Ninja, `Remove-Item build`, and all verification checks intact.
4. **Worker thread shutdown drain (`native/src/dm_main.c`)**: Added `active_workers` tracking so background thumbnail/preview threads finish before closing `xcache.db`, plus explicit `#include <wchar.h>`.

## Verification still required

The workflow change is committed, but it is **not considered fixed until a new GitHub Actions run completes**. Verify:

1. CMake configures with Ninja and identifies MSVC as the C compiler.
2. `dm_core`, `DynamicMedia.exe`, and all three test executables compile and link.
3. These CTest cases pass:
   - `test_paths_and_formats`
   - `test_db_and_xcache`
   - `test_decoder_smoke`
4. `cmake --install` creates the expected package, including `DynamicMedia.exe`, `resources/defaults.ini`, documentation, and required runtime DLLs.
5. `dumpbin /dependents` completes and packaged `DynamicMedia.exe --self-check` succeeds with PATH restricted to System32.
6. `Dynamic-Media-Windows-x64.zip` is non-empty and the GitHub Actions artifact upload succeeds.

If configuration now succeeds but a later stage fails, record that as a distinct failure. Do not assume the generator change proves compilation, tests, linking, or packaging.

## Previous run: skipped stages

The original run failed at configuration. Build, tests, install, executable/DLL verification, runtime self-check, archive creation, and artifact upload were skipped. It provides no evidence about whether the native C source compiles or links.

## Secondary observation: dependency installation duration

The original run spent approximately 19 minutes installing vcpkg dependencies, and the installation completed successfully. This was not the cause of failure. Retain the declared FFmpeg, WebP, GIF, PNG, and SQLite dependencies; the existing binary cache should improve subsequent runs when warm.

## Status language

Use these exact distinctions in future updates:
- **Diagnosed:** root cause is supported by the original log.
- **Implemented:** Ninja generator correction is committed as `ec75d1d`.
- **CI-verified:** only after the new run passes all required build, test, install, runtime, archive, and upload checks.


## Latest Windows run: #17 — compilation succeeded, CTest failed

- **Run:** [46271425321](https://github.com/dvs-studio/dynamic-media/actions/runs/46271425321)
- **Commit:** [`05bd6080036ba9018039c33f998a6e7cb7a39f1b`](https://github.com/dvs-studio/dynamic-media/commit/05bd6080036ba9018039c33f998a6e7cb7a39f1b)
- **Toolchain:** Windows MSVC + Ninja.
- **Compile/link:** `DynamicMedia.exe`, native core/shared target and all five test executables compiled/linked successfully.
- **CTest:** 2/5 passed; `test_settings_and_layout` and `test_db_and_xcache` passed. Three failed as detailed below.

### Failure A — `test_paths_and_formats`

The test expects a POSIX-style `/tmp/clip.mp4` path to be absolute. The target is Windows-native and the path helper's absolute-path semantics are drive/UNC based. Recommendation: make the test's expectations platform-aware; retain explicit Windows drive-root and UNC coverage. Do not weaken Windows production path validation to accommodate a POSIX fixture.

### Failure B — `test_navigation_quicklook`

The breadcrumb test expects four segments for `/home/artist/clips`, another POSIX-style assumption in a Windows build. Recommendation: add Windows drive and UNC breadcrumb tests and compile/run POSIX-specific assertions only on POSIX.

### Failure C — `test_decoder_smoke`

The synthetic multi-frame APNG fixture is not returned as animated. Recommendation: verify fixture validity and `acTL` frame-count parsing, then inspect FFmpeg APNG demuxer/decoder availability and decoded frame count. Preserve the still-PNG fallback. Do not mark APNG complete until the test proves multiple frames and timing.

### Additional source-audit defect — GIF object lifetime

`native/src/dm_decoder.c` reads `gif->ImageCount` after `DGifCloseFile()`. The GIF object has already been released. Capture image count and other required metadata before closing, and ensure all cleanup paths close the decoder exactly once. Add valid/truncated/corrupt GIF regression cases.

### Downstream steps

CTest failure caused package/install, packaged executable self-check, ZIP creation and artifact upload to be skipped. The run proves successful Windows compilation/linking only; it is not a passing CI run and not a release verification.

See [IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md](IMPLEMENTATION_STATUS_AND_RECOMMENDATIONS.md) for the feature audit and prioritized remediation plan.


## Latest Windows CI audit — Run #25 (2026-11-29)

**Current status: NOT GREEN.** This section supersedes earlier wording that Run #17 was the latest CI result.

- Latest failed workflow: [Run #25](https://github.com/dvs-studio/dynamic-media/actions/runs/46276958650)
- Run ID: `46276958650`
- Commit: [`cb6625f94c38606130cce1d48e642b959da976ce`](https://github.com/dvs-studio/dynamic-media/commit/cb6625f94c38606130cce1d48e642b959da976ce)
- Job: `Build Dynamic Media (Windows x64)`, job ID `141391697899`
- Toolchain: Windows runner, MSVC x64, CMake + Ninja, vcpkg `x64-windows`.
- CMake configuration: passed.
- Native compilation/link: passed for `DynamicMedia.exe`, `dm_core`, and all five CTest executables.
- CTest: **2/5 passed, 3/5 failed**.
- Install, packaged runtime self-check, ZIP creation and artifact upload: skipped after CTest returned exit code 1.

Run #17 (commit `05bd6080036ba9018039c33f998a6e7cb7a39f1b`) failed with the same three CTest assertions. A GitHub compare of #17's source commit to #25 shows that the eight intervening commits changed Markdown documentation only; no native source, tests, CMake, vcpkg manifest or workflow code changed. Run #25 therefore reproduces the existing source/test failures rather than introducing a new compiler regression.

### Run history classification

- **Run #1** failed during CMake configuration because the workflow selected `Visual Studio 17 2022`, which could not discover a Visual Studio IDE instance. MSVC setup and `cl.exe` were available; C compilation never started. The MSVC + Ninja correction is already implemented.
- **Runs #2–#13** were cancelled while successive commits were pushed under the workflow's `concurrency.cancel-in-progress: true` policy. These are not independent source/build failures.
- **Runs #14–#16** completed successfully on their respective commits. They predate the redesign/test additions in #17 and do not verify the current source tree.
- **Run #17** failed CTest after successful native compile/link.
- **Runs #18–#24** were cancelled as later documentation commits superseded earlier runs under the same concurrency group. These are not separate test failures.
- **Run #25** failed the same three CTest assertions as #17.

### Exact CTest failures and source-grounded recommendations

#### 1. Windows path assertion — `tests/test_paths_and_formats.c:170`

Observed assertion:
```c
DM_CHECK(dm_path_is_absolute("/tmp/clip.mp4"));
```

The test applies POSIX absolute-path semantics unconditionally. The implementation in `native/src/dm_paths.c:356-365` intentionally returns false for a single-leading-slash path on Windows; it accepts drive-rooted paths and UNC paths. This is a test portability defect, not evidence that Windows absolute-path handling should be loosened.

**Recommended fix:** guard the POSIX `/tmp/clip.mp4` expectation with `#ifndef _WIN32`. Keep and expand Windows cases for drive-rooted paths, UNC paths, drive roots, mixed separators after normalization, relative paths, empty paths and malformed/incomplete UNC paths. Do not treat a POSIX path as a Windows absolute path merely to satisfy the test.

#### 2. Breadcrumb assertion — `tests/test_navigation_quicklook.c:95`

Observed assertion:
```c
DM_CHECK(dm_nav_split_breadcrumbs("/home/artist/clips", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
DM_CHECK(ccount == 4);
```

The Windows normalizer converts forward slashes to backslashes. A single-leading-backslash path is not the POSIX root form handled by the breadcrumb splitter, so the expected POSIX root + three segments is not valid in this Windows test run. The drive-root and UNC tests immediately above this assertion are the correct Windows coverage and should remain.

**Recommended fix:** compile the POSIX breadcrumb assertions only on non-Windows platforms. Keep Windows drive-root and UNC tests unconditional in Windows CI. Add assertions for each Windows breadcrumb's label and full path, including the drive root and UNC share root, not just the final count.

#### 3. APNG animated preview — `tests/test_decoder_smoke.c:289`

Observed assertion:
```c
DM_CHECK(media.is_animated);
```

The test has already written a synthetic two-frame APNG, passed `dm_probe_png_is_apng()`, and returned successfully from `dm_decode_gallery_preview()`; the returned media is not marked animated. The current `decode_apng_or_png()` path attempts `decode_ffmpeg_stream()`, accepts it only if more than one frame is returned, then silently falls back to a still PNG poster and sets `is_animated=false`. The CI log does not reveal whether FFmpeg failed to open the APNG, found no usable video stream/decoder, decoded only one frame, or returned a malformed/unsupported fixture.

**Recommended investigation and fix:**
1. Make the failing test print `kind`, `frame_count`, `is_animated`, `codec_label`, APNG `acTL` frame/loop counts, and whether FFmpeg open, stream-info, decoder selection, codec open, packet read and frame receive succeeded. Use `av_strerror` for FFmpeg error codes; do not rely on a generic boolean assertion.
2. Independently validate the synthetic fixture: PNG signature, IHDR, acTL before IDAT, exact frame count, monotonically correct APNG sequence numbers, fcTL/fdAT lengths, zlib payloads, CRCs, and IEND. Add a known-good APNG fixture from an independent encoder if feasible.
3. Instrument the FFmpeg path to report the selected input format, stream codec ID/name, decoder name, decoded frame count and frame PTS. Confirm the Windows vcpkg FFmpeg build includes the APNG demuxer/decoder; the manifest currently enables avcodec/avformat/core/swresample/swscale, but CI logs alone do not prove the APNG decoder was selected.
4. Preserve still-PNG decoding for ordinary PNG and explicit one-frame thumbnail requests. For a gallery request on a file already identified as animated APNG, do not silently report a successful animated preview when the animation decoder failed; return an explicit preview failure or a clearly surfaced poster-only fallback state.
5. Add tests for a valid two-frame APNG (two distinct decoded frames and positive timing), still PNG, one-frame poster request, malformed chunk/CRC, truncated animation, and missing decoder. Verify the fallback policy for each.
6. Do not mark APNG support complete until the Windows test proves at least two decoded frames with valid timing.

#### 4. Confirmed GIF use-after-free — `native/src/dm_decoder.c:537-550`

Source review confirms this order:
- `loop_count` is extracted while the GIF object is alive.
- `DGifCloseFile(gif, &gif_err)` releases the GIF object.
- The result assignment then reads `gif->ImageCount` to compute `out->is_animated`.

**Recommended fix:** copy `gif->ImageCount` into a local before close and compute `is_animated` before `DGifCloseFile()`. Never dereference `gif` after close. Preserve the existing decoded-frame count check, and audit every early-return path so the GIF handle and file are each closed exactly once. Add valid two-frame, one-frame, truncated and corrupt GIF tests. Run under an available memory checker/AddressSanitizer build where supported.

### Required repair order

1. Correct the two platform-conditional test expectations; retain explicit Windows drive/UNC coverage.
2. Add APNG diagnostic output and establish whether the fixture or FFmpeg stream/decode path is responsible. Fix the actual cause, not the assertion threshold or test expectation.
3. Fix the confirmed GIF use-after-free and add malformed-input cleanup tests.
4. Run the focused tests first:
   - `ctest --test-dir build -R test_paths_and_formats --output-on-failure`
   - `ctest --test-dir build -R test_navigation_quicklook --output-on-failure`
   - `ctest --test-dir build -R test_decoder_smoke --output-on-failure`
5. Run all five CTest suites on Windows MSVC/Ninja, then verify install, DLL dependencies, `--self-check`, packaged docs/defaults, portable ZIP and artifact upload.
6. Only then update the status to Windows-CI-verified or release-verified.

### UI and product requirements that remain separate from this CI repair

Do not use a green unit-test result as proof of visual desktop quality. After the CI blockers are fixed, manually verify the native Win32 workspace at common DPI scales and window sizes: navigation/inspector resizing, toolbar overflow and customization, settings persistence after restart, gallery preview pacing/muting, selection changes while preview jobs are queued, Quick Look handoff, and shutdown while background work is active. Keep these manual checks separate from CTest claims.

The previously recorded product gaps remain open until implemented and verified: audio waveform/VU visualization, JPEG/common still-image support, optional DJV/Everything/Browse Location actions, and the decision on folder-local hidden `.Xcache` versus the current application-level SQLite cache. Do not silently change cache ownership or migrate user data as part of the CI fix.


## Latest CI diagnostic automation and APNG dependency finding — 2026-11-30

The Windows workflow now writes a job summary and uploads a 30-day diagnostic artifact containing the CI report, CMake/build/CTest logs, and CTest failure logs. The report identifies the commit, workflow run, configure/build/test/package step outcomes and failing test cases. The workflow does not commit generated reports back to main; keeping them as run artifacts avoids a commit-triggered CI loop. The Dynamic Media concurrency policy no longer cancels an active build when a newer push arrives.

### Verified repair progress

- [Run #29](https://github.com/dvs-studio/dynamic-media/actions/runs/46394847437): MSVC/Ninja configuration and compile succeeded; the two POSIX-only test assumptions were fixed; 4/5 CTest suites passed.
- [Run #30](https://github.com/dvs-studio/dynamic-media/actions/runs/46395137476): same four suites passed. Diagnostic output showed the APNG demuxer and one video stream were available, but the FFmpeg APNG decoder was missing: avcodec_find_decoder(AV_CODEC_ID_APNG) returned NULL.
- [Run #31](https://github.com/dvs-studio/dynamic-media/actions/runs/46395609201): confirmed the stream metadata: demuxer apng, stream type video, codec apng, decoder missing.

The pinned vcpkg FFmpeg port uses --disable-autodetect. Its zlib feature adds --enable-zlib; without the feature it adds --disable-zlib. FFmpeg's APNG decoder is conditionally compiled with zlib support. The project manifest previously omitted this feature, explaining why the demuxer was present but no APNG decoder was registered.

**Implemented dependency correction:** add the vcpkg FFmpeg zlib feature in vcpkg.json. The manifest hash changes the Windows workflow's vcpkg cache key, forcing the FFmpeg package to be rebuilt with zlib enabled. The next run must verify avcodec_find_decoder(AV_CODEC_ID_APNG) returns a decoder, the two-frame fixture produces at least two frames with valid timing, and all five tests pass.

### Other source repairs included

- POSIX-only /tmp and /home/... expectations are now guarded out of Windows tests; Windows drive/UNC assertions remain active.
- GIF animation count is cached before DGifCloseFile(), eliminating the confirmed post-close object access.
- APNG failure diagnostics now report the demuxer, stream type, codec ID, disposition and decoder availability.
- Do not mark APNG complete until the next Windows CI run passes the multi-frame smoke test and release packaging.



## Verified Windows CI — Run #32 (2026-11-30)

**Current status: Windows x64 CI GREEN for the exact commit below.** This section supersedes earlier pending/failing Run #25 repair queues; those remain historical evidence.

- Run: [Windows x64 Run #32](https://github.com/dvs-studio/dynamic-media/actions/runs/46396132125), ID `46396132125`.
- Verified commit: `457cd4f8ceda3bc0b07367f9d52b5a9acf8b0bb1`.
- Toolchain: MSVC x64 + Ninja + vcpkg, strict ISO C17.
- CMake configure and native application compile/link: passed.
- All five CTest executables: passed (5/5).
- Install, runtime dependency/self-check, packaged docs/defaults verification, portable ZIP creation and artifact upload: passed.
- Diagnostic artifact: `dynamic-media-ci-diagnostics-32`.
- Portable Windows artifact: `Dynamic-Media-Windows-x64`.

### Repairs validated by Run #32

1. **Windows path tests:** POSIX-only `/tmp/clip.mp4` and `/home/artist/clips` assertions are guarded out on Windows. Drive-root and UNC path coverage remains active; production Windows path semantics were not weakened.
2. **APNG decoder availability:** the vcpkg FFmpeg manifest enables the `zlib` feature. The pinned FFmpeg port disables autodetection; enabling zlib builds/registers the APNG decoder. Earlier diagnostics showed the APNG demuxer and video stream existed but the decoder was missing. Run #32 passes the synthetic two-frame APNG smoke test.
3. **APNG stream selection and diagnostics:** APNG decoding can select the APNG video stream, including an attached-picture stream where appropriate. Failure diagnostics report demuxer, stream, codec and decoder details.
4. **GIF object lifetime:** `gif->ImageCount` is cached while the giflib handle is alive and used after `DGifCloseFile()`; the closed handle is not dereferenced.
5. **CI reporting:** the workflow emits a job summary and uploads a diagnostic bundle alongside the portable application ZIP.

### Remaining product validation

This run proves the Windows CI build/test/package path, not visual correctness on every Windows version, DPI scale or display. Manually verify Win32 navigation, resizing, toolbar overflow/customization, Settings persistence, animated preview timing, stale-worker rejection, QuickLook handoff and shutdown during background work. Audio waveform/VU, broader still-image format coverage, optional DJV/Everything/Browse Location integrations, and the folder-local hidden `.Xcache` requirement remain separate backlog items. Any later source/dependency/workflow change requires a new successful Windows run.


## Windows Run #35 — decoder smoke heap-corruption failure (2026-11-30)

- Workflow: [Windows x64 Run #35](https://github.com/dvs-studio/dynamic-media/actions/runs/46455126031)
- Run ID: `46455126031`
- Commit: `8baca7018668ba693fe9b65f6e4a4163c655c7e7` (documentation-only update; application source matches the immediately preceding verified source revision)
- Job: `Build Dynamic Media (Windows x64)`, job ID `141975899680`
- Toolchain: Windows x64, MSVC x64, CMake + Ninja, vcpkg `x64-windows`
- CMake configure: passed
- Native application build/link: passed
- CTest: **4/5 passed, 1 failed**
- Passing suites: `test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`, `test_db_and_xcache`
- Failing suite: `test_decoder_smoke` — process exited with `0xc0000374` (`STATUS_HEAP_CORRUPTION`), reported by CTest as an exception after 1.00 sec
- Install, executable/runtime self-check, packaged docs/defaults verification and portable ZIP: skipped because CTest failed
- Diagnostic report artifact upload: passed; [Run #35 diagnostic artifact](https://github.com/dvs-studio/dynamic-media/actions/runs/46455126031/artifacts/15394779734)

### Interpretation

[Run #34](https://github.com/dvs-studio/dynamic-media/actions/runs/46451960467), on source commit `ae6c40f9863b5aa06832a636e502c32e60ba1242`, passed. The intervening commit `8baca7018668ba693fe9b65f6e4a4163c655c7e7` changed Markdown documentation only; no decoder source, tests, CMake, dependency manifest or workflow code changed between these two commits. Therefore Run #35 does not establish a newly introduced source regression. It does establish that the Windows decoder smoke test can terminate with a heap-corruption status on a revision whose prior run passed. Treat this as an unresolved intermittent or environment-sensitive test/runtime defect, not as harmless flakiness.

### Required investigation

1. Inspect the complete `test_decoder_smoke` log and Run #35 diagnostic artifact. Identify the last printed test case/stage before process termination.
2. Re-run `test_decoder_smoke` repeatedly on the exact same Windows build without changing source. If it fails intermittently, preserve the executable, fixture and log from each iteration.
3. Audit ownership and cleanup in decoder paths touched by the expanded smoke suite: FFmpeg packet/frame/context/format and SwsContext, PNG/libpng setjmp cleanup, WebP decoder/file buffers, GIF canvas/frame buffers, audio waveform decode buffers, and every `DmDecodedMedia` partial-failure path. Look for double-free, stale pointer, incomplete initialization and mismatched allocator ownership. Do not assume the fault is in the most recently edited decoder branch without evidence.
4. Add focused test isolation or per-case diagnostic output so the failing media fixture is known. Where supported, run an AddressSanitizer build on a compatible platform and use MSVC AddressSanitizer/PageHeap or Application Verifier for the Windows binary where available.
5. Verify that test fixture files and temporary paths are unique per process and that no test shares global FFmpeg/decoder state unsafely.
6. Re-run all five CTest suites, install, runtime self-check, package checks and ZIP creation after the root cause is fixed. Until then classify Windows CI as **not green**.

Run #36 was queued on the following documentation commit and is a retest opportunity, but its result must be checked independently. Do not mark Run #35 successful because its four other suites passed.


## Run #36 retest — heap failure not reproduced (2026-11-30)

- Workflow: [Windows x64 Run #36](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252)
- Run ID: `46458713252`
- Commit: `ad2b8a97e79ffa8853b5e821e62cc15aaaf026ce` (documentation-only; same application-source tree as Run #35)
- Job ID: `141988713431`
- CMake configuration and MSVC/Ninja build: passed
- CTest: **5/5 passed**, including `test_decoder_smoke`
- Install and packaged `DynamicMedia.exe --self-check`: passed
- Portable Windows ZIP creation and upload: passed (artifact `Dynamic-Media-Windows-x64.zip`, [download from Run #36](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252/artifacts/15398400282))
- Diagnostic artifact: uploaded ([Run #36 diagnostics](https://github.com/dvs-studio/dynamic-media/actions/runs/46458713252/artifacts/15396593566))

**Interpretation:** the `0xc0000374` heap-corruption exception from Run #35 did not reproduce in this subsequent Windows run on the same application-source tree. This is a successful retest, but it does not prove why Run #35 crashed or demonstrate that an underlying intermittent memory-safety issue is fixed. Keep the Run #35 anomaly in the historical record; repeat decoder smoke tests during the next source changes and investigate if it recurs.


## 2026-12-02 — Windows compile regression, Runs #46851503373 and #46855038698

**Current status: failed at native compilation.** Both runs completed checkout, MSVC setup, CMake configure, vcpkg setup and project configuration. The application build failed before CTest, installation, runtime self-check or portable archive packaging. Do not treat this as a runner or dependency-install failure.

- [Run #46851503373](https://github.com/dvs-studio/dynamic-media/actions/runs/46851503373), commit `81c6f01b54cde30d3ec2f9a91e5784a4f49ff7e0`: first failed compiling `dm_preview_scheduler.c` / `dm_paths.c`. MSVC reported unknown `DmFocusTier`, `DmPreviewJob`, `DM_MEDIA_MODEL` and `DM_MEDIA_OTHER`. The current headers now include `dm_types.h` through `dm_preview_scheduler.h` and `dm_paths.h`, and the following run progressed beyond these translation units. Treat these as earlier header/type visibility failures that are no longer the active blocker; do not change the enum names or duplicate their definitions.
- [Run #46855038698](https://github.com/dvs-studio/dynamic-media/actions/runs/46855038698), commit `28fccadc1ff8780ab17335c84f62b327b08857df`: CMake configure passed; MSVC stopped at `native/src/dm_model_thumb.c.obj`.

### Confirmed current blockers and exact source-level repairs

1. **Wrong ufbx API field — fatal C2039 at `dm_model_thumb.c:475`.**
   - Current line assigns `opts.memory_limit = 64u * 1024u * 1024u`.
   - The vendored ufbx header is pinned at `third_party/ufbx/PINNED_COMMIT.txt` = `5955c5c0b042ac2dc6f32955ab206aaec0620cfc`. Its `ufbx_load_opts` has no top-level `memory_limit`, but it contains `temp_allocator` and `result_allocator` members of type `ufbx_allocator_opts`; **that nested type does expose `memory_limit`**.
   - **Fix:** replace `opts.memory_limit = ...` with explicit allocator limits, for example `opts.temp_allocator.memory_limit = 64u * 1024u * 1024u;` and `opts.result_allocator.memory_limit = 64u * 1024u * 1024u;`. These are separate per-allocator limits, not one aggregate 64 MiB cap; choose/document the budgets deliberately and verify failure cleanup when either allocator refuses an allocation. Keep `DM_MODEL_MAX_FILE_BYTES` and the geometry budgets as additional independent guards.
   - Do not remove memory limiting altogether, and do not upgrade or patch the vendored library to invent a top-level field. Check the pinned header whenever changing ufbx options.

2. **UTF-8 file helper is private under a different name — warnings C4013/C4047 at lines 150 and 234.**
   - `dm_model_thumb.c` calls `dm_fopen_utf8()`, but no declaration or definition with that name exists in the current tree.
   - `dm_paths.c` already implements the required UTF-8-aware helper as **static** `dm_paths_fopen_utf8()`; it converts UTF-8 paths to wide strings and uses `_wfopen()` on Windows.
   - **Fix:** expose one shared helper from `dm_paths.c` (for example, rename the static implementation to `dm_fopen_utf8`, declare it in `dm_paths.h`, and include `<stdio.h>` there for `FILE`) or add an equivalent private UTF-8 helper in `dm_model_thumb.c`. Prefer the shared helper to avoid duplicate Windows path logic. Do not cast away the warning: implicit-int assumptions can corrupt the returned `FILE *` and later cause a link/runtime failure.

3. **Missing path-extension helper — warning C4013 at `dm_model_thumb.c:749`.**
   - `dm_model_thumb.c` calls `dm_path_extension()`, but that function is not declared in `dm_paths.h` or implemented in `dm_paths.c`.
   - **Fix:** add a documented shared helper to both the header and source, returning the extension including its leading dot (or update the caller to extract it safely from `dm_path_basename()`). It must ignore dots in parent directories, handle no extension and trailing dots, and never return a pointer to temporary storage. Add tests for `.glb`, `.gltf`, `.fbx`, `.obj`, no extension, dotfiles and dotted parent directories.

4. **Another latent missing resampler API call — warning C4013 at `dm_seq_export.c:1278`.**
   - The call is `dm_resample_bgra_hq(cropped, sw, sh, scaled, dw, dh)`, but `dm_resampler.h` exposes pointer-returning `dm_resample_bgra_auto(src, sw, sh, dw, dh)`; there is no `dm_resample_bgra_hq` declaration/definition. The existing API allocates and returns the destination buffer; it does not accept a caller-owned destination pointer.
   - **Fix:** do not simply rename the call while retaining the six-argument form. Either call `dm_resample_bgra_auto(cropped, sw, sh, dw, dh)`, assign its returned allocation to `scaled` (and preserve the existing null/error cleanup), or implement and declare a true HQ destination-buffer API with the exact six-argument contract and tests. The first option matches the current documented resampler behaviour (area downscale, bilinear upscale, copy at 1:1); if the export path requires a higher-quality filter, implement that deliberately rather than naming the auto-resampler “HQ”.
   - Audit all C4013 implicit-function warnings in the full build log. Treat them as real defects even if MSVC continues compiling that object.

5. **Non-blocking warning:** `dm_seq_export.c:2005` reports C4457 because a local `msg` shadows a function parameter. Rename the local variable to keep /W4 output useful. This is not the current build-stopping error.

### Additional model-thumbnail safety recommendation

`load_ufbx_triangles()` currently enables `opts.load_external_files = true`. FBX/OBJ inputs can reference external files. For a thumbnail-only parser, prefer disabling implicit external file loading unless the application explicitly needs external material/geometry assets. If it is required, use the ufbx open-file callback to constrain reads to validated files beneath the model directory; do not trust arbitrary paths embedded in user models. Keep `ignore_missing_external_files` consistent with the selected policy.

### Repair order

1. Remove the unsupported `memory_limit` assignment.
2. Resolve `dm_fopen_utf8` by sharing the existing UTF-8 implementation.
3. Implement or replace `dm_path_extension`.
4. Resolve `dm_resample_bgra_hq` using a real declared API and correct ownership semantics.
5. Rename the shadowing `msg` local.
6. Build with MSVC /W4 and ensure there are **zero C4013 implicit-function warnings** in project sources before running tests.

### Required verification

On Windows x64 with the pinned vcpkg manifest and vendored ufbx revision:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix build/install
build/install/bin/DynamicMedia.exe --self-check
```

Use the exact install path produced by the current workflow if it differs. Then run the complete GitHub Actions workflow and require compile, all CTest suites, install, self-check, package checks, portable ZIP creation and artifact upload to pass on the repaired commit. Add unit coverage for the new path helpers and resampler call path. Do not mark the build green based on CMake configure alone.

**Diagnosis scope:** this entry records the CI evidence and source/API mismatches.

### Implemented source-level repairs (2026-12-03, awaiting Windows CI)

1. **`ufbx_load_opts` allocator limits & external-file safety (`native/src/dm_model_thumb.c`)**: Replaced invalid `opts.memory_limit` with separate `opts.temp_allocator.memory_limit = 64u * 1024u * 1024u;` and `opts.result_allocator.memory_limit = 64u * 1024u * 1024u;` per `ufbx_allocator_opts` (documented as independent per-allocator limits rather than an aggregate cap), and set `opts.load_external_files = false;` so untrusted FBX/OBJ files cannot implicitly open arbitrary filesystem paths during thumbnail generation.
2. **Shared UTF-8 file opener (`native/include/dm_paths.h`, `native/src/dm_paths.c`, `native/src/dm_decoder.c`)**: Exported `FILE *dm_fopen_utf8(const char *path, const char *mode);` (with `<stdio.h>` in `dm_paths.h`), replacing private `dm_paths_fopen_utf8` in `dm_paths.c` and removing the duplicate static `dm_fopen_utf8` from `dm_decoder.c`.
3. **Shared path-extension helper (`native/include/dm_paths.h`, `native/src/dm_paths.c`, `tests/test_paths_and_formats.c`)**: Added `bool dm_path_extension(const char *path, char *out, size_t out_cap);` returning the extension including its leading dot while ignoring dots in parent folders, rejecting dotfiles (`.gitignore`), trailing dots, trailing slashes/drive roots, and undersized buffers. Added unit tests for `.glb`, `.glTF`, `.FBX`, `.obj`, dotted parent folders, dotfiles, trailing dots, buffer bounds, and `dm_fopen_utf8`.
4. **Resampler API ownership & shadowing fix (`native/src/dm_seq_export.c`)**: Replaced the undeclared six-argument `dm_resample_bgra_hq()` call and redundant pre-allocation with `uint8_t *scaled = dm_resample_bgra_auto(cropped, sw, sh, dw, dh);` plus null/cleanup handling, and renamed the shadowing local `msg` in `seq_progress_proc()` to `browse_err`.
5. **Cross-codebase `C4013` / `-Wshadow` audit**: Verified zero undeclared `dm_*` calls or missing header includes across all 268 declared APIs in `native/include/*.h`, clean GCC `-std=c17 -Wall -Wextra -Wshadow -Werror -fsanitize=address,undefined` syntax across pure-C17 sources + `ufbx.c` + `dm_model_thumb.c` (syntax-checked), and passing ASan/UBSan execution for `test_paths_and_formats`, `test_navigation_quicklook`, and `test_settings_and_layout` on Linux. Windows MSVC x64 compilation, `test_db_and_xcache`, `test_decoder_smoke`, `--self-check`, and portable ZIP packaging remain pending push.


## 2026-12-03 — Windows Run #68: native C compilation regression

- **Workflow:** [Windows Build Run #68](https://github.com/dvs-studio/dynamic-media/actions/runs/47098479679)
- **Run ID:** `47098479679`; commit `88ba12bd7fb47e1606369804f2d12eec22854ebf`
- **Job:** `Build Dynamic Media (Windows x64)`; job ID `144225661486`
- **Toolchain:** Windows x64, MSVC, CMake + Ninja, vcpkg `x64-windows`
- **Configure:** passed (CMake, vcpkg, project configuration all completed)
- **Failed stage:** native C compilation, `Build application`
- **Downstream:** CTest, install, runtime self-check, package-doc verification, portable ZIP and application artifact upload were skipped. CI diagnostics were uploaded.

### Exact compiler diagnostics

- `native/src/dm_dialogs.c(935)`: C2166, l-value specifies const object.
- `native/src/dm_main.c(1130)`: C2039, `DmCardPreviewState` has no member `focus_tier`.
- `native/src/dm_main.c(1204-1205)`, `(1895-1945)`, `(4550-4557)`: C2039, `DmMediaEntry` has no members `video_cache_ready`, `video_cache_failed`, or `video_cache_path`; follow-on C2198 diagnostics occur at affected `dm_copy_str()` call sites.
- `native/src/dm_main.c(1754)`: C2039, `DmModelThumbRecord` has no member `xpng_file`; the canonical record member is `cache_file`. The resulting invalid argument expression also produces follow-on `dm_path_join()` argument diagnostics.
- Nonfatal C4457 warnings: local `msg` declarations shadow enclosing function parameters in `dm_dialogs.c` and `dm_main.c`.

### Root cause and applied correction

The active UI/cache code and shared structures had drifted apart. Added `DmFocusTier focus_tier` to `DmCardPreviewState`; added per-entry video-cache ready/failed/path fields to `DmMediaEntry`; changed the model thumbnail access to the declared `mrec.cache_file`; and removed the unnecessary write through a `const DmSettings *` in the read-only Explorer settings-page builder (the UI already uses the live `reg3d` value for its status and checkbox). Renamed the two shadowing message buffers to `test_msg` and `reveal_msg`.

### Verification required

The source edits are committed to `main`, but no Windows build has yet verified them. The next CI run must be inspected for newly exposed compile errors, then require all CTest suites, install, packaged runtime self-check, docs/defaults check, portable ZIP creation and artifact upload. A green compile alone is not a green release workflow. Do not infer test or runtime success from Run #68.


## 2026-12-03 — Run #78: Windows native build, tests and packaging all passed

- **Workflow:** [Windows Build Run #78](https://github.com/dvs-studio/dynamic-media/actions/runs/47100764349)
- **Run ID:** `47100764349`; verified commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`
- **Job:** `Build Dynamic Media (Windows x64)`; job ID `144234177316`
- **Toolchain:** Windows x64, MSVC, CMake + Ninja, vcpkg `x64-windows`
- **CMake/vcpkg configure:** passed
- **Native compile/link:** passed
- **CTest:** **5/5 suites passed**
- **Install:** passed
- **Runtime dependency verification and `DynamicMedia.exe --self-check`:** passed
- **Packaged docs and gallery preview defaults:** passed
- **Portable release ZIP creation:** passed
- **Windows build artifact upload:** passed
- **CI diagnostics upload:** passed

### Follow-up failures found and repaired

Run #69 (commit `22dc658`) proved the missing-structure/member and const-assignment compiler errors were repaired: native build passed. Its tests exposed a scheduler test stack overflow, a mistaken LRU expectation, and incomplete FFmpeg concat path escaping. Run #76 confirmed the path-escaping repair (decoder smoke test passed), while the remaining two test fixes were then committed. Run #78 verifies all corrections together.

1. **Windows test stack overflow:** `DmPreviewScheduler` has a 2,048-entry queue and is multi-megabyte. `test_settings_and_layout` previously declared it as an automatic local, exceeding the default Windows test-thread stack. The test now allocates it on the heap and frees it at completion.
2. **LRU assertion:** `dm_db_get_video_preview()` updates `last_accessed_at`. The test read clip1 before pruning, making clip1 the most recently used entry. The test now correctly expects clip2 to be evicted.
3. **FFmpeg concat path escaping:** `dm_seq_escape_concat_path()` now escapes literal backslashes as well as single quotes, matching concat-demuxer escaping requirements.

### Verified artifact

- Artifact: `Dynamic-Media-Windows-x64` (10,741,193 bytes)
- Diagnostic artifact: `dynamic-media-ci-diagnostics-78` (7,706 bytes)
- Both artifacts are available from the Run #78 Actions page.

**Status:** Windows x64 CI build/test/install/self-check/package path is green for commit `59874bde9dcd90f09d3f71a1d492ad8d1422126e`. This does not replace manual Windows desktop interaction, visual/DPI checks, or user acceptance testing.


## 2026-12-13 — Windows Runs #114, #115, #119: vcpkg manifest / transitive target repair

- **Run #114** ([48813786971](https://github.com/dvs-studio/dynamic-media/actions/runs/48813786971), commit `4616a46d900c140a3cc2d46695c0d36b8d28e43f`): failed in vcpkg dependency installation before C compilation began. Pinned `kubazip:x64-windows@0.3.7` failed SHA-512 verification against upstream tarball `v0.3.7.tar.gz`.
- **Run #115** ([49054134495](https://github.com/dvs-studio/dynamic-media/actions/runs/49054134495), commit `16dd04044c9d9679eb662fc65e49b82d3333e8a7`): updating `builtin-baseline` to `504152f3f2a9fc3290c4214d05ff641be2c9b4c1` and pinning `kubazip 0.3.15#1` resolved kubazip installation, but `assimp 6.0.4#2` failed configure because Minizip 1.4 in the newer baseline removed/changed the `unofficial::minizip::minizip` target contract.
- **Run #119** ([49054416327](https://github.com/dvs-studio/dynamic-media/actions/runs/49054416327), commit `09a0d7ccca8cbfaef0ff397810142371c3a28705`): added explicit `minizip 1.3.1#1` override alongside `assimp 6.0.4#2`, `ffmpeg 8.1.1#1`, `giflib 6.1.3`, `libpng 1.6.58`, `libwebp 1.6.0#2`, `sqlite3 3.53.1#2`, and `kubazip 0.3.15#1` in `vcpkg.json`. Queued / awaiting terminal Windows verification.

### Subsequent local native bug-fix pass (pending Windows push CI)

- Applied targeted C17 reliability and Win32 interaction fixes across `dm_theme.c`, `dm_bone_presenter.c`, `dm_model_thumb.c`, `dm_thumb_provider.c`, `dm_audio_preview.c`, `dm_dialogs.c`, and `dm_main.c` plus regression tests in `tests/test_settings_and_layout.c` and `tests/test_model_geometry.c`.
- Verified pure-C17 suites (`test_paths_and_formats`, `test_navigation_quicklook`, `test_settings_and_layout`) and standalone C17 compilation of pure modules on Linux with GCC `-std=c17 -Wall -Wextra -Werror -Wshadow -pedantic-errors` under both `-fsanitize=address,undefined` and `-O2 -DNDEBUG`. Full Windows MSVC x64 + vcpkg + 6/6 CTest + `--self-check` + portable ZIP verification remains pending GitHub push CI.

## 2026-12-16 presenter build checks

The offline viewer package check now verifies the bundled Three.js r149 loader family (FBX, BVH, glTF, OBJ/MTL, STL, PLY, 3DS, LWO and Draco), Turntable and Action Framing controls, no CDN references, and the single executable application script. The other script tags are inert Base64 dependency containers and are excluded from the app-script check; every embedded JavaScript dependency payload is separately decoded and passed through Node syntax checking, while the Draco WASM payload is size-checked. Interactive GPU/WebGL rendering and real-world texture/animation-file coverage still require manual validation after the Windows build.
