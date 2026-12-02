#pragma once

#include <string>

namespace Settings {

enum class SearchEngine {
    DuckDuckGo = 0,
    Google = 1,
    Bing = 2
};

SearchEngine GetSearchEngine();
void SetSearchEngine(SearchEngine engine);
std::wstring GetSearchUrlPrefix();
std::wstring GetSearchEngineName();

bool IsDarkMode();
void SetDarkMode(bool dark);

bool IsAdBlockEnabled();
void SetAdBlockEnabled(bool enabled);

void Load();
bool Save();

} // namespace Settings
