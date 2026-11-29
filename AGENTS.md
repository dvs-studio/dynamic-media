# AGENTS.md — Dynamic Media Engineering & CI/CD Rules

This repository contains **Dynamic Media**, a native **C17 Windows x64** media workspace, alongside a web-based **GitHub Export & CI/CD Setup Console**.

## Non-Negotiable Engineering Rules

1. **Strict ISO C17**: All native code under `native/` and `tests/` must compile strictly as C17 (`/std:c17` on MSVC, `-std=c17` on GCC/Clang). Never add C++ files or `CXX` to `CMakeLists.txt`.
2. **Windows CI/CD Maintenance**: Whenever modifying `CMakeLists.txt`, `vcpkg.json`, FFmpeg/decoder integrations, `resources/`, `tests/`, or runtime DLL packaging, review and update `.github/workflows/windows-build.yml`.
3. **Mandatory Documentation Sync**: Record every significant dependency or build-system change in:
   - `docs/BUILD_AND_RELEASE.md`
   - `docs/DEPENDENCIES.md`
   - `docs/AI_CHANGELOG.md`
   - `docs/AI_HANDOVER.md`
4. **Clean Portable Packaging**: Never copy unrelated Windows system DLLs into `package/`. Verify `DynamicMedia.exe --self-check` passes with `PATH` restricted to `System32`.
5. **GitHub Export Workflow for Users**:
   - Initialize git with `git init -b main`
   - Stage and commit with `git add . && git commit -m "feat: Dynamic Media C17"`
   - Push to GitHub (`git remote add origin <repo-url> && git push -u origin main`)
   - Download `Dynamic-Media-Windows-x64.zip` from the **Actions** tab after each build.
