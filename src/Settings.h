#pragma once

#include <string>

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

void GetWindowState(int& x, int& y, int& w, int& h, bool& maximized);
void SetWindowState(int x, int y, int w, int h, bool maximized);

void Load();
bool Save();

} // namespace Settings
