# DEVELOPMENT ROADMAP - Winter Browser

## Prioritised Actionable Tasks

### Status Legend
- ✅ **Newly implemented**: Coded and source-verified in current session.
- 🆗 **Previously implemented**: Already exists in codebase, verified via inspection.
- 🏗️ **Partially implemented**: Basic logic exists but requires refinement/completion.
- ⏳ **Not yet tested**: Implementation exists but behavior is unverified (source-only).

### P0 — Critical (fix broken or missing features)

| # | Task | Status | Completion Criteria |
|---|---|---|---|
| 1 | **Fix tab hibernation timer interval** | ✅ | Changed from 60s to 300s (5min) to match hibernation check frequency (`BrowserWindow.cpp`). |
| 2 | **Update user scripts path** | ✅ | Changed from `SearchBrowser\scripts` to `WinterBrowser\scripts` (`Tab.cpp`). |
| 3 | **Add schema versioning** | ✅ | `SaveBookmarks()`/`SaveHistory()` write JSON with `"$schema": "1.0"` header (`Storage.cpp`). |
| 4 | **Fix tab close / session save flow** | ✅ | `~Tab()` calls `controller_->Close()`; `BrowserWindow::SaveSession()` called on all exit paths. |

### P1 — High (polish & reliability)

| # | Task | Status | Completion Criteria |
|---|---|---|---|
| 5 | **Tab drag-and-drop / inline rename** | 🆗/✅ | Drag-and-drop (🆗 previously implemented). Inline rename (✅ newly implemented via `tabRenameBox_` subclassing). |
| 6 | **Workspaces sidebar UI** | 🆗 | Workspace switcher pill and switching logic (🆗 previously implemented and verified). |
| 7 | **Improve ad-blocking** | ✅ | Host-based matching using `AdBlock::GetHostFromUrl()` and 25 domains (✅ newly implemented). |
| 8 | **Add find-in-page persistent state** | 🆗 | `Tab::Find()` tracks matching via `lastFindQuery_` (🆗 previously implemented and verified). |

### P2 — Medium (features & UX)

| # | Task | Status | Completion Criteria |
|---|---|---|---|
| 9 | **Customizable keybindings UI** | ✅ | Shortcut matching + context menu + keyboard handlers implemented in `Settings.cpp` and `BrowserWindow.cpp`; `Ctrl+Shift+M` toggles mute. |
| 10 | **Add tab audio/mute UI** | ✅ | `IsPlayingAudio()`/`ToggleMute()` already existed; added `Ctrl+Shift+M` shortcut and "Mute Tab"/"Unmute Tab" context menu with speaker icon rendering. |
| 11 | **History page: delete entries** | ✅ | `Storage::RemoveHistory()` and HTML delete buttons already existed; `Tab.cpp` handles `remove-history:` postMessage. |
| 12 | **Downloads page: pause/cancel** | ✅ | Added "Pause"/"Cancel" buttons to `DownloadsPage.html`; `Tab.cpp` handles `pause-download:` and `cancel-download:` postMessages with storage state updates. |

### P3 — Low (nice-to-have)

| # | Task | Status | Completion Criteria |
|---|---|---|---|
| 13 | **Add "read later" / pin** | ✅ | Implemented: `readLater` flag in `SavedTab`, `search://read-later` page, `Ctrl+Shift+S` shortcut, context menu, `read-later.json` storage with schema versioning (`Session.cpp`, `Storage.cpp`, `Tab.cpp`, `ReadLaterPage.h`, `BrowserWindow.cpp`). |
| 14 | **Dark mode transition animation** | ✅ | CSS custom properties (`--bg`, `--fg`, `--surface`/`--card`, `--border`, `--muted`) with `body.light` overrides and `.22s ease` transitions (respecting `prefers-reduced-motion`) across `BookmarksPage.h`, `HistoryPage.h`, `ReadLaterPage.h`, `NewTabPage.h`, and `SettingsPage.h`. `Tab::UpdateBackgroundColor()` toggles `body.light` live on open internal pages; `Tab::Navigate()` now also handles `search://read-later`. |
| 15 | **Startup boost / lazy about:blank** | 🆗 | Previously implemented and verified via inspection: `RestoreStartupTabs()`, `InitWebViewEnvironment()`, `CreateTab()`, and `SwitchToTab()` defer `Tab::EnsureWebView()` (controller creation and navigation) for inactive/background tabs until focused or opened in Split View. |
| 16 | **Command palette full search** | ✅ | Full searchable list of 19 actions plus all tabs (`Ctrl+K`): `ExecuteCommand` handlers for every ID, scrollable 12-row viewport with scroll-into-view on arrows, selection/scroll preserved across filters (`BrowserWindow.cpp`). |

### Build, Fix & CI Infrastructure

| Item | Status | Details |
|---|---|---|
| **MinGW-w64 Release cross-compilation** | ✅ (build only) | Clean Windows x64 Release build (`Search.exe`, `WebView2Loader.dll`, bundled `.ttf` fonts) verified via Homebrew MinGW-w64 GCC 16.2.0 (`build-mingw64-release/`). Packaged locally into `dist/WinterBrowser-win-x64-mingw.zip` with `README.txt`. Not yet runtime-tested on Windows. |
| **GitHub Actions Windows x64 workflow** | 🏗️ (local only) | `.github/workflows/windows-build.yml` drafted locally (native MSVC Release x64 on `windows-latest` + MinGW-w64 cross-compile on `ubuntu-latest`, packaging and uploading both ZIP artifacts). Push blocked pending `workflow` PAT scope. |
| **Compile fixes & prefix audit** | ✅ | Fixed `g_readLater` declaration order, `Storage::UpdateDownloadStatus`, missing `ReadLaterPage.h` include, missing `Session::SavedTab::readLater` initializers, `remove-read-later:` / `cancel-download:` prefix lengths, `Storage.cpp` schema prefix/marker lengths (`16`/`11` via `constexpr std::string_view`), and marked `ComCallback.h` `Impl` as `final` (eliminates `-Wdelete-non-virtual-dtor` warnings without altering COM vtable layout). |
| **Windows runtime verification** | ⏳ | Launch packaged executable on Windows 10/11 x64 to verify WebView2 initialization, DPI scaling, fonts, Read Later, downloads, command palette, and session restore. |

## Milestone Timeline

| Milestone | Target | Deliverables |
|---|---|---|
| **M1 — Hibernation & Privacy** | Week 1-2 | Timer fixed, ad-blocking improved, schema versioning added |
| **M2 — Tab Management** | Week 3-4 | Drag-and-drop, inline rename, workspaces sidebar, audio/mute UI |
| **M3 — Search & Find** | Week 5-6 | Persistent find state, command palette, improved omnibox resolution |
| **M4 — Polish** | Week 7-8 | Keybindings UI, transition animations, startup boost, read-later feature |

## Success Metrics

- Memory reduction: hibernated tabs should show ~40% RAM reduction vs active tabs (measure via Task Manager)
- Ad-blocking: ≥95% of known ad networks blocked (subset of EasyList subset)
- Startup time: <2s from launch to first tab rendered
- No COM leaks: Verified with Application Verifier or CRT dump after 8h session
