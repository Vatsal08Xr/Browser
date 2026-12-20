# Winter Browser Roadmap

## Completed
- [x] **Minimalist UI & Design**: Unified omnibox/address/search bar, vertical tabs, collapsible & resizable sidebar, native Windows dark/light theme (`Design.h`, `BrowserWindow.cpp`).
- [x] **Core UX & Keyboard Shortcuts**: `Ctrl+L` address focus, `Ctrl+T/W` tabs, `Ctrl+K` quick tab switcher, `Ctrl+Tab` / `Ctrl+Shift+Tab` tab cycling, `Ctrl+Shift+R` clean reading mode, `Ctrl+Shift+P` command palette, `Ctrl+F` floating find in page, `Ctrl+,` settings, customizable keybindings.
- [x] **Tab Management**: Pinned tabs, Tab Groups (color-coded, collapsible, drag-and-drop, inline rename), Tab Hibernation (Memory Saver), Workspaces, Multiple Profiles.
- [x] **Performance & Privacy**: Lazy tab restoration (`Session.cpp`), network-level ad/tracker blocking (`AdBlock.h`), zero telemetry, user scripts (`scripts/*.js`).
- [x] **Internal Pages**: `search://settings`, `search://history`, `search://bookmarks`, `search://downloads`, personalized New Tab page with bundled `Great Vibes` font.
- [x] **Technical Audit & Core Reliability**: Completed P0 technical audit and core reliability fixes: optimized hibernation timer (5m), corrected user scripts path (`WinterBrowser`), added JSON schema versioning for storage, and patched tab closure session-saving edge cases.
