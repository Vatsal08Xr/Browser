#include "Settings.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>

namespace Settings {

namespace {

SearchEngine g_engine = SearchEngine::DuckDuckGo;
bool g_darkMode = true;
bool g_adBlockEnabled = true;
StartupMode g_startupMode = StartupMode::NewTab;
std::wstring g_startupUrl = L"https://duckduckgo.com";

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

bool IsDarkMode() { return g_darkMode; }
void SetDarkMode(bool dark) { g_darkMode = dark; }

bool IsAdBlockEnabled() { return g_adBlockEnabled; }
void SetAdBlockEnabled(bool enabled) { g_adBlockEnabled = enabled; }

StartupMode GetStartupMode() { return g_startupMode; }
void SetStartupMode(StartupMode mode) { g_startupMode = mode; }
const std::wstring& GetStartupUrl() { return g_startupUrl; }
void SetStartupUrl(const std::wstring& url) { g_startupUrl = url; }

void Load() {
    std::ifstream file(WideToUtf8(GetSettingsFilePath()), std::ios::binary);
    if (!file.is_open()) {
        g_engine = SearchEngine::DuckDuckGo;
        g_darkMode = true;
        g_adBlockEnabled = true;
        g_startupMode = StartupMode::NewTab;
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

    g_darkMode = (json.find("\"darkMode\": false") == std::string::npos);
    g_adBlockEnabled = (json.find("\"adBlock\": false") == std::string::npos);

    if (json.find("\"startupMode\": \"continue\"") != std::string::npos) {
        g_startupMode = StartupMode::ContinueSession;
    } else if (json.find("\"startupMode\": \"url\"") != std::string::npos) {
        g_startupMode = StartupMode::SpecificUrl;
    } else {
        g_startupMode = StartupMode::NewTab;
    }

    size_t uPos = json.find("\"startupUrl\"");
    if (uPos != std::string::npos) {
        size_t q1 = json.find('"', json.find(':', uPos) + 1);
        size_t q2 = (q1 != std::string::npos) ? json.find('"', q1 + 1) : std::string::npos;
        if (q1 != std::string::npos && q2 != std::string::npos) {
            std::string u8 = json.substr(q1 + 1, q2 - q1 - 1);
            int len = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, nullptr, 0);
            if (len > 1) {
                std::wstring w(len - 1, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, w.data(), len);
                g_startupUrl = w;
            }
        }
    }
}

bool Save() {
    std::ofstream file(WideToUtf8(GetSettingsFilePath()), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;
    const char* modeStr = (g_startupMode == StartupMode::ContinueSession) ? "continue"
                        : (g_startupMode == StartupMode::SpecificUrl) ? "url" : "newtab";
    file << "{\n"
         << "  \"searchEngine\": \"" << WideToUtf8(GetSearchEngineName()) << "\",\n"
         << "  \"darkMode\": " << (g_darkMode ? "true" : "false") << ",\n"
         << "  \"adBlock\": " << (g_adBlockEnabled ? "true" : "false") << ",\n"
         << "  \"startupMode\": \"" << modeStr << "\",\n"
         << "  \"startupUrl\": \"" << WideToUtf8(g_startupUrl) << "\"\n"
         << "}\n";
    return true;
}

} // namespace Settings
