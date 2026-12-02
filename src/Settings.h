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

void Load();
bool Save();

} // namespace Settings
