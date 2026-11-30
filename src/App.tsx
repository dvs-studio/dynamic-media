/**
 * @license
 * SPDX-License-Identifier: Apache-2.0
 */

import {useMemo, useState} from 'react';
import {
  Check,
  Copy,
  Database,
  FolderOpen,
  GitBranch,
  Layers,
  PackageCheck,
  Terminal,
  Trash2,
} from 'lucide-react';

interface PipelineStage {
  id: string;
  phase: 'setup' | 'build' | 'package';
  title: string;
  command: string;
  detail: string;
}

interface DemoBookmark {
  id: number;
  name: string;
  path: string;
  mediaCount: number;
  cacheBytes: number;
  thumbs: number;
}

const PIPELINE_STAGES: PipelineStage[] = [
  {
    id: 'msvc-cmake',
    phase: 'setup',
    title: '01. MSVC x64, CMake & Ninja Toolchain',
    command: 'ilammy/msvc-dev-cmd@v1 (x64) + lukka/get-cmake@latest',
    detail:
      'Configures MSVC x64 compiler tools (cl, link, dumpbin), CMake 3.21+, and Ninja on windows-latest.',
  },
  {
    id: 'vcpkg-baseline',
    phase: 'setup',
    title: '02. vcpkg Baseline & Binary Cache',
    command: 'git -C $env:VCPKG_ROOT cat-file -e "$baseline^{commit}"',
    detail:
      'Verifies pinned builtin-baseline (b4097dd14b05a86289e1eaa20387e09d16c7bb36) and restores .vcpkg-cache via actions/cache@v4.',
  },
  {
    id: 'cmake-configure',
    phase: 'build',
    title: '03. Strict C17 Configure (Ninja + MSVC)',
    command:
      'cmake -S . -B build -G Ninja -DCMAKE_MAKE_PROGRAM=ninja -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON',
    detail:
      'Cleans stale build caches, enforces ISO C17 (LANGUAGES C, /std:c17) with zero C++ fallback, and resolves FFmpeg, libwebp, giflib, libpng, and sqlite3.',
  },
  {
    id: 'cmake-build',
    phase: 'build',
    title: '04. Release Parallel Compile',
    command: 'cmake --build build --parallel',
    detail:
      'Compiles dm_core static library, Win32 DynamicMedia.exe GUI with PerMonitorV2 manifest, and five Release-safe CTest binaries.',
  },
  {
    id: 'ctest',
    phase: 'build',
    title: '05. Automated CTest Verification',
    command: 'ctest --test-dir build --output-on-failure',
    detail:
      'Executes test_paths_and_formats, test_navigation_quicklook, test_settings_and_layout, test_db_and_xcache, and test_decoder_smoke (APNG, WebP, GIF, JPEG/BMP/TIFF, WAV waveform, folder-local .Xcache, DJV/Everything) with vcpkg DLLs on PATH.',
  },
  {
    id: 'install-verify',
    phase: 'package',
    title: '06. Install, DLL Audit & Isolated Self-Check',
    command: 'dumpbin /dependents package\\DynamicMedia.exe && package\\DynamicMedia.exe --self-check',
    detail:
      'Installs MSVC CRT, FFmpeg/decoder/SQLite3 DLLs, and resources/defaults.ini, then runs --self-check under an isolated System32 PATH.',
  },
  {
    id: 'zip-artifact',
    phase: 'package',
    title: '07. Portable ZIP Artifact Upload',
    command: 'Compress-Archive -Path package\\* -DestinationPath Dynamic-Media-Windows-x64.zip',
    detail:
      'Uploads Dynamic-Media-Windows-x64 artifact (14-day retention) ready to extract and run on any clean Windows x64 machine.',
  },
];

const INITIAL_BOOKMARKS: DemoBookmark[] = [
  {
    id: 1,
    name: 'Character Renders',
    path: 'D:\\Studio\\ProjectAtlas\\Renders',
    mediaCount: 48,
    cacheBytes: 4_820_480,
    thumbs: 48,
  },
  {
    id: 2,
    name: 'UI Motion WebP',
    path: 'D:\\Studio\\ProjectAtlas\\Animations',
    mediaCount: 31,
    cacheBytes: 2_910_208,
    thumbs: 31,
  },
  {
    id: 3,
    name: 'Cutscene Captures',
    path: 'E:\\Captures\\Trailer_v4',
    mediaCount: 19,
    cacheBytes: 2_194_432,
    thumbs: 19,
  },
];

