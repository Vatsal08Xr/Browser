#pragma once

#include <windows.h>
#include "Settings.h"

namespace Design {

struct Theme {
    COLORREF windowBg;
    COLORREF sidebarBg;
    COLORREF surfaceBg;
    COLORREF activeTabBg;
    COLORREF hoverTabBg;
    COLORREF border;
    COLORREF textPrimary;
    COLORREF textSecondary;
    COLORREF accent;
};

inline const Theme LightTheme = {
    .windowBg      = RGB(255, 255, 255),
    .sidebarBg     = RGB(246, 246, 247),
    .surfaceBg     = RGB(238, 238, 240),
    .activeTabBg   = RGB(255, 255, 255),
    .hoverTabBg    = RGB(232, 232, 235),
    .border        = RGB(224, 224, 228),
    .textPrimary   = RGB(24, 24, 27),
    .textSecondary = RGB(113, 113, 122),
    .accent        = RGB(59, 130, 246),
};

inline const Theme DarkTheme = {
    .windowBg      = RGB(0, 0, 0),
    .sidebarBg     = RGB(10, 10, 10),
    .surfaceBg     = RGB(26, 26, 26),
    .activeTabBg   = RGB(31, 31, 31),
    .hoverTabBg    = RGB(40, 40, 40),
    .border        = RGB(38, 38, 38),
    .textPrimary   = RGB(244, 244, 245),
    .textSecondary = RGB(161, 161, 170),
    .accent        = RGB(96, 165, 250),
};

inline bool IsSystemDarkMode() {
    return Settings::IsDarkMode();
}

inline const Theme& CurrentTheme() {
    static Theme activeTheme = DarkTheme;
    activeTheme = IsSystemDarkMode() ? DarkTheme : LightTheme;
    activeTheme.accent = Settings::GetAccentColor();
    return activeTheme;
}

} // namespace Design
