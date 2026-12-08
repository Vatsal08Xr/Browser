#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace Settings {

enum class SearchEngine {
    DuckDuckGo = 0,
    Google = 1,
    Bing = 2
};

enum class StartupMode {
    NewTab = 0,
    ContinueSession = 1,
    SpecificUrl = 2
};

SearchEngine GetSearchEngine();
void SetSearchEngine(SearchEngine engine);
std::wstring GetSearchUrlPrefix();
std::wstring GetSearchEngineName();

bool IsDarkMode();
void SetDarkMode(bool dark);

bool IsAdBlockEnabled();
void SetAdBlockEnabled(bool enabled);

StartupMode GetStartupMode();
void SetStartupMode(StartupMode mode);
const std::wstring& GetStartupUrl();
void SetStartupUrl(const std::wstring& url);

const std::wstring& GetUserName();
void SetUserName(const std::wstring& name);

COLORREF GetAccentColor();
void SetAccentColor(COLORREF color);
std::wstring GetAccentColorHex();
void SetAccentColorHex(const std::wstring& hex);

void GetWindowState(int& x, int& y, int& w, int& h, bool& maximized);
void SetWindowState(int x, int y, int w, int h, bool maximized);

int GetHibernateMinutes();
void SetHibernateMinutes(int minutes);

bool IsWorkspacesEnabled();
void SetWorkspacesEnabled(bool enabled);

std::wstring GetProfileDir();
std::wstring GetActiveProfile();
std::vector<std::wstring> ListProfiles();
bool CreateProfile(const std::wstring& name);
bool SwitchProfile(const std::wstring& name);
bool DeleteProfile(const std::wstring& name);
bool RenameProfile(const std::wstring& oldName, const std::wstring& newName);

struct ShortcutBinding {
    std::wstring action;
    std::wstring label;
    std::wstring keys;
};

const std::vector<ShortcutBinding>& GetShortcuts();
void SetShortcut(const std::wstring& action, const std::wstring& keys);
bool MatchesShortcut(const std::wstring& action, UINT vk, bool ctrl, bool shift, bool alt);

void Load();
bool Save();

} // namespace Settings
