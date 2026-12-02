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

bool IsBookmarkableUrl(const std::wstring& url) {
    if (url.empty()) return false;
    if (url.rfind(L"about:", 0) == 0) return false;
    if (url.rfind(L"data:", 0) == 0) return false;
    if (url.rfind(L"search://", 0) == 0) return false;
    return true;
}

void LoadBookmarks() {
    LoadList(L"bookmarks.json", g_bookmarks);
    std::erase_if(g_bookmarks, [](const Entry& e) { return !IsBookmarkableUrl(e.url); });
}
bool SaveBookmarks() { return SaveList(L"bookmarks.json", g_bookmarks); }

bool IsBookmarked(const std::wstring& url) {
    if (!IsBookmarkableUrl(url)) return false;
    for (const auto& b : g_bookmarks) {
        if (b.url == url) return true;
    }
    return false;
}

void AddBookmark(const std::wstring& url, const std::wstring& title) {
    if (!IsBookmarkableUrl(url) || IsBookmarked(url)) return;
    g_bookmarks.push_back({url, title.empty() ? url : title, static_cast<long long>(std::time(nullptr))});
    SaveBookmarks();
}

void RemoveBookmark(const std::wstring& url) {
    std::erase_if(g_bookmarks, [&](const Entry& b) { return b.url == url; });
    SaveBookmarks();
}

void ToggleBookmark(const std::wstring& url, const std::wstring& title) {
    if (!IsBookmarkableUrl(url)) return;
    if (IsBookmarked(url)) {
        RemoveBookmark(url);
    } else {
        AddBookmark(url, title);
    }
}

const std::vector<Entry>& GetBookmarks() { return g_bookmarks; }

void LoadHistory() { LoadList(L"history.json", g_history); }
bool SaveHistory() { return SaveList(L"history.json", g_history); }

void AddHistory(const std::wstring& url, const std::wstring& title) {
    if (!IsBookmarkableUrl(url)) return;
    std::erase_if(g_history, [&](const Entry& e) { return e.url == url; });
    g_history.insert(g_history.begin(), {url, title.empty() ? url : title, static_cast<long long>(std::time(nullptr))});
    if (g_history.size() > 50) g_history.resize(50);
    SaveHistory();
}

void RemoveHistory(const std::wstring& url) {
    std::erase_if(g_history, [&](const Entry& e) { return e.url == url; });
    SaveHistory();
}

void ClearHistory() {
    g_history.clear();
    SaveHistory();
}

const std::vector<Entry>& GetHistory() { return g_history; }

} // namespace Storage
