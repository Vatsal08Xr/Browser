#pragma once

#include <string>
#include <vector>
#include <fstream>
#include <windows.h>
#include "Settings.h"

namespace NewTabPage {

inline const std::wstring& GetFontCss() {
    static std::wstring css;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring fontPath(exePath);
        size_t sl = fontPath.find_last_of(L"\\/");
        if (sl != std::wstring::npos) fontPath.resize(sl + 1);
        fontPath += L"resources\\GreatVibes-Regular.ttf";
        int len = WideCharToMultiByte(CP_UTF8, 0, fontPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string utf8(len > 0 ? len - 1 : 0, '\0');
        WideCharToMultiByte(CP_UTF8, 0, fontPath.c_str(), -1, utf8.data(), len, nullptr, nullptr);
        std::ifstream f(utf8, std::ios::binary);
        if (f.is_open()) {
            std::vector<unsigned char> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (!buf.empty()) {
                static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
                std::wstring enc;
                enc.reserve(((buf.size() + 2) / 3) * 4);
                for (size_t i = 0; i < buf.size(); i += 3) {
                    unsigned int v = buf[i] << 16;
                    if (i + 1 < buf.size()) v |= buf[i + 1] << 8;
                    if (i + 2 < buf.size()) v |= buf[i + 2];
                    enc += static_cast<wchar_t>(b64[(v >> 18) & 63]);
                    enc += static_cast<wchar_t>(b64[(v >> 12) & 63]);
                    enc += (i + 1 < buf.size()) ? static_cast<wchar_t>(b64[(v >> 6) & 63]) : L'=';
                    enc += (i + 2 < buf.size()) ? static_cast<wchar_t>(b64[v & 63]) : L'=';
                }
                css = L"@font-face{font-family:'Great Vibes';src:url('data:font/ttf;base64," + enc + L"') format('truetype');font-display:block;}";
            }
        }
    }
    return css;
}

inline std::wstring GetHtml(bool dark) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    const wchar_t* greeting = L"Good evening";
    if (st.wHour < 12) greeting = L"Good morning";
    else if (st.wHour < 17) greeting = L"Good afternoon";

    const wchar_t* bg = dark ? L"#0A0A0A" : L"#F5F5F7";
    const wchar_t* fg = dark ? L"#F4F4F5" : L"#1D1D1F";
    const wchar_t* surface = dark ? L"#1A1A1A" : L"#FFFFFF";
    const wchar_t* border = dark ? L"#2E2E32" : L"#D1D1D6";
    const wchar_t* muted = dark ? L"#888888" : L"#6E6E73";
    const wchar_t* accent = dark ? L"#A0C4FF" : L"#3B82F6";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>New Tab</title><style>";
    html += GetFontCss();
    html +=
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable','Segoe UI',sans-serif;"
        L"height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;}"
        L".greet{position:relative;z-index:1;display:flex;align-items:baseline;justify-content:center;flex-wrap:wrap;margin-bottom:10px;user-select:none;}"
        L".hi{font-size:28px;font-weight:500;letter-spacing:-0.3px;}"
        L".name{position:relative;z-index:1;font-family:'Great Vibes','Segoe Script',cursive;font-size:100px;line-height:0.9;color:#C0C0C0 !important;"
        L"margin-left:10px;display:inline-block;vertical-align:baseline;}"
        L"form{position:relative;z-index:10;width:100%;max-width:540px;padding:0 20px;}"
        L"input{width:100%;padding:15px 20px;font-size:15px;border-radius:14px;"
        L"border:1px solid "; html += border; html += L";background:"; html += surface;
        html += L";color:"; html += fg; html += L";outline:none;box-shadow:0 8px 30px rgba(0,0,0,0.22);}"
        L"input::placeholder{color:"; html += muted; html += L";}"
        L"input:focus{border-color:"; html += accent; html += L";}"
        L"</style></head><body>"
        L"<div class='greet'><span class='hi'>"; html += greeting; html += L",</span>"
        L"<span class='name'>"; html += Settings::GetUserName(); html += L"</span></div>"
        L"<form onsubmit=\"event.preventDefault();var q=document.getElementById('q').value.trim();"
        L"if(q){location.href=(q.indexOf('.')>0&&q.indexOf(' ')<0)?(q.startsWith('http')?q:'https://'+q):'"; html += Settings::GetSearchUrlPrefix(); html += L"'+encodeURIComponent(q);}\">"
        L"<input id='q' type='text' placeholder='Search or enter address...' autofocus>"
        L"</form></body></html>";
    return html;
}

} // namespace NewTabPage
