#include "Session.h"
#include "Settings.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>

namespace Session {

namespace {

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
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c; break;
        }
    }
    return out;
}

std::string UnescapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char next = s[++i];
            switch (next) {
                case '"':  out += '"'; break;
                case '\\': out += '\\'; break;
                case 'b':  out += '\b'; break;
                case 'f':  out += '\f'; break;
                case 'n':  out += '\n'; break;
                case 'r':  out += '\r'; break;
                case 't':  out += '\t'; break;
                default:   out += next; break;
            }
        } else {
            out += s[i];
        }
    }
    return out;
}

bool ReadJsonString(const std::string& json, size_t& pos, std::string& out) {
    while (pos < json.size() && json[pos] != '"') ++pos;
    if (pos >= json.size()) return false;
    ++pos; // skip opening quote
    size_t start = pos;
    while (pos < json.size()) {
        if (json[pos] == '\\') {
            pos += 2;
            continue;
        }
        if (json[pos] == '"') {
            out = UnescapeJson(json.substr(start, pos - start));
            ++pos;
            return true;
        }
        ++pos;
    }
    return false;
}

} // namespace

std::wstring GetSessionFilePath() {
    return Settings::GetProfileDir() + L"\\session.json";
}

bool SaveToPath(const std::wstring& path, const State& state);
bool LoadFromPath(const std::wstring& path, State& outState);

bool Save(const State& state) {
    return SaveToPath(GetSessionFilePath(), state);
}

bool SaveWorkspace(const std::wstring& name, const State& state) {
    return SaveToPath(Settings::GetProfileDir() + L"\\workspace_" + name + L".json", state);
}

bool SaveToPath(const std::wstring& path, const State& state) {
    std::string utf8Path = WideToUtf8(path);
    std::ofstream file(utf8Path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;

    file << "{\n  \"activeIndex\": " << state.activeIndex << ",\n  \"tabs\": [\n";
    for (size_t i = 0; i < state.tabs.size(); ++i) {
        file << "    { \"url\": \"" << EscapeJson(WideToUtf8(state.tabs[i].url))
             << "\", \"title\": \"" << EscapeJson(WideToUtf8(state.tabs[i].title))
             << "\", \"pinned\": " << (state.tabs[i].pinned ? "true" : "false") << " }";
        if (i + 1 < state.tabs.size()) file << ",";
        file << "\n";
    }
    file << "  ]\n}\n";
    return true;
}

bool Load(State& outState) {
    return LoadFromPath(GetSessionFilePath(), outState);
}

bool LoadWorkspace(const std::wstring& name, State& outState) {
    return LoadFromPath(Settings::GetProfileDir() + L"\\workspace_" + name + L".json", outState);
}

bool DeleteWorkspace(const std::wstring& name) {
    if (name.empty() || ListWorkspaces().size() <= 1) return false;
    std::wstring path = Settings::GetProfileDir() + L"\\workspace_" + name + L".json";
    return DeleteFileW(path.c_str()) != 0;
}

std::vector<std::wstring> ListWorkspaces() {
    std::vector<std::wstring> res;
    res.push_back(L"Personal");
    std::wstring pat = Settings::GetProfileDir() + L"\\workspace_*.json";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring fn = fd.cFileName;
            if (fn.size() > 15 && fn.rfind(L"workspace_", 0) == 0) {
                std::wstring nm = fn.substr(10, fn.size() - 15);
                if (nm != L"Personal") res.push_back(nm);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return res;
}

bool LoadFromPath(const std::wstring& path, State& outState) {
    outState = State{};
    std::ifstream file(WideToUtf8(path), std::ios::binary);
    if (!file.is_open()) return false;

    std::ostringstream ss;
    ss << file.rdbuf();
    std::string json = ss.str();
    if (json.empty()) return false;

    size_t activePos = json.find("\"activeIndex\"");
    if (activePos != std::string::npos) {
        size_t colon = json.find(':', activePos);
        if (colon != std::string::npos) {
            outState.activeIndex = static_cast<size_t>(std::strtoull(json.c_str() + colon + 1, nullptr, 10));
        }
    }

    size_t tabsPos = json.find("\"tabs\"");
    if (tabsPos == std::string::npos) return false;

    size_t pos = json.find('[', tabsPos);
    if (pos == std::string::npos) return false;
    ++pos;

    while (pos < json.size()) {
        size_t objStart = json.find('{', pos);
        size_t arrEnd = json.find(']', pos);
        if (objStart == std::string::npos || (arrEnd != std::string::npos && arrEnd < objStart)) break;

        size_t objEnd = json.find('}', objStart);
        if (objEnd == std::string::npos) break;

        std::string obj = json.substr(objStart, objEnd - objStart + 1);
        SavedTab tab;

        size_t urlKey = obj.find("\"url\"");
        if (urlKey != std::string::npos) {
            size_t p = obj.find(':', urlKey);
            std::string val;
            if (p != std::string::npos && ReadJsonString(obj, ++p, val)) {
                tab.url = Utf8ToWide(val);
            }
        }

        size_t titleKey = obj.find("\"title\"");
        if (titleKey != std::string::npos) {
            size_t p = obj.find(':', titleKey);
            std::string val;
            if (p != std::string::npos && ReadJsonString(obj, ++p, val)) {
                tab.title = Utf8ToWide(val);
            }
        }

        if (obj.find("\"pinned\": true") != std::string::npos) {
            tab.pinned = true;
        }
        if (!tab.url.empty()) {
            outState.tabs.push_back(std::move(tab));
        }
        pos = objEnd + 1;
    }

    if (outState.tabs.empty()) return false;
    if (outState.activeIndex >= outState.tabs.size()) {
        outState.activeIndex = 0;
    }
    return true;
}

} // namespace Session
