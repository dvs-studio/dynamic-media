# Dynamic Media Agent Instructions

These rules apply to AI coding agents, maintainers, and automated contributors working in this repository. Dynamic Media is a native Windows x64 media application written in strict ISO C17, with a separate React/Vite setup console.

## Required reading before work

Read the documents relevant to the task before editing:

- `AGENTS.md` — repository-wide rules
- `docs/AI_HANDOVER.md` — architecture, invariants, and current handover
- `docs/BUILD_AND_RELEASE.md` — local and CI build procedure
- `docs/DEPENDENCIES.md` — vcpkg ports and runtime packaging
- `docs/AI_CHANGELOG.md` — recorded implementation history
- `docs/BUILD_DIAGNOSTICS.md` — current and historical build failures (when present)

Inspect the actual source, CMake configuration, manifest, and workflow for the affected subsystem. Do not treat documentation as proof that a feature or build has been verified.

## Architecture boundaries

1. The native application under `native/` and its tests under `tests/` are strict ISO C17.
2. Keep `project(DynamicMedia ... LANGUAGES C)`, `CMAKE_C_STANDARD 17`, `CMAKE_C_STANDARD_REQUIRED ON`, and `CMAKE_C_EXTENSIONS OFF`. Do not add C++ as a fallback.
3. The `src/` React/Vite web console is a separate target; do not confuse a successful web build with a successful Windows native build.
4. Preserve the media-browser purpose: responsive file navigation, media previews, Windows shell integration, background thumbnail caching, and the SQLite-backed `.xcache` system.
5. Preserve existing cache/database contracts and user-scoped Explorer integration. Do not casually replace the storage design or widen registry changes beyond HKCU.

## Windows toolchain and generator rules

- The canonical native CI target is Windows x64 with MSVC 2022's C compiler, C17, CMake, Ninja, and the pinned vcpkg manifest/triplet.
- The workflow uses `ilammy/msvc-dev-cmd@v1` to initialize the MSVC compiler environment. The existence of `cl.exe` proves that the compiler command is available; it does not prove that CMake can discover a Visual Studio IDE installation for the Visual Studio project generator.
- Prefer the Ninja generator in CI when the workflow initializes MSVC through the developer-command environment and Ninja is on PATH. Configure with `-G Ninja`; do not request `Visual Studio 17 2022` unless the runner is explicitly verified to expose a discoverable Visual Studio instance.
- Ninja is a single-configuration generator. Set `-DCMAKE_BUILD_TYPE=Release`. Existing `cmake --build ... --config Release` and `ctest -C Release` invocations may remain for compatibility, but the active configuration is selected at configure time.
- When changing the generator, remove the old build directory first. CMake caches the selected generator and will reject reuse of a cache created with a different generator.
- Keep `VCPKG_TARGET_TRIPLET=x64-windows`, the repository's `builtin-baseline`, and all declared dependency features synchronized with CMake discovery and linking.
- Do not change compiler, dependency, or vcpkg versions to silence a CMake generator-discovery error. Diagnose the exact failing layer first.

## Required build-failure investigation

For every failed GitHub Actions run:

1. Inspect the latest run metadata, failed job, step summaries, and complete job log.
2. Record the workflow URL/run ID, commit SHA, job ID, failing step, exact diagnostic, and toolchain facts in `docs/BUILD_DIAGNOSTICS.md`.
3. Classify the failure accurately: runner setup, compiler discovery, CMake configure, dependency resolution, C compilation, linking, tests, install, runtime self-check, or artifact packaging.
4. State which downstream steps were skipped. Never call a configure failure a C compiler error if no C source compilation began.
5. Propose the smallest fix supported by the log. Distinguish a proposed fix from one applied to source/workflow and from one verified by a passing CI run.
6. Update `docs/BUILD_AND_RELEASE.md`, `docs/AI_HANDOVER.md`, `docs/DEPENDENCIES.md` when relevant, and `docs/AI_CHANGELOG.md` so the next agent receives the same accurate status.
7. After implementing a fix, run the complete native build, CTest suite, install, runtime self-check, and artifact upload. Record actual results.

## Canonical Windows build

From a clean build directory, with MSVC initialized and vcpkg available:

```powershell
if (Test-Path build) {
  Remove-Item build -Recurse -Force
}

cmake -S . -B build `
  -G Ninja `
  -DCMAKE_MAKE_PROGRAM=ninja `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DCMAKE_BUILD_TYPE=Release `
  -DBUILD_TESTING=ON `
  -DCMAKE_INSTALL_PREFIX="$PWD\package"

cmake --build build --parallel

$env:PATH = "$PWD\build\vcpkg_installed\x64-windows\bin;$env:PATH"
ctest --test-dir build --output-on-failure

cmake --install build --prefix package
```

Then verify the installed executable, required third-party DLLs, `resources/defaults.ini`, and `DynamicMedia.exe --self-check` with PATH restricted to Windows System32. Finally verify the portable ZIP artifact exists and is non-empty.

## Current CI status

The latest recorded Windows run and proposed Ninja-generator correction are documented in [docs/BUILD_DIAGNOSTICS.md](docs/BUILD_DIAGNOSTICS.md). The current evidence shows that vcpkg installed the declared dependencies, but CMake failed while trying to select the Visual Studio 2022 generator. No native C source was compiled in that run. The proposed generator change is not a verified repair until a new GitHub Actions run passes all downstream checks.

## Documentation discipline

- Update the relevant build and handover documents in the same change as significant build-system or dependency modifications.
- Keep `docs/AI_CHANGELOG.md` chronological and factual.
- Never claim successful compilation, tests, packaging, or runtime checks without corresponding logs.
- Preserve full, reproducible commands and exact paths; avoid vague instructions such as "fix the CMake setup."
