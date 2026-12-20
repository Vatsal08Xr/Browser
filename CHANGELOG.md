# Changelog

## Unreleased
- **Command Palette Expansion (Ctrl+K)**: Full searchable command palette with 19 built-in actions (new tab, dark mode, clear history, settings/history/bookmarks/read-later/downloads pages, reader mode, mute, save/remove read-later, new tab page, reopen closed tab, split view, close other tabs, zoom in/out/reset) plus every open tab as a selectable entry. `ExecuteCommand` now handles IDs 8–19; palette is scrollable to a max of 12 rows with a scrollbar indicator and scroll-into-view on arrow keys, and preserves the selected item and scroll position across filter updates (`BrowserWindow.cpp`, `BrowserWindow.h`).
- **Technical Audit & Documentation**: Created `PROJECT_AUDIT.md`, `DEVELOPMENT_ROADMAP.md`, and `PERFORMANCE_BASELINE.md`.
- **Hibernation Timer Optimization**: Adjusted hibernation timer interval from 60s to 300s (5 minutes) to reduce CPU overhead (`BrowserWindow.cpp`).
- **User Scripts Path Fix**: Updated user scripts directory from `%LOCALAPPDATA%\SearchBrowser\scripts` to `%LOCALAPPDATA%\WinterBrowser\scripts` (`Tab.cpp`).
- **Bookmark & History Schema Versioning**: Added schema version header (`$schema: 1.0`) and robust parsing to persistent JSON storage (`Storage.cpp`).
- **Tab Inline Rename**: Added double-click to rename tabs with inline `EDIT` control support (`BrowserWindow.cpp`).
- **Ad-Blocking Pattern Matching**: Replaced simple substring domain match with host-based blocking using `AdBlock::GetHostFromUrl()`; added 14 additional ad/tracker domains; supports exact and suffix-domain matching (`AdBlock.h`).
- Added `Ctrl+K` quick tab switcher in Command Palette (`BrowserWindow.cpp`).
- Added `Ctrl+Shift+R` clean reading mode (`Tab::ToggleReaderMode`).
- Bundled `GreatVibes-Regular.ttf` via `@font-face` base64 for instant offline New Tab rendering.
- Added Tab Groups, Workspaces, Multiple Profiles, Tab Hibernation, and resizable sidebar.
- Added floating `FindOverlay` with `ICoreWebView2Find` (WebView2 `1.0.4022.49`) and `PageFind.swift`-modeled fallback.
- **Tab Audio/Mute UI**: Added `Ctrl+Shift+M` keyboard shortcut to toggle mute on active tab; added "Mute Tab"/"Unmute Tab" context menu items; speaker icon rendered in tab bar using Fluent icon font (`BrowserWindow.cpp`, `Tab.cpp`, `Settings.cpp`).
- **Downloads Page Pause/Cancel**: Added "Pause" and "Cancel" buttons per download item in Downloads page; added `pause-download:` and `cancel-download:` postMessage handlers in `Tab.cpp` with storage status updates; DownloadsPage HTML updated with action buttons (`DownloadsPage.h`).
- **Read-Later Feature**: Added "Save to Read Later" and "Remove from Read Later" functionality with:
  - `Ctrl+Shift+S` keyboard shortcut to toggle read-later state on active tab
  - Context menu item "Save to Read Later"/"Remove from Read Later"
  - `search://read-later` internal page showing saved items with search and remove buttons
  - Persistent storage in `read-later.json` with schema versioning
  - Read-later items preserved across sessions via session save/load (`BrowserWindow.cpp`, `Storage.cpp`, `Tab.cpp`, `ReadLaterPage.h`)
- **Read-Later Storage**: Added `Storage::g_readLater` vector, `LoadReadLater()`/`SaveReadLater()` functions, schema versioning for read-later JSON, and `AddReadLater()`/`RemoveReadLater()`/`IsReadLater()` utilities (`Storage.cpp`, `Storage.h`)
