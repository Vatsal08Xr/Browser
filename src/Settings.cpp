#include "Settings.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>

namespace Settings {

namespace {

SearchEngine g_engine = SearchEngine::DuckDuckGo;

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string out(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring GetSettingsFilePath() {
    wchar_t localAppData[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
    std::wstring dir = std::wstring(localAppData) + L"\\SearchBrowser";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.json";
}

} // namespace

SearchEngine GetSearchEngine() {
    return g_engine;
}

void SetSearchEngine(SearchEngine engine) {
    g_engine = engine;
}

std::wstring GetSearchUrlPrefix() {
    switch (g_engine) {
        case SearchEngine::Google: return L"https://www.google.com/search?q=";
        case SearchEngine::Bing:   return L"https://www.bing.com/search?q=";
        default:                   return L"https://duckduckgo.com/?q=";
    }
}

std::wstring GetSearchEngineName() {
    switch (g_engine) {
        case SearchEngine::Google: return L"google";
        case SearchEngine::Bing:   return L"bing";
        default:                   return L"duckduckgo";
    }
}

void Load() {
    std::ifstream file(WideToUtf8(GetSettingsFilePath()), std::ios::binary);
    if (!file.is_open()) {
        g_engine = SearchEngine::DuckDuckGo;
        return;
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();

    if (json.find("\"google\"") != std::string::npos) {
        g_engine = SearchEngine::Google;
    } else if (json.find("\"bing\"") != std::string::npos) {
        g_engine = SearchEngine::Bing;
    } else {
        g_engine = SearchEngine::DuckDuckGo;
    }
}

bool Save() {
    std::ofstream file(WideToUtf8(GetSettingsFilePath()), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;
    file << "{\n  \"searchEngine\": \"" << WideToUtf8(GetSearchEngineName()) << "\"\n}\n";
    return true;
}

} // namespace Settings
