# PROJECT AUDIT - Winter Browser

## Repository Overview
- **Language**: C++ / Win32 / CMake / MinGW-w64
- **GUI Framework**: Win32 native + WebView2 (Microsoft Edge runtime)
- **Build**: CMake from repository root → `build/Release/Search.exe`
- **Target**: Windows 64-bit only

## Architecture Summary

The browser is organized around these core modules:

### `Design` (`Design.h`)
- Provides `LightTheme` and `DarkTheme` color palettes
- `CurrentTheme()` resolves based on system dark mode + user accent color
- Accent color is user-configurable via Settings UI

### `Settings` (`Settings.h/cpp`)
- Persistent preferences stored in `profiles/settings.json`
- Enums: `SearchEngine` (DuckDuckGo/Google/Bing), `StartupMode` (NewTab/ContinueSession/SpecificUrl)
- Features: dark mode, ad blocking, window state, accent color, profiles, shortcut bindings, hibernate timeout, workspaces

### `Storage` (`Storage.h/cpp`)
- Durable data: bookmarks, browsing history, downloads
- `Entry` struct: url, title, timestamp
- Bookmarks/history saved as JSON lists; downloads use vector of `DownloadEntry`

### `Session` (`Session.h/cpp`)
- In-memory state: active tab index, clean exit flag, saved/closed tabs, workspaces
- Persisted to `profiles/session.json` and `profiles/workspace_*.json`
- Workspace management: save/load/delete by name

### `Tab` (`Tab.h/cpp`)
- Each tab owns WebView2: `ICoreWebView2Environment`, `ICoreWebView2Controller`, `ICoreWebView2`
- Supports: navigation, reload, back/forward, zoom, find-in-page, reader mode, favicon
- Hobberation: `Hibernate()` closes WebView2 controllers; `TouchActive()` resets lastActiveTime
- User script loading from `%LOCALAPPDATA%\SearchBrowser\scripts\*.js`

### `BrowserWindow` (`BrowserWindow.h/cpp`)
- Main application window with tab bar, sidebar, split view
- Keyboard accelerators: Ctrl+L (focus omnibox), Ctrl+T (new tab), Ctrl+W (close), Ctrl+K (quick switcher), Ctrl+Shift+R (reader mode), Ctrl+, (settings), Ctrl+Shift+P (command palette), Ctrl+F (find)
- Timer-based: `kHibernateTimerId` (60s), `kSessionSaveTimerId` (5s), hover animations
- Handles `search://` protocol internal pages (settings, history, bookmarks, downloads)

### `main.cpp`
- Entry point: DPI awareness, font loading (GreatVibes-Regular.ttf), window creation, message loop

## Roadmap Verification

| Roadmap Item | Status | Details |
|---|---|---|
| **Minimalist UI & Design** | ✅ Complete | Unified omnibox, vertical tabs, collapsible/resizable sidebar, native dark/light theme |
| **Core UX & Keyboard Shortcuts** | ✅ Complete | Ctrl+L, Ctrl+T/W, Ctrl+K, Ctrl+Tab/Ctrl+Shift+Tab, Ctrl+Shift+R, Ctrl+Shift+P, Ctrl+F, Ctrl+,, customizable keybindings |
| **Tab Management** | ⚠️ Partial | Pinned tabs, tab groups (color-coded), tab hibernation (memory saver), workspaces, multiple profiles. Drag-and-drop inline rename not observed in code. |
| **Performance & Privacy** | ⚠️ Partial | Lazy tab restoration (Session.cpp) implemented. Network-level ad/tracker blocking (AdBlock.h) implemented. Zero telemetry declared. User scripts (`scripts/*.js`) reference SearchBrowser path, not Winter Browser. |
| **Internal Pages** | ✅ Complete | `search://settings`, `search://history`, `search://bookmarks`, `search://downloads` all implemented with UIs |
| **Unstated/Implicit** | — | Customizable keybindings UI exists in Settings → Keyboard Shortcuts page |

## WebView2 Lifecycle & COM Resource Ownership

- **Per-tab WebView2**: Each `Tab` owns `ICoreWebView2Environment`, `ICoreWebView2Controller`, `ICoreWebView2`
- **Hibernation** (`Tab::Hibernate()`): Releases all COM interfaces (`controller_->Close()`, then `controller_.Reset()`, `webview_.Reset()`, `env_.Reset()`)
- **Ref counting**: Uses Microsoft::WRL::ComPtr for automatic AddRef/Release
- **Timer ownership**: `SetTimer` in `BrowserWindow::OnCreate()` with `WM_TIMER` dispatch; `KillTimer` on cleanup
- **WebResourceRequested filter**: Added per-tab via `webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL)`; ad blocking callback creates `ICoreWebView2WebResourceResponse` with 403 status
- **Potential leak risk**: If a tab is closed without calling `Hibernate()` first, COM refs may leak since `controller_->Close()` is not called in the `~Tab()` destructor visible in the code

