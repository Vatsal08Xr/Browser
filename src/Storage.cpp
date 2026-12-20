#include "Storage.h"
#include "Settings.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <string_view>
#include <ctime>

namespace Storage {

namespace {

std::vector<Entry> g_bookmarks;
std::vector<Entry> g_history;
std::vector<Entry> g_readLater;
bool g_bookmarksHasSchema = false;
bool g_historyHasSchema = false;
bool g_readLaterHasSchema = false;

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
    return Settings::GetProfileDir() + L"\\" + filename;
}

void LoadList(const wchar_t* filename, std::vector<Entry>& outList, bool& hasSchema) {
    outList.clear();
    hasSchema = false;
    std::ifstream file(WideToUtf8(GetFilePath(filename)), std::ios::binary);
    if (!file.is_open()) return;
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    // Check for schema version header
    constexpr std::string_view kSchemaPrefix = "{\"$schema\":\"1.0\"";
    constexpr std::string_view kDataMarker = "\", \"data\":[";
    if (content.size() >= kSchemaPrefix.size() && content.substr(0, kSchemaPrefix.size()) == kSchemaPrefix) {
        hasSchema = true;
        // Skip the header and the "data":[ part
        size_t dataPos = content.find(kDataMarker);
        if (dataPos != std::string::npos) {
            dataPos += kDataMarker.size();
            content = content.substr(dataPos);
        }
    }

    size_t pos = 0;
    while (pos < content.size()) {
        size_t objStart = content.find('{', pos);
        if (objStart == std::string::npos) break;
        size_t objEnd = content.find('}', objStart);
        if (objEnd == std::string::npos) break;
        std::string obj = content.substr(objStart, objEnd - objStart + 1);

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
    // Write JSON schema version header
    file << "{\"$schema\":\"1.0\", \"type\":\"array\", \"data\":[\n";
    for (size_t i = 0; i < list.size(); ++i) {
        file << "  { \"url\": \"" << EscapeJson(WideToUtf8(list[i].url))
             << "\", \"title\": \"" << EscapeJson(WideToUtf8(list[i].title))
             << "\", \"ts\": " << list[i].timestamp << " }";
        if (i + 1 < list.size()) file << ",";
        file << "\n";
    }
    file << "]}";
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
    LoadList(L"bookmarks.json", g_bookmarks, g_bookmarksHasSchema);
    std::erase_if(g_bookmarks, [](const Entry& e) { return !IsBookmarkableUrl(e.url); });
    LoadReadLater();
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

void LoadReadLater() {
    LoadList(L"read-later.json", g_readLater, g_readLaterHasSchema);
    // Filter out non-bookmarkable URLs
    std::erase_if(g_readLater, [](const Entry& e) { return !IsBookmarkableUrl(e.url); });
}

bool SaveReadLater() { return SaveList(L"read-later.json", g_readLater); }

void AddReadLater(const std::wstring& url, const std::wstring& title) {
    if (!IsBookmarkableUrl(url) || IsReadLater(url)) return;
    g_readLater.push_back({url, title.empty() ? url : title, static_cast<long long>(std::time(nullptr))});
    SaveReadLater();
}

void RemoveReadLater(const std::wstring& url) {
    std::erase_if(g_readLater, [&](const Entry& b) { return b.url == url; });
    SaveReadLater();
}

bool IsReadLater(const std::wstring& url) {
    for (const auto& b : g_readLater) {
        if (b.url == url) return true;
    }
    return false;
}

const std::vector<Entry>& GetReadLater() { return g_readLater; }

void LoadHistory() {
    LoadList(L"history.json", g_history, g_historyHasSchema);
}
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

static std::vector<DownloadEntry> g_downloads;

static std::wstring GetDownloadsPath() {
    return Settings::GetProfileDir() + L"\\downloads.json";
}

void LoadDownloads() {
    g_downloads.clear();
    std::ifstream file(WideToUtf8(GetDownloadsPath()), std::ios::binary);
    if (!file.is_open()) return;
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    size_t pos = 0;
    auto readField = [&](const std::string& key, size_t start, size_t limit) -> std::wstring {
        size_t k = content.find("\"" + key + "\"", start);
        if (k == std::string::npos || k > limit) return L"";
        size_t q1 = content.find('"', content.find(':', k) + 1);
        size_t q2 = content.find('"', q1 + 1);
        if (q1 == std::string::npos || q2 == std::string::npos) return L"";
        return Utf8ToWide(content.substr(q1 + 1, q2 - q1 - 1));
    };
    while ((pos = content.find('{', pos)) != std::string::npos) {
        size_t end = content.find('}', pos);
        if (end == std::string::npos) break;
        DownloadEntry d;
        d.name = readField("name", pos, end);
        d.url = readField("url", pos, end);
        d.size = readField("size", pos, end);
        d.status = readField("status", pos, end);
        if (!d.name.empty()) g_downloads.push_back(d);
        pos = end + 1;
    }
}

bool SaveDownloads() {
    std::ofstream file(WideToUtf8(GetDownloadsPath()), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;
    file << "[\n";
    for (size_t i = 0; i < g_downloads.size(); ++i) {
        const auto& d = g_downloads[i];
        file << "  {\"name\":\"" << WideToUtf8(d.name) << "\",\"url\":\"" << WideToUtf8(d.url)
             << "\",\"size\":\"" << WideToUtf8(d.size) << "\",\"status\":\"" << WideToUtf8(d.status) << "\"}"
             << (i + 1 < g_downloads.size() ? "," : "") << "\n";
    }
    file << "]\n";
    return true;
}

void AddDownload(const std::wstring& name, const std::wstring& url, const std::wstring& size, const std::wstring& status) {
    LoadDownloads();
    g_downloads.insert(g_downloads.begin(), {name, url, size, status});
    if (g_downloads.size() > 100) g_downloads.resize(100);
    SaveDownloads();
}

bool UpdateDownloadStatus(const std::wstring& url, const std::wstring& status) {
    LoadDownloads();
    for (auto& d : g_downloads) {
        if (d.url == url) {
            if (d.status != status) {
                d.status = status;
                return SaveDownloads();
            }
            return true;
        }
    }
    return false;
}

const std::vector<DownloadEntry>& GetDownloads() { return g_downloads; }

} // namespace Storage
