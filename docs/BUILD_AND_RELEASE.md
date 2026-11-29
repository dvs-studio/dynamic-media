# Build and Release Guide — Dynamic Media (Windows x64)

## 1. Exporting This Repository to GitHub (`.git` Setup)

If your local download or workspace does not yet have a `.git` repository initialized, run these commands in the repository root to connect it to GitHub and trigger the Windows build workflow immediately:

```bash
# 1. Initialize git and set default branch to main
git init -b main

# 2. Stage all project files (C17 sources, CMakeLists.txt, vcpkg.json, .github/, docs/)
git add .

# 3. Create initial commit
git commit -m "feat: initial Dynamic Media C17 Windows x64 build and CI pipeline"

# 4. Create a new empty repository on GitHub, then link and push
git remote add origin https://github.com/<your-username>/dynamic-media.git
git push -u origin main
```

Every push or pull request targeting `main`, `master`, or `develop` (as well as manual `workflow_dispatch` runs) triggers `.github/workflows/windows-build.yml`.

---

## 2. GitHub Actions CI/CD Pipeline (`.github/workflows/windows-build.yml`)

The workflow runs on `windows-latest` (`x64`) and performs the following verified steps:

1. **MSVC & CMake Setup**: Initializes Visual Studio 2022 (`x64`) via `ilammy/msvc-dev-cmd@v1` and installs modern CMake via `lukka/get-cmake@latest`.
2. **vcpkg Manifest Resolution**: Uses `$env:VCPKG_INSTALLATION_ROOT`, verifies `builtin-baseline` reachability (unshallowing if needed), and caches `.vcpkg-cache` with `actions/cache@v4` keyed by `vcpkg.json`.
3. **Strict C17 Configure & Build**: Configures `CMakeLists.txt` with `x64-windows`, `BUILD_TESTING=ON`, and builds `--config Release --parallel`.
4. **Automated Tests**: Prepends `build\vcpkg_installed\x64-windows\bin` to `PATH` and executes `ctest --test-dir build -C Release --output-on-failure`.
5. **Runtime Install & Verification**:
   - Runs `cmake --install build --config Release --prefix package`.
   - Verifies `DynamicMedia.exe`, `resources/defaults.ini`, and all required FFmpeg, WebP, GIF, PNG, and SQLite3 DLLs are present.
   - Runs `dumpbin /dependents` and executes `package\DynamicMedia.exe --self-check` with `PATH` restricted to `System32` to prove zero missing DLLs on a clean Windows machine.
6. **Artifact Upload**: Compresses `package\*` into `Dynamic-Media-Windows-x64.zip` and uploads the `Dynamic-Media-Windows-x64` artifact (retained for 14 days).

---

## 3. Local Windows x64 Build Instructions

### Prerequisites
- Visual Studio 2022 (Desktop development with C++ workload, MSVC x64 toolset)
- CMake 3.21+
- Git and vcpkg (`VCPKG_ROOT` environment variable set)

### Configure, Build, Test, and Package

```powershell
cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows `
  -DBUILD_TESTING=ON `
  -DCMAKE_INSTALL_PREFIX="$PWD\package"

cmake --build build --config Release --parallel

$env:PATH = "$PWD\build\vcpkg_installed\x64-windows\bin;$env:PATH"
ctest --test-dir build -C Release --output-on-failure

cmake --install build --config Release --prefix package
```

---

## 4. Runtime Data & Windows Explorer Context Menu

- **`.xcache` Database**: Stored at `%LOCALAPPDATA%\DynamicMedia\.xcache\xcache.db` (or `./.xcache/` beside `DynamicMedia.exe` if a `portable.flag` file is placed next to the executable).
- **Clear Thumbnail Cache**: Click **Clear .xcache** in the toolbar (or run `DynamicMedia.exe --clear-cache`) to remove all cached `.dmthumb` files and vacuum `xcache.db`.
- **Explorer Context Menu**: Click **Explorer Menu: OFF** in the toolbar to write user-scoped `HKCU\Software\Classes\Directory\shell\DynamicMediaBookmark` keys (no UAC elevation required). Right-clicking any folder in `explorer.exe` then displays **Bookmark in Dynamic Media**.