const DEPENDENCIES = [
  {port: 'ffmpeg', features: 'avcodec, avformat, swscale, swresample, zlib', target: '${FFMPEG_LIBRARIES}', role: 'Video, APNG, JPEG/BMP/TIFF & audio waveform decode'},
  {port: 'libwebp', features: 'default (libwebpmux, nearlossless, simd)', target: 'WebP::webp, WebP::webpdemux', role: 'Static & animated WebP playback'},
  {port: 'giflib', features: 'default', target: 'GIF::GIF', role: 'GIF frame & disposal compositing'},
  {port: 'libpng', features: 'default (+ zlib)', target: 'PNG::PNG', role: 'PNG RGBA/BGRA decode & smoke tests'},
  {port: 'sqlite3', features: 'default', target: 'unofficial::sqlite3::sqlite3', role: 'Folder-local hidden .Xcache & bookmarks store'},
];

const ACCEPTANCE_ROWS = [
  {id: 1, item: 'Workflow file exists at .github/workflows/windows-build.yml', state: 'Ready in repo'},
  {id: 2, item: 'Targets windows-latest x64 runner', state: 'Configured'},
  {id: 3, item: 'Configures MSVC x64 developer environment', state: 'Configured'},
  {id: 4, item: 'Resolves real vcpkg dependencies with pinned baseline', state: 'Configured'},
  {id: 5, item: 'Compiles strict C17 Win32 application (no C++ fallback)', state: 'Configured'},
  {id: 6, item: 'Executes CTest automated unit & decoder smoke suite', state: 'Configured'},
  {id: 7, item: 'Installs clean package directory with defaults.ini & docs', state: 'Configured'},
  {id: 8, item: 'Bundles FFmpeg, WebP, GIF, PNG, SQLite3 & CRT DLLs', state: 'Configured'},
  {id: 9, item: 'Verifies isolated System32 self-check & nonempty ZIP', state: 'Configured'},
  {id: 10, item: 'Publishes Dynamic-Media-Windows-x64 GitHub artifact', state: 'Configured'},
  {id: 11, item: 'Maintenance rules documented in AGENTS.md & docs/*', state: 'Ready in repo'},
  {id: 12, item: 'Run #32 green on 457cd4f; re-verify post-#32 features on push', state: 'Awaiting push'},
];

