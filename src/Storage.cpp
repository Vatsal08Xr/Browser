#include "Storage.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <ctime>

namespace Storage {

namespace {

std::vector<Entry> g_bookmarks;
std::vector<Entry> g_history;

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return "";
    std::string out(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return L"";
    std::wstring out(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    return out;
}

std::string EscapeJson(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

bool ReadJsonString(const std::string& json, size_t& pos, std::string& out) {
    while (pos < json.size() && json[pos] != '"') ++pos;
    if (pos >= json.size()) return false;
    ++pos;
    size_t start = pos;
    while (pos < json.size()) {
        if (json[pos] == '\\') { pos += 2; continue; }
        if (json[pos] == '"') {
            out = json.substr(start, pos - start);
            ++pos;
            return true;
        }
        ++pos;
    }
    return false;
}

std::wstring GetFilePath(const wchar_t* filename) {
    wchar_t localAppData[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
    std::wstring dir = std::wstring(localAppData) + L"\\SearchBrowser";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\" + filename;
}

void LoadList(const wchar_t* filename, std::vector<Entry>& outList) {
    outList.clear();
    std::ifstream file(WideToUtf8(GetFilePath(filename)), std::ios::binary);
    if (!file.is_open()) return;
    std::ostringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();

    size_t pos = 0;
    while (pos < json.size()) {
        size_t objStart = json.find('{', pos);
        if (objStart == std::string::npos) break;
        size_t objEnd = json.find('}', objStart);
        if (objEnd == std::string::npos) break;
        std::string obj = json.substr(objStart, objEnd - objStart + 1);

        Entry e;
        size_t u = obj.find("\"url\"");
        if (u != std::string::npos) {
            size_t p = obj.find(':', u);
            std::string val;
            if (p != std::string::npos && ReadJsonString(obj, ++p, val)) e.url = Utf8ToWide(val);
        }
        size_t t = obj.find("\"title\"");
        if (t != std::string::npos) {
            size_t p = obj.find(':', t);
            std::string val;
            if (p != std::string::npos && ReadJsonString(obj, ++p, val)) e.title = Utf8ToWide(val);
        }
        if (!e.url.empty()) outList.push_back(std::move(e));
        pos = objEnd + 1;
    }
}

bool SaveList(const wchar_t* filename, const std::vector<Entry>& list) {
    std::ofstream file(WideToUtf8(GetFilePath(filename)), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;
    file << "[\n";
    for (size_t i = 0; i < list.size(); ++i) {
        file << "  { \"url\": \"" << EscapeJson(WideToUtf8(list[i].url))
             << "\", \"title\": \"" << EscapeJson(WideToUtf8(list[i].title))
             << "\", \"ts\": " << list[i].timestamp << " }";
        if (i + 1 < list.size()) file << ",";
        file << "\n";
    }
    file << "]\n";
    return true;
}

} // namespace

void LoadBookmarks() { LoadList(L"bookmarks.json", g_bookmarks); }
bool SaveBookmarks() { return SaveList(L"bookmarks.json", g_bookmarks); }

bool IsBookmarked(const std::wstring& url) {
    for (const auto& b : g_bookmarks) {
        if (b.url == url) return true;
    }
    return false;
}

void ToggleBookmark(const std::wstring& url, const std::wstring& title) {
    if (url.empty() || url == L"about:blank" || url == L"search://settings") return;
    for (size_t i = 0; i < g_bookmarks.size(); ++i) {
        if (g_bookmarks[i].url == url) {
            g_bookmarks.erase(g_bookmarks.begin() + i);
            SaveBookmarks();
            return;
        }
    }
    g_bookmarks.push_back({url, title.empty() ? url : title, static_cast<long long>(std::time(nullptr))});
    SaveBookmarks();
}

const std::vector<Entry>& GetBookmarks() { return g_bookmarks; }

void LoadHistory() { LoadList(L"history.json", g_history); }
bool SaveHistory() { return SaveList(L"history.json", g_history); }

void AddHistory(const std::wstring& url, const std::wstring& title) {
    if (url.empty() || url == L"about:blank" || url.rfind(L"search://", 0) == 0) return;
    if (!g_history.empty() && g_history.front().url == url) return;
    g_history.insert(g_history.begin(), {url, title.empty() ? url : title, static_cast<long long>(std::time(nullptr))});
    if (g_history.size() > 50) g_history.resize(50);
    SaveHistory();
}

const std::vector<Entry>& GetHistory() { return g_history; }

} // namespace Storage
