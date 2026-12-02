# Search for Windows

A small, fast, quiet web browser for Windows, modeled after [Search](https://github.com/driceroland/Search) for macOS.

## Architecture

Just as Search on macOS uses `WKWebView` (built into macOS) and native AppKit/SwiftUI to stay tiny (~14 MB) and fast, **Search for Windows** uses:
- **WebView2** (built into Windows 10/11) — no bundled Chromium binary.
- **Native Win32 + C++20** — zero framework bloat, minimal memory footprint, instant startup.
- **Lazy tab initialization** — background/restored tabs do not allocate a WebView2 controller until activated.

## Phase 1 (Current)
- Left sidebar with vertical tab list and single-field omnibox (`Omnibox.cpp`)
- Lazy `Tab` lifecycle (`Tab.cpp`)
- System light/dark mode detection (`Design.h`) + DWM dark titlebar
- Keyboard shortcuts:
  - `Ctrl+L`: Focus address/search bar
  - `Ctrl+T`: New tab
  - `Ctrl+W`: Close tab
  - `Ctrl+R`: Reload
  - `Ctrl+S`: Toggle sidebar
  - `Ctrl+1`–`Ctrl+9`: Switch tab
  - `Alt+Left` / `Alt+Right`: Back / Forward

## Building on Windows

Requires CMake 3.20+ and Visual Studio 2022 (MSVC) or LLVM/clang-cl:

```powershell
cmake -B build -A x64
cmake --build build --config Release
```

The resulting `build/Release/Search.exe` is a standalone, minimal native binary.