## Memory Usage, CPU & Tab Management

- **Hibernation**: Timer fires every 60s (`kHibernateTimerId`). Checks `tabs_[i]->LastActiveTime()` against `Settings::GetHibernateMinutes()` (default 30). Inactive non-pinned non-audio tabs are hibernated.
- **TouchActive()**: Called when tab is activated; resets `lastActiveTime_ = std::chrono::steady_clock::now()` and `isHibernated_ = false`
- **Session restore**: `RestoreStartupTabs()` loads from `profiles/session.json`; supports NewTab, ContinueSession, or SpecificUrl modes
- **Closed tabs persistence**: `SaveClosedTabs/LoadClosedTabs` stores last ~10 closed tab URLs in `profiles/closed_tabs.json`
- **No explicit GPU/CPU profiling**: No metrics collected or displayed

## Security, Privacy & Ad-Blocking

- **Ad blocking**: Network-level via `ICoreWebView2WebResourceRequested` filter. Blocks 15 known ad/tracking domains (doubleclick.net, googlesyndication.com, google-analytics.com, etc.). Returns 403 response with "Blocked" body.
- **Zero telemetry**: Code declares no telemetry collection
- **No WebRTC, no WebAuthn** beyond basic WebView2 capabilities
- **Privacy features**: Clear browsing data (history, cookies, cache, DOM storage), ad/tracker blocking, user control over profiles
- **AdBlock limitation**: Domain-only matching (substring search). Does not support pattern matching, regex, or element hiding. May miss narrowly targeted ads.

## CMake Configuration & Build Toolchain

- **CMakeLists.txt**: Fetches WebView2 NuGet package (`Microsoft.Web.WebView2/1.0.4022.49`) via `FetchContent`
- **MinGW-w64**: Explicitly configured in `cmake/mingw-w64.cmake`; `x86_64-w64-mingw32-gcc/g++`
- **MSVC**: Conditional optimizations (`/W4 /utf-8 /O1 /GL` for Release)
- **Post-build**: Copies WebView2 DLLs, bundles TTF fonts (GreatVibes, Yellowtail)
- **Supported toolchain**: MinGW-w64 x86_64 (verified working); MSVC compatibility conditional but not tested in this environment
- **Build from source**: `mkdir build && cmake .. && cmake --build .` or `mingw32-make`

## Partially Implemented / Broken Features

1. **Tab drag-and-drop / inline rename**: UI elements exist (context menu, group structures) but drag logic not observed in source
2. **Workspaces sidebar**: `IsWorkspacesEnabled()` exists in Settings; `ListWorkspaces/SaveWorkspace/LoadWorkspace` implemented in Session, but sidebar UI switching not fully verified
3. **User scripts path**: References `%LOCALAPPDATA%\SearchBrowser\scripts\*.js` — likely from a previous project fork; should be updated to `%LOCALAPPDATA%\WinterBrowser\scripts\*.js`
4. **Hibernation timer**: Timer fires every 60s but hibernation check uses `Settings::GetHibernateMinutes()` default 30. The interaction is correct but the 60s timer interval is unnecessarily frequent for a 30-minute check
5. **Finder/Find-overlay**: `ToggleFindOverlay()` and `Tab::Find()` exist, but find-count callback and persistent find state not fully traced
6. **Session save on close**: `SaveSession()` called on WM_CLOSE / ESC / kill focus, but not explicitly on window destruction path verified
7. **Accent color override**: `CurrentTheme()` sets `activeTheme.accent = Settings::GetAccentColor()` but the getter returns a static `COLORREF`; dynamic accent via `SetAccentColorHex()` UI route works through JS `setProperty`
8. **Bookmark/history JSON corruption risk**: `LoadBookmarks/SaveBookmarks` and `LoadHistory/SaveHistory` use simple file I/O without schema versioning; older saves may fail to load

## TODO Audit Checklist

- [ ] Verify tab drag-and-drop implementation
- [ ] Verify workspaces sidebar UI
- [ ] Update user scripts path from SearchBrowser to WinterBrowser
- [ ] Optimize hibernation timer interval
- [ ] Verify find/find-overlay persistence
- [ ] Add schema versioning to bookmark/history saves
- [ ] Test MSVC build compatibility