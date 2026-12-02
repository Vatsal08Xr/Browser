#pragma once

#include <windows.h>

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
    .windowBg      = RGB(24, 24, 27),
    .sidebarBg     = RGB(30, 30, 34),
    .surfaceBg     = RGB(42, 42, 46),
    .activeTabBg   = RGB(48, 48, 54),
    .hoverTabBg    = RGB(38, 38, 42),
    .border        = RGB(52, 52, 58),
    .textPrimary   = RGB(244, 244, 245),
    .textSecondary = RGB(161, 161, 170),
    .accent        = RGB(96, 165, 250),
};

inline bool IsSystemDarkMode() {
    DWORD value = 1;
    DWORD size = sizeof(value);
    LSTATUS status = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",
        RRF_RT_REG_DWORD,
        nullptr,
        &value,
        &size
    );
    return (status == ERROR_SUCCESS) ? (value == 0) : false;
}

inline const Theme& CurrentTheme() {
    return IsSystemDarkMode() ? DarkTheme : LightTheme;
}

} // namespace Design
