# AI Handover Guide — Dynamic Media

## 1. Repository Layout & Dual-Target Structure

- **Native C17 Windows Application (`native/`, `resources/`, `tests/`, `CMakeLists.txt`, `vcpkg.json`)**:
  - Built and packaged on GitHub Actions (`windows-latest`, `x64`, MSVC 2022) via `.github/workflows/windows-build.yml`.
  - Produces portable artifact `Dynamic-Media-Windows-x64` (`Dynamic-Media-Windows-x64.zip`).
- **Web Setup Console (`src/`, `index.html`, `package.json`, `vite.config.ts`)**:
  - Serves on port `3000` in Google AI Studio so users have an interactive GitHub export & CI/CD reference console. Keep `npm run build` and `npm run lint` passing whenever modifying web files.

---

## 2. Critical Rules for Future AI Agents

1. **Maintain Strict C17**: Never switch `CMakeLists.txt` to `CXX` or introduce C++ headers/source files. Keep `CMAKE_C_STANDARD 17` and `LANGUAGES C`.
2. **Keep `vcpkg.json` and `CMakeLists.txt` Synchronized**:
   - Every new media codec or dependency must be verified in `microsoft/vcpkg` before adding to `vcpkg.json`.
   - Record all dependency, CMake, or packaging changes in `docs/BUILD_AND_RELEASE.md`, `docs/DEPENDENCIES.md`, `docs/AI_CHANGELOG.md`, and this file.
3. **Preserve `.xcache` & Bookmark Contracts**:
   - Do not bypass SQLite `.xcache` tracking when adding new thumbnail formats; `dm_db_clear_all_thumbnails` must always leave zero orphaned files in `.xcache/thumbs/` and zero rows in `thumbnails`.
4. **Preserve Explorer Context Menu Safety**:
   - Keep shell integration scoped to `HKEY_CURRENT_USER` (`HKCU`) so standard users do not hit UAC prompts or require elevation.
5. **Verify CI Workflow Integrity**:
   - Any change to target name (`DynamicMedia`), install paths, resources, or DLL dependencies must be reflected in `.github/workflows/windows-build.yml` and validated with a real GitHub Actions run (`DynamicMedia.exe --self-check` under isolated `System32` PATH).

---

## 3. Verification Status

- **Linux Host Checks**: Portable C17 core syntax and unit logic verified locally with `gcc -std=c17`; Web companion verified with `npm run build` and `npm run lint`.
- **Windows CI Status**: Workflow `.github/workflows/windows-build.yml` is configured and ready; push to `main` on GitHub to observe the first `windows-latest` MSVC + vcpkg CI execution (Acceptance Criterion #12).
