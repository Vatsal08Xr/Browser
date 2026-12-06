#include "Omnibox.h"
#include "Settings.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <iomanip>

namespace Omnibox {

namespace {

std::wstring Trim(const std::wstring& s) {
    size_t start = s.find_first_not_of(L" \t\r\n");
    if (start == std::wstring::npos) return L"";
    size_t end = s.find_last_not_of(L" \t\r\n");
    return s.substr(start, end - start + 1);
}

bool HasScheme(const std::wstring& s) {
    return s.rfind(L"http://", 0) == 0 ||
           s.rfind(L"https://", 0) == 0 ||
           s.rfind(L"file://", 0) == 0 ||
           s.rfind(L"about:", 0) == 0;
}

bool LooksLikeHost(const std::wstring& s) {
    if (s.find(L' ') != std::wstring::npos) return false;
    if (s.rfind(L"localhost", 0) == 0) return true;
    size_t dot = s.find(L'.');
    if (dot != std::wstring::npos && dot > 0 && dot + 1 < s.size()) {
        return true;
    }
    return false;
}

std::wstring UrlEncode(const std::wstring& input) {
    // Convert UTF-16 to UTF-8 first, then percent-encode
    int len = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return L"";
    std::string utf8(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, input.c_str(), -1, utf8.data(), len, nullptr, nullptr);

    std::wostringstream escaped;
    escaped.fill(L'0');
    escaped << std::hex;

    for (unsigned char c : utf8) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << static_cast<wchar_t>(c);
        } else if (c == ' ') {
            escaped << L'+';
        } else {
            escaped << std::uppercase << L'%' << std::setw(2) << static_cast<int>(c) << std::nouppercase;
        }
    }
    return escaped.str();
}

} // namespace

std::wstring ResolveInput(const std::wstring& rawInput) {
    std::wstring input = Trim(rawInput);
    if (input.empty()) return L"about:blank";

    if (HasScheme(input)) {
        return input;
    }

    if (LooksLikeHost(input)) {
        return L"https://" + input;
    }

    return Settings::GetSearchUrlPrefix() + UrlEncode(input);
}

} // namespace Omnibox