export default function App() {
  const [githubUser, setGithubUser] = useState('your-username');
  const [repoName, setRepoName] = useState('dynamic-media');
  const [branch, setBranch] = useState<'main' | 'master' | 'develop'>('main');
  const [copiedId, setCopiedId] = useState<string | null>(null);
  const [phaseFilter, setPhaseFilter] = useState<'all' | 'setup' | 'build' | 'package'>('all');
  const [bookmarks, setBookmarks] = useState<DemoBookmark[]>(INITIAL_BOOKMARKS);
  const [newFolderInput, setNewFolderInput] = useState('');

  const gitSetupScript = useMemo(() => {
    const cleanUser = githubUser.trim() || 'your-username';
    const cleanRepo = repoName.trim() || 'dynamic-media';
    return [
      `git init -b ${branch}`,
      `git add .`,
      `git commit -m "feat: Dynamic Media C17 Windows x64 build and CI pipeline"`,
      `git remote add origin https://github.com/${cleanUser}/${cleanRepo}.git`,
      `git push -u origin ${branch}`,
    ].join('\n');
  }, [githubUser, repoName, branch]);

  const filteredStages = useMemo(() => {
    if (phaseFilter === 'all') return PIPELINE_STAGES;
    return PIPELINE_STAGES.filter((s) => s.phase === phaseFilter);
  }, [phaseFilter]);

  const totalThumbs = useMemo(
    () => bookmarks.reduce((acc, b) => acc + b.thumbs, 0),
    [bookmarks],
  );
  const totalCacheMb = useMemo(
    () => (bookmarks.reduce((acc, b) => acc + b.cacheBytes, 0) / (1024 * 1024)).toFixed(2),
    [bookmarks],
  );

  const handleCopy = async (id: string, text: string) => {
    try {
      await navigator.clipboard.writeText(text);
      setCopiedId(id);
      window.setTimeout(() => setCopiedId((curr) => (curr === id ? null : curr)), 1800);
    } catch {
      setCopiedId(null);
    }
  };

  const handleAddDemoBookmark = (e: React.FormEvent) => {
    e.preventDefault();
    const raw = newFolderInput.trim();
    if (!raw) return;
    const segments = raw.split(/[\\/]/).filter(Boolean);
    const display = segments[segments.length - 1] || raw;
    setBookmarks((prev) => [
      {
        id: Date.now(),
        name: display,
        path: raw,
        mediaCount: 12,
        cacheBytes: 1_240_000,
        thumbs: 12,
      },
      ...prev,
    ]);
    setNewFolderInput('');
  };

  const handleClearDemoCache = () => {
    setBookmarks((prev) => prev.map((b) => ({...b, cacheBytes: 0, thumbs: 0})));
  };

  const handleRestoreDemoCache = () => {
    setBookmarks(INITIAL_BOOKMARKS);
  };

  return (
    <div className="min-h-screen bg-slate-950 text-slate-100">
      {/* Top Bar Contract: Brand wordmark — 4 nav links — 1 primary CTA */}
      <header className="sticky top-0 z-30 border-b border-slate-800 bg-slate-950/95 backdrop-blur-sm">
        <div className="mx-auto flex max-w-6xl items-center justify-between gap-8 px-6 py-4">
          <a
            href="#top"
            className="text-lg font-bold tracking-tight text-slate-100 whitespace-nowrap shrink-0"
          >
            Dynamic Media
          </a>

          <nav className="hidden md:flex items-center gap-6 text-sm font-medium text-slate-400">
            <a
              href="#github-export"
              className="hover:text-slate-100 transition-colors whitespace-nowrap shrink-0"
            >
              GitHub Export
            </a>
            <a
              href="#ci-pipeline"
              className="hover:text-slate-100 transition-colors whitespace-nowrap shrink-0"
            >
              CI Pipeline
            </a>
            <a
              href="#xcache-architecture"
              className="hover:text-slate-100 transition-colors whitespace-nowrap shrink-0"
            >
              Bookmarks &amp; Cache
            </a>
            <a
              href="#acceptance"
              className="hover:text-slate-100 transition-colors whitespace-nowrap shrink-0"
            >
              Acceptance
            </a>
          </nav>

          <button
            type="button"
            onClick={() => handleCopy('header-git', gitSetupScript)}
            className="inline-flex items-center gap-2 rounded-lg bg-blue-600 px-4 py-2 text-xs font-semibold text-white hover:bg-blue-500 transition-colors whitespace-nowrap shrink-0 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-blue-400"
          >
            {copiedId === 'header-git' ? (
              <>
                <Check className="h-3.5 w-3.5" aria-hidden="true" />
                <span>Copied Git Setup</span>
              </>
            ) : (
              <>
                <Copy className="h-3.5 w-3.5" aria-hidden="true" />
                <span>Copy Git Setup</span>
              </>
            )}
          </button>
        </div>
      </header>

      <main id="top" className="mx-auto max-w-6xl px-6 py-10 space-y-14">
        {/* Hero Overview */}
        <section className="grid gap-8 lg:grid-cols-12 items-stretch">
          <div className="lg:col-span-7 flex flex-col justify-between space-y-6">
            <div className="space-y-4">
              <p className="text-xs font-medium text-slate-400">
                Windows x64 Native C17 Workspace
                <span className="mx-2 text-slate-600" aria-hidden="true">·</span>
                FFmpeg + WebP + GIF + PNG + Audio VU
                <span className="mx-2 text-slate-600" aria-hidden="true">·</span>
                Hidden .Xcache
              </p>
              <h1 className="text-3xl sm:text-4xl font-bold tracking-tight text-slate-100 [text-wrap:balance]">
                Low-lag live media inspection with automated Windows x64 GitHub releases.
              </h1>
              <p className="max-w-2xl text-base leading-relaxed text-slate-300">
                The full C17 desktop codebase, <code className="font-mono text-slate-200">CMakeLists.txt</code>,{' '}
                <code className="font-mono text-slate-200">vcpkg.json</code>, CTest suite, Explorer shell integration,
                and <code className="font-mono text-slate-200">.github/workflows/windows-build.yml</code> are ready in
                this repository. Push to GitHub to trigger the automated Windows x64 build and download{' '}
                <code className="font-mono text-slate-200">Dynamic-Media-Windows-x64.zip</code>.
              </p>
            </div>

            <div className="grid grid-cols-2 sm:grid-cols-4 gap-4 border-t border-slate-800 pt-6">
              <div>
                <div className="text-xs text-slate-400">C Standard</div>
                <div className="mt-1 font-mono text-lg font-semibold text-slate-100">ISO C17</div>
              </div>
              <div>
                <div className="text-xs text-slate-400">Live Watch</div>
                <div className="mt-1 font-mono text-lg font-semibold text-slate-100">Win32 Async</div>
              </div>
              <div>
                <div className="text-xs text-slate-400">Thumbnail Store</div>
                <div className="mt-1 font-mono text-lg font-semibold text-slate-100">SQLite .xcache</div>
              </div>
              <div>
                <div className="text-xs text-slate-400">CI Artifact</div>
                <div className="mt-1 font-mono text-lg font-semibold text-slate-100">Portable x64</div>
              </div>
            </div>
          </div>

          <div className="lg:col-span-5 rounded-xl border border-slate-800 bg-slate-900 p-6 flex flex-col justify-between space-y-5">
            <div className="space-y-1">
              <h2 className="text-base font-semibold text-slate-100">Included Native Capabilities</h2>
              <p className="text-xs text-slate-400">
                Built directly into <code className="font-mono">DynamicMedia.exe</code>
              </p>
            </div>

            <ul className="space-y-3.5 text-sm text-slate-300">
              <li className="flex items-start gap-3">
                <FolderOpen className="mt-0.5 h-4 w-4 text-blue-400 shrink-0" aria-hidden="true" />
                <span>
                  <strong className="font-medium text-slate-100">Bookmarks Homepage</strong> — Launch directly into
                  pinned project folders with item counts and instant open.
                </span>
              </li>
              <li className="flex items-start gap-3">
                <Terminal className="mt-0.5 h-4 w-4 text-blue-400 shrink-0" aria-hidden="true" />
                <span>
                  <strong className="font-medium text-slate-100">Windows Explorer Context Menu</strong> — User-scoped{' '}
                  <code className="font-mono text-xs text-slate-200">HKCU</code> verb adds{' '}
                  <em>Bookmark in Dynamic Media</em> to <code className="font-mono text-xs text-slate-200">explorer.exe</code>{' '}
                  with no UAC prompt.
                </span>
              </li>
              <li className="flex items-start gap-3">
                <Layers className="mt-0.5 h-4 w-4 text-blue-400 shrink-0" aria-hidden="true" />
                <span>
                  <strong className="font-medium text-slate-100">Live 5s Silent Previews &amp; Audio VU</strong> —{' '}
                  Videos, APNG, WebP, GIF, JPEG/BMP/TIFF, and non-baked audio waveform/VU cards with optional QuickLook,
                  Browse Location, DJV, and Everything Search.
                </span>
              </li>
              <li className="flex items-start gap-3">
                <Database className="mt-0.5 h-4 w-4 text-blue-400 shrink-0" aria-hidden="true" />
                <span>
                  <strong className="font-medium text-slate-100">Folder-Local Hidden .Xcache</strong> — Skips unchanged
                  folders, bakes incremental entries with cancelable loading banner, falls back cleanly on read-only
                  media, and purges without touching bookmarks.
                </span>
              </li>
            </ul>
          </div>
        </section>

        {/* Section 1: GitHub Export & .git Setup */}
        <section id="github-export" className="border-t border-slate-800 pt-10 space-y-6">
          <div className="flex flex-col sm:flex-row sm:items-end justify-between gap-4">
            <div className="space-y-1">
              <h2 className="text-xl font-semibold text-slate-100">01. Create .git &amp; Push to GitHub</h2>
              <p className="text-sm text-slate-400">
                Customize your GitHub repository details below, run these commands in the exported project folder, and
                GitHub Actions will immediately compile and test the Windows x64 release.
              </p>
            </div>
            <div className="text-xs font-mono text-slate-400 whitespace-nowrap">
              Workflow trigger: push / pull_request / workflow_dispatch
            </div>
          </div>

          <div className="grid gap-6 lg:grid-cols-12">
            <div className="lg:col-span-5 rounded-xl border border-slate-800 bg-slate-900 p-5 space-y-4">
              <div>
                <label htmlFor="gh-user" className="block text-xs font-medium text-slate-300 mb-1.5">
                  GitHub Username or Organization
                </label>
                <input
                  id="gh-user"
                  type="text"
                  value={githubUser}
                  onChange={(e) => setGithubUser(e.target.value)}
                  className="w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 focus:border-blue-500 focus:outline-none"
                  placeholder="your-username"
                />
              </div>

              <div>
                <label htmlFor="gh-repo" className="block text-xs font-medium text-slate-300 mb-1.5">
                  Repository Name
                </label>
                <input
                  id="gh-repo"
                  type="text"
                  value={repoName}
                  onChange={(e) => setRepoName(e.target.value)}
                  className="w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 focus:border-blue-500 focus:outline-none"
                  placeholder="dynamic-media"
                />
              </div>

              <div>
                <span className="block text-xs font-medium text-slate-300 mb-1.5">Target Branch</span>
                <div className="inline-flex rounded-lg bg-slate-950 p-1 border border-slate-800">
                  {(['main', 'master', 'develop'] as const).map((b) => (
                    <button
                      key={b}
                      type="button"
                      onClick={() => setBranch(b)}
                      className={`px-3 py-1.5 font-mono text-xs rounded-md transition-colors whitespace-nowrap shrink-0 ${
                        branch === b
                          ? 'bg-slate-800 text-slate-100 font-medium'
                          : 'text-slate-400 hover:text-slate-200'
                      }`}
                    >
                      {b}
                    </button>
                  ))}
                </div>
              </div>
            </div>

            <div className="lg:col-span-7 rounded-xl border border-slate-800 bg-slate-900 p-5 flex flex-col justify-between space-y-4">
              <div className="flex items-center justify-between gap-4">
                <div className="flex items-center gap-2 text-xs font-medium text-slate-300">
                  <GitBranch className="h-4 w-4 text-blue-400" aria-hidden="true" />
                  <span>Terminal Commands (Repository Root)</span>
                </div>
                <button
                  type="button"
                  onClick={() => handleCopy('git-box', gitSetupScript)}
                  className="inline-flex items-center gap-1.5 rounded-md border border-slate-700 bg-slate-950 px-3 py-1.5 text-xs font-medium text-slate-200 hover:border-slate-500 transition-colors whitespace-nowrap shrink-0"
                >
                  {copiedId === 'git-box' ? (
                    <>
                      <Check className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
                      <span>Copied</span>
                    </>
                  ) : (
                    <>
                      <Copy className="h-3.5 w-3.5" aria-hidden="true" />
                      <span>Copy Script</span>
                    </>
                  )}
                </button>
              </div>

              <pre className="overflow-x-auto rounded-lg border border-slate-800 bg-slate-950 p-4 font-mono text-xs leading-6 text-slate-200">
                {gitSetupScript}
              </pre>

              <p className="text-xs text-slate-400">
                Agentic handover rules for subsequent AI updates are stored in{' '}
                <code className="font-mono text-slate-300">AGENTS.md</code> and{' '}
                <code className="font-mono text-slate-300">docs/AI_HANDOVER.md</code>.
              </p>
            </div>
          </div>
        </section>

        {/* Section 2: Windows CI/CD Pipeline & Dependencies */}
        <section id="ci-pipeline" className="border-t border-slate-800 pt-10 space-y-6">
          <div className="flex flex-col sm:flex-row sm:items-center justify-between gap-4">
            <div className="space-y-1">
              <h2 className="text-xl font-semibold text-slate-100">02. Windows x64 CI/CD Pipeline</h2>
              <p className="text-sm text-slate-400">
                Filter the workflow stages implemented in{' '}
                <code className="font-mono text-slate-300">.github/workflows/windows-build.yml</code>.
              </p>
            </div>

            <div className="inline-flex items-center gap-1 rounded-lg border border-slate-800 bg-slate-900 p-1 self-start">
              {(['all', 'setup', 'build', 'package'] as const).map((phase) => (
                <button
                  key={phase}
                  type="button"
                  onClick={() => setPhaseFilter(phase)}
                  className={`px-3 py-1.5 text-xs font-medium rounded-md capitalize transition-colors whitespace-nowrap shrink-0 ${
                    phaseFilter === phase
                      ? 'bg-blue-600 text-white'
                      : 'text-slate-400 hover:text-slate-100'
                  }`}
                >
                  {phase === 'all' ? 'All Stages' : phase}
                </button>
              ))}
            </div>
          </div>

          <div className="divide-y divide-slate-800 rounded-xl border border-slate-800 bg-slate-900">
            {filteredStages.map((stage) => (
              <div key={stage.id} className="p-5 space-y-2">
                <div className="flex flex-col sm:flex-row sm:items-center justify-between gap-2">
                  <h3 className="text-sm font-semibold text-slate-100">{stage.title}</h3>
                  <span className="font-mono text-xs text-slate-400 capitalize">{stage.phase} stage</span>
                </div>
                <p className="text-sm text-slate-300">{stage.detail}</p>
                <div className="overflow-x-auto rounded-md border border-slate-800 bg-slate-950 px-3 py-2 font-mono text-xs text-blue-300">
                  {stage.command}
                </div>
              </div>
            ))}
          </div>

          {/* vcpkg Dependency Table */}
          <div className="space-y-3">
            <h3 className="text-base font-semibold text-slate-100">
              Bundled x64 Dependencies (<code className="font-mono text-sm">vcpkg.json</code>)
            </h3>
            <div className="overflow-x-auto rounded-xl border border-slate-800 bg-slate-900">
              <table className="w-full text-left text-sm">
                <thead className="border-b border-slate-800 text-xs text-slate-400">
                  <tr>
                    <th className="px-4 py-3 font-medium">Port</th>
                    <th className="px-4 py-3 font-medium">Features</th>
                    <th className="px-4 py-3 font-medium">CMake Target</th>
                    <th className="px-4 py-3 font-medium">Runtime Role</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-slate-800/80">
                  {DEPENDENCIES.map((dep) => (
                    <tr key={dep.port} className="hover:bg-slate-800/40 transition-colors">
                      <td className="px-4 py-3 font-mono text-xs font-semibold text-slate-100">{dep.port}</td>
                      <td className="px-4 py-3 font-mono text-xs text-slate-300">{dep.features}</td>
                      <td className="px-4 py-3 font-mono text-xs text-blue-300">{dep.target}</td>
                      <td className="px-4 py-3 text-xs text-slate-300">{dep.role}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </div>
        </section>

        {/* Section 3: Interactive Bookmarks & .xcache Schema Preview */}
        <section id="xcache-architecture" className="border-t border-slate-800 pt-10 space-y-6">
          <div className="flex flex-col sm:flex-row sm:items-end justify-between gap-4">
            <div className="space-y-1">
              <h2 className="text-xl font-semibold text-slate-100">
                03. Bookmarks Homepage &amp; <code className="font-mono">.xcache</code> Database Model
              </h2>
              <p className="text-sm text-slate-400">
                Interactive simulation of the native SQLite <code className="font-mono text-slate-300">xcache.db</code>{' '}
                bookmark list and disk-recovery purge behavior.
              </p>
            </div>
            <div className="font-mono text-xs text-slate-300">
              {totalThumbs} cached thumbnails · {totalCacheMb} MB
            </div>
          </div>

          <div className="flex flex-col sm:flex-row gap-3">
            <form onSubmit={handleAddDemoBookmark} className="flex flex-1 gap-2">
              <input
                type="text"
                value={newFolderInput}
                onChange={(e) => setNewFolderInput(e.target.value)}
                placeholder="Simulate Explorer --bookmark path (e.g. D:\Assets\Sprites)"
                className="flex-1 rounded-lg border border-slate-700 bg-slate-900 px-3 py-2 font-mono text-xs text-slate-100 placeholder:text-slate-500 focus:border-blue-500 focus:outline-none"
              />
              <button
                type="submit"
                className="rounded-lg bg-blue-600 px-4 py-2 text-xs font-semibold text-white hover:bg-blue-500 transition-colors whitespace-nowrap shrink-0"
              >
                Pin Folder
              </button>
            </form>

            <button
              type="button"
              onClick={totalThumbs > 0 ? handleClearDemoCache : handleRestoreDemoCache}
              className="inline-flex items-center justify-center gap-2 rounded-lg border border-slate-700 bg-slate-900 px-4 py-2 text-xs font-medium text-slate-200 hover:border-slate-500 transition-colors whitespace-nowrap shrink-0"
            >
              <Trash2 className="h-3.5 w-3.5 text-rose-400" aria-hidden="true" />
              <span>{totalThumbs > 0 ? 'Clear .xcache Thumbnails' : 'Restore Sample Cache'}</span>
            </button>
          </div>

          <div className="overflow-x-auto rounded-xl border border-slate-800 bg-slate-900">
            <table className="w-full text-left text-sm">
              <thead className="border-b border-slate-800 text-xs text-slate-400">
                <tr>
                  <th className="px-4 py-3 font-medium">Bookmark Name</th>
                  <th className="px-4 py-3 font-medium">Normalized Path</th>
                  <th className="px-4 py-3 font-medium text-right">Media Items</th>
                  <th className="px-4 py-3 font-medium text-right">.xcache Thumbs</th>
                  <th className="px-4 py-3 font-medium text-right">Disk Usage</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800/80">
                {bookmarks.map((bm) => (
                  <tr key={bm.id} className="hover:bg-slate-800/40 transition-colors">
                    <td className="px-4 py-3 text-xs font-semibold text-slate-100">{bm.name}</td>
                    <td className="px-4 py-3 font-mono text-xs text-slate-300">{bm.path}</td>
                    <td className="px-4 py-3 font-mono text-xs text-right text-slate-300">{bm.mediaCount}</td>
                    <td className="px-4 py-3 font-mono text-xs text-right text-slate-300">{bm.thumbs}</td>
                    <td className="px-4 py-3 font-mono text-xs text-right text-slate-300">
                      {(bm.cacheBytes / (1024 * 1024)).toFixed(2)} MB
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </section>

        {/* Section 4: 12-Point Acceptance Checklist */}
        <section id="acceptance" className="border-t border-slate-800 pt-10 space-y-6">
          <div className="flex items-center justify-between gap-4">
            <div className="space-y-1">
              <h2 className="text-xl font-semibold text-slate-100">04. Windows Build Acceptance Criteria</h2>
              <p className="text-sm text-slate-400">
                Status of all 12 mandatory release criteria across codebase, packaging, and GitHub Actions.
              </p>
            </div>
            <PackageCheck className="h-5 w-5 text-blue-400 shrink-0" aria-hidden="true" />
          </div>

          <div className="overflow-x-auto rounded-xl border border-slate-800 bg-slate-900">
            <table className="w-full text-left text-sm">
              <thead className="border-b border-slate-800 text-xs text-slate-400">
                <tr>
                  <th className="px-4 py-3 font-medium w-14">#</th>
                  <th className="px-4 py-3 font-medium">Acceptance Requirement</th>
                  <th className="px-4 py-3 font-medium text-right">Status</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800/80">
                {ACCEPTANCE_ROWS.map((row) => (
                  <tr key={row.id} className="hover:bg-slate-800/40 transition-colors">
                    <td className="px-4 py-2.5 font-mono text-xs text-slate-400">
                      {String(row.id).padStart(2, '0')}
                    </td>
                    <td className="px-4 py-2.5 text-xs text-slate-200">{row.item}</td>
                    <td
                      className={`px-4 py-2.5 font-mono text-xs text-right ${
                        row.state === 'Awaiting push' ? 'text-amber-400' : 'text-emerald-400'
                      }`}
                    >
                      {row.state}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </section>
      </main>

      <footer className="border-t border-slate-800 py-6 text-center text-xs text-slate-500">
        Dynamic Media · C17 Windows x64 Release Pipeline &amp; Setup Console
      </footer>
    </div>
  );
}
