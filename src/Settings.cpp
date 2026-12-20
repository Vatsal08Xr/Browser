#include "Settings.h"
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace Settings {

namespace {

SearchEngine g_engine = SearchEngine::DuckDuckGo;
bool g_darkMode = true;
bool g_adBlockEnabled = true;
StartupMode g_startupMode = StartupMode::NewTab;
std::wstring g_startupUrl = L"https://duckduckgo.com";
std::wstring g_userName = L"User";
COLORREF g_accentColor = RGB(59, 130, 246);
int g_winX = CW_USEDEFAULT;
int g_winY = CW_USEDEFAULT;
int g_winW = 1280;
int g_winH = 820;
bool g_winMax = false;
int g_hibernateMinutes = 30;
bool g_workspacesEnabled = true;
std::wstring g_activeProfile;

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string out(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWideLocal(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return L"";
    std::wstring out(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    return out;
}

std::wstring GetBaseDir() {
    wchar_t localAppData[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
    std::wstring dir = std::wstring(localAppData) + L"\\SearchBrowser";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring GetProfilesRoot() {
    std::wstring dir = GetBaseDir() + L"\\profiles";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::wstring GetSettingsFilePath() {
    return GetProfileDir() + L"\\settings.json";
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

const std::wstring& GetUserName() { return g_userName; }
void SetUserName(const std::wstring& name) { g_userName = name.empty() ? L"User" : name; }

COLORREF GetAccentColor() { return g_accentColor; }
void SetAccentColor(COLORREF color) { g_accentColor = color; }

std::wstring GetAccentColorHex() {
    wchar_t buf[16];
    swprintf_s(buf, L"#%02X%02X%02X", GetRValue(g_accentColor), GetGValue(g_accentColor), GetBValue(g_accentColor));
    return buf;
}

void SetAccentColorHex(const std::wstring& hex) {
    if (hex.empty()) return;
    const wchar_t* p = (hex[0] == L'#') ? (hex.c_str() + 1) : hex.c_str();
    if (wcslen(p) != 6) return;
    unsigned long rgb = wcstoul(p, nullptr, 16);
    g_accentColor = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

void GetWindowState(int& x, int& y, int& w, int& h, bool& maximized) {
    x = g_winX; y = g_winY; w = g_winW; h = g_winH; maximized = g_winMax;
}
void SetWindowState(int x, int y, int w, int h, bool maximized) {
    g_winX = x; g_winY = y; g_winW = w; g_winH = h; g_winMax = maximized;
}

int GetHibernateMinutes() { return g_hibernateMinutes; }
void SetHibernateMinutes(int minutes) { g_hibernateMinutes = minutes; }

bool IsWorkspacesEnabled() { return g_workspacesEnabled; }
void SetWorkspacesEnabled(bool enabled) { g_workspacesEnabled = enabled; }

std::wstring GetActiveProfile() {
    if (g_activeProfile.empty()) {
        std::wstring marker = GetBaseDir() + L"\\active_profile.txt";
        std::ifstream f(WideToUtf8(marker), std::ios::binary);
        if (f.is_open()) {
            std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
            if (!s.empty()) g_activeProfile = Utf8ToWideLocal(s);
        }
        if (g_activeProfile.empty()) g_activeProfile = L"Default";
    }
    return g_activeProfile;
}

std::wstring GetProfileDir() {
    std::wstring dir = GetProfilesRoot() + L"\\" + GetActiveProfile();
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

std::vector<std::wstring> ListProfiles() {
    std::vector<std::wstring> res;
    std::wstring root = GetProfilesRoot();
    GetProfileDir(); // ensure active profile dir exists
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                res.push_back(fd.cFileName);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (res.empty()) res.push_back(L"Default");
    return res;
}

bool CreateProfile(const std::wstring& name) {
    if (name.empty()) return false;
    std::wstring dir = GetProfilesRoot() + L"\\" + name;
    CreateDirectoryW(dir.c_str(), nullptr);
    return true;
}

bool SwitchProfile(const std::wstring& name) {
    if (name.empty()) return false;
    CreateProfile(name);
    g_activeProfile = name;
    std::wstring marker = GetBaseDir() + L"\\active_profile.txt";
    std::ofstream f(WideToUtf8(marker), std::ios::binary | std::ios::trunc);
    if (f.is_open()) f << WideToUtf8(name);
    return true;
}

bool DeleteProfile(const std::wstring& name) {
    if (name.empty() || name == L"Default") return false;
    std::error_code ec;
    std::filesystem::path p = std::filesystem::path(GetProfilesRoot()) / name;
    std::filesystem::remove_all(p, ec);
    return !std::filesystem::exists(p, ec);
}

bool RenameProfile(const std::wstring& oldName, const std::wstring& newName) {
    if (oldName.empty() || newName.empty() || oldName == newName) return false;
    std::wstring src = GetProfilesRoot() + L"\\" + oldName;
    std::wstring dst = GetProfilesRoot() + L"\\" + newName;
    if (!MoveFileW(src.c_str(), dst.c_str())) return false;
    if (g_activeProfile == oldName) {
        g_activeProfile = newName;
        std::wstring marker = GetBaseDir() + L"\\active_profile.txt";
        std::ofstream f(WideToUtf8(marker), std::ios::binary | std::ios::trunc);
        if (f.is_open()) f << WideToUtf8(newName);
    }
    return true;
}

namespace {
std::vector<ShortcutBinding>& GetShortcutsMutable();
}

void Load() {
    std::ifstream file(WideToUtf8(GetSettingsFilePath()), std::ios::binary);
    if (!file.is_open()) {
        g_engine = SearchEngine::DuckDuckGo;
        g_darkMode = true;
        g_adBlockEnabled = true;
        g_startupMode = StartupMode::NewTab;
        g_startupUrl = L"https://duckduckgo.com";
        g_userName = L"User";
        g_accentColor = RGB(59, 130, 246);
        g_hibernateMinutes = 30;
        g_workspacesEnabled = true;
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
    g_winMax = (json.find("\"winMax\": true") != std::string::npos);
    auto readInt = [&](const char* key, int def) {
        size_t p = json.find(key);
        if (p == std::string::npos) return def;
        size_t c = json.find(':', p);
        if (c == std::string::npos) return def;
        return static_cast<int>(std::strtol(json.c_str() + c + 1, nullptr, 10));
    };
    g_winX = readInt("\"winX\"", CW_USEDEFAULT);
    g_winY = readInt("\"winY\"", CW_USEDEFAULT);
    g_winW = readInt("\"winW\"", 1280);
    g_winH = readInt("\"winH\"", 820);
    g_hibernateMinutes = readInt("\"hibernateMinutes\"", 30);
    g_workspacesEnabled = (json.find("\"workspacesEnabled\": false") == std::string::npos);
    {
        size_t nPos = json.find("\"userName\"");
        if (nPos != std::string::npos) {
            size_t q1 = json.find('"', json.find(':', nPos) + 1);
            size_t q2 = (q1 != std::string::npos) ? json.find('"', q1 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos) {
                std::string u8 = json.substr(q1 + 1, q2 - q1 - 1);
                if (!u8.empty()) g_userName = Utf8ToWideLocal(u8);
            }
        }
    }
    {
        size_t aPos = json.find("\"accentColor\"");
        if (aPos != std::string::npos) {
            size_t q1 = json.find('"', json.find(':', aPos) + 1);
            size_t q2 = (q1 != std::string::npos) ? json.find('"', q1 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos) {
                std::string u8 = json.substr(q1 + 1, q2 - q1 - 1);
                SetAccentColorHex(Utf8ToWideLocal(u8));
            }
        }
    }

    for (auto& s : GetShortcutsMutable()) {
        std::string key = "\"shortcut_" + WideToUtf8(s.action) + "\"";
        size_t kPos = json.find(key);
        if (kPos != std::string::npos) {
            size_t q1 = json.find('"', json.find(':', kPos) + 1);
            size_t q2 = (q1 != std::string::npos) ? json.find('"', q1 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos) {
                std::string u8 = json.substr(q1 + 1, q2 - q1 - 1);
                int len = MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, nullptr, 0);
                if (len > 1) {
                    std::wstring w(len - 1, L'\0');
                    MultiByteToWideChar(CP_UTF8, 0, u8.c_str(), -1, w.data(), len);
                    s.keys = w;
                }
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
         << "  \"startupUrl\": \"" << WideToUtf8(g_startupUrl) << "\",\n"
         << "  \"userName\": \"" << WideToUtf8(g_userName) << "\",\n"
         << "  \"accentColor\": \"" << WideToUtf8(GetAccentColorHex()) << "\",\n"
         << "  \"winX\": " << g_winX << ",\n"
         << "  \"winY\": " << g_winY << ",\n"
         << "  \"winW\": " << g_winW << ",\n"
         << "  \"winH\": " << g_winH << ",\n"
         << "  \"winMax\": " << (g_winMax ? "true" : "false") << ",\n"
         << "  \"hibernateMinutes\": " << g_hibernateMinutes << ",\n"
         << "  \"workspacesEnabled\": " << (g_workspacesEnabled ? "true" : "false");
    for (const auto& s : GetShortcuts()) {
        file << ",\n  \"shortcut_" << WideToUtf8(s.action) << "\": \"" << WideToUtf8(s.keys) << "\"";
    }
    file << "\n}\n";
    return true;
}

namespace {
std::vector<ShortcutBinding>& GetShortcutsMutable() {
    static std::vector<ShortcutBinding> shortcuts = {
        { L"new_tab",          L"New Tab",            L"Ctrl+T" },
        { L"close_tab",        L"Close Tab",          L"Ctrl+W" },
        { L"focus_omnibox",    L"Focus Address Bar",  L"Ctrl+L" },
        { L"reload",           L"Reload Page",        L"Ctrl+R" },
        { L"toggle_sidebar",   L"Toggle Sidebar",     L"Ctrl+S" },
        { L"find",             L"Find in Page",       L"Ctrl+F" },
        { L"cmd_palette",      L"Command Palette",    L"Ctrl+Shift+P" },
        { L"bookmark",         L"Bookmark Page",      L"Ctrl+D" },
        { L"history",          L"Open History",       L"Ctrl+H" },
        { L"settings",         L"Open Settings",      L"Ctrl+," },
        { L"toggle_bookmarks", L"Toggle Bookmarks",   L"Ctrl+Shift+B" },
        { L"toggle_mute",    L"Toggle Tab Audio Mute", L"Ctrl+Shift+M" }
    };
    return shortcuts;
}
} // namespace

const std::vector<ShortcutBinding>& GetShortcuts() {
    return GetShortcutsMutable();
}

void SetShortcut(const std::wstring& action, const std::wstring& keys) {
    for (auto& s : GetShortcutsMutable()) {
        if (s.action == action) {
            s.keys = keys;
            break;
        }
    }
    Save();
}

bool MatchesShortcut(const std::wstring& action, UINT vk, bool ctrl, bool shift, bool alt) {
    for (const auto& s : GetShortcutsMutable()) {
        if (s.action != action) continue;
        bool needCtrl = s.keys.find(L"Ctrl+") != std::wstring::npos;
        bool needShift = s.keys.find(L"Shift+") != std::wstring::npos;
        bool needAlt = s.keys.find(L"Alt+") != std::wstring::npos;
        if (ctrl != needCtrl || shift != needShift || alt != needAlt) return false;
        size_t pos = s.keys.rfind(L'+');
        std::wstring keyPart = (pos == std::wstring::npos) ? s.keys : s.keys.substr(pos + 1);
        if (keyPart.size() == 1) {
            wchar_t ch = static_cast<wchar_t>(towupper(keyPart[0]));
            if (ch == L',') return vk == VK_OEM_COMMA;
            if (ch == L'.') return vk == VK_OEM_PERIOD;
            if (ch == L'/') return vk == VK_OEM_2;
            if (ch == L'-') return vk == VK_OEM_MINUS;
            if (ch == L'=') return vk == VK_OEM_PLUS;
            if (ch == L';') return vk == VK_OEM_1;
            if (ch == L'[') return vk == VK_OEM_4;
            if (ch == L']') return vk == VK_OEM_6;
            if (ch == L'\\') return vk == VK_OEM_5;
            if (ch == L' ') return vk == VK_SPACE;
            return vk == static_cast<UINT>(ch);
        }
        if (keyPart == L"Space" || keyPart == L" ") return vk == VK_SPACE;
        if (keyPart == L"Tab") return vk == VK_TAB;
        if (keyPart == L"Enter") return vk == VK_RETURN;
        if (keyPart == L"Escape" || keyPart == L"Esc") return vk == VK_ESCAPE;
        if (keyPart == L"Backspace") return vk == VK_BACK;
        if (keyPart == L"Delete") return vk == VK_DELETE;
        if (keyPart == L"ArrowLeft" || keyPart == L"Left") return vk == VK_LEFT;
        if (keyPart == L"ArrowRight" || keyPart == L"Right") return vk == VK_RIGHT;
        if (keyPart == L"ArrowUp" || keyPart == L"Up") return vk == VK_UP;
        if (keyPart == L"ArrowDown" || keyPart == L"Down") return vk == VK_DOWN;
        if (keyPart.size() >= 2 && (keyPart[0] == L'F' || keyPart[0] == L'f')) {
            int fnum = _wtoi(keyPart.c_str() + 1);
            if (fnum >= 1 && fnum <= 12) return vk == static_cast<UINT>(VK_F1 + fnum - 1);
        }
        return false;
    }
    return false;
}

} // namespace Settings
