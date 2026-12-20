# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build

This is a C++/Win32 application using Microsoft WebView2. Build commands:

```bash
# From the repository root
mkdir -p build && cd build
cmake ..
cmake --build .   # or: mingw32-make
```

The binary outputs to `build/Release/Search.exe`.

To clean and rebuild:
```bash
cmake --build . --clean-first
```

## Architecture Overview

The browser is structured around these core namespaces/modules:

- **`Design`** (`Design.h`) — Theme system with `LightTheme` and `DarkTheme` color palettes. `CurrentTheme()` resolves based on system dark mode preference and user accent color.

- **`Settings`** (`Settings.h/cpp`) — Persistent user preferences: search engine (DuckDuckGo/Google/Bing), startup mode, dark mode, ad blocking, window state, accent color, profiles, shortcut bindings, hibernate timeout, workspaces enabled/disabled. Settings are stored in `profiles/settings.json`.

- **`Storage`** (`Storage.h/cpp`) — Durable data: bookmarks, browsing history, and downloads. Bookmarks and history use an `Entry` struct with url, title, and timestamp.

- **`Session`** (`Session.h/cpp`) — In-memory session state: active tab index, clean exit flag, saved/closed tabs, and workspace management (save/load/delete workspaces, list/workspace names).

- **`Tab`** (`Tab.h/cpp`) — Individual tab widget. Each tab owns a WebView2 controller (`ICoreWebView2Controller`), environment (`ICoreWebView2Environment`), and webview (`ICoreWebView2`). Supports navigation, reload, back/forward, zoom, find-in-page, reader mode, and favicon extraction.

- **`BrowserWindow`** (`BrowserWindow.h/cpp`) — Main application window. Manages tab bar, sidebar, split view, keyboard accelerators (Ctrl+L, Ctrl+T, Ctrl+W, Ctrl+K, Ctrl+Shift+R, etc.), theme application, and WebView2 environment initialization. Coordinates tab creation, closure, switching, and persistence.

- **`main.cpp`** — Entry point (`wWinMain`): sets DPI awareness, loads the custom font (GreatVibes-Regular.ttf), initializes the `BrowserWindow`, and runs the message loop.

## Common Development Tasks

- **Run a single test** — No test framework is currently configured.
- **Add/remove profiles** — Use `Settings::CreateProfile`, `SwitchProfile`, `DeleteProfile`.
- **Toggle dark mode** — `Settings::SetDarkMode(true/false)`.
- **Change search engine** — `Settings::SetSearchEngine(Settings::SearchEngine::Google)` etc.
- **Build for Windows (MinGW)** — The project uses MinGW-w64 toolchain; ensure `x86_64-w64-mingw32-gcc/g++` is available.
- **Rebuild after code changes** — `cmake --build . --clean-first` from the `build/` directory.

## Key Files to Reference

| File | Purpose |
|---|---|
| `src/Design.h` | Theme colors (Light/Dark) |
| `src/Settings.h` | User preferences enums and API |
| `src/Storage.h` | Bookmark/history/download data structures |
| `src/Session.h` | Session persistence (tabs, workspaces) |
| `src/Tab.h` | Tab lifecycle and WebView2 integration |
| `src/BrowserWindow.h` | Window and accelerator management |
| `src/CMakeLists.txt` | Build configuration (WebView2 fetch, linker deps) |
| `src/main.cpp` | Entry point and font setup |