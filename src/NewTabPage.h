#pragma once

#include <string>
#include <vector>
#include <fstream>
#include <windows.h>
#include "Settings.h"

namespace NewTabPage {

inline std::wstring EscapeHtml(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (c == L'&') out += L"&amp;";
        else if (c == L'<') out += L"&lt;";
        else if (c == L'>') out += L"&gt;";
        else if (c == L'"') out += L"&quot;";
        else if (c == L'\'') out += L"&#39;";
        else out += c;
    }
    return out;
}

inline const std::wstring& GetFontCss() {
    static std::wstring css;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring exeDir(exePath);
        size_t sl = exeDir.find_last_of(L"\\/");
        if (sl != std::wstring::npos) exeDir.resize(sl + 1);

        const std::wstring candidates[] = {
            exeDir + L"resources\\Yellowtail-Regular.ttf",
            exeDir + L"..\\..\\resources\\Yellowtail-Regular.ttf",
            exeDir + L"..\\resources\\Yellowtail-Regular.ttf"
        };
        for (const auto& fontPath : candidates) {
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
                    css = L"@font-face{font-family:'Yellowtail';src:url('data:font/ttf;base64," + enc + L"') format('truetype');font-display:block;}";
                    break;
                }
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

    std::wstring accent = Settings::GetAccentColorHex();

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>New Tab</title><style>";
    html += GetFontCss();
    html +=
        L":root{--bg:#0A0A0A;--fg:#F4F4F5;--surface:#1A1A1A;--border:#2E2E32;--muted:#888888;--accent:"; html += accent; html += L";}"
        L"body.light{--bg:#F5F5F7;--fg:#1D1D1F;--surface:#FFFFFF;--border:#D1D1D6;--muted:#6E6E73;}"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:var(--bg);color:var(--fg);"
        L"font-family:'Segoe UI Variable','Segoe UI',sans-serif;"
        L"height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;"
        L"transition:background-color .22s ease,color .22s ease;}"
        L".username{font-family:'Yellowtail',cursive;font-size:62px;font-weight:400;line-height:1;"
        L"color:#C0C0C0;text-shadow:none;filter:none;user-select:none;}"
        L"form{position:relative;z-index:10;width:100%;max-width:540px;padding:0 20px;margin-top:22px;}"
        L"input{width:100%;padding:15px 20px;font-size:15px;border-radius:14px;"
        L"border:1px solid var(--border);background:var(--surface);"
        L"color:var(--fg);outline:none;box-shadow:0 8px 30px rgba(0,0,0,0.22);"
        L"transition:background-color .22s ease,color .22s ease,border-color .22s ease;}"
        L"input::placeholder{color:var(--muted);transition:color .22s ease;}"
        L"input:focus{border-color:var(--accent);}"
        L"@media (prefers-reduced-motion:reduce){*{transition:none!important;}}"
        L"</style></head><body class='"; html += (dark ? L"" : L"light"); html += L"'>"
        L"<h1 style=\"font-size: 32px; font-weight: 400; text-align: center; margin: 0;\">";
    html += greeting;
    html += L"</h1>"
        L"<form onsubmit=\"event.preventDefault();var q=document.getElementById('q').value.trim();"
        L"if(q){location.href=(q.indexOf('.')>0&&q.indexOf(' ')<0)?(q.startsWith('http')?q:'https://'+q):'"; html += Settings::GetSearchUrlPrefix(); html += L"'+encodeURIComponent(q);}\">"
        L"<input id='q' type='text' placeholder='Search or enter address...' autofocus>"
        L"</form></body></html>";
    return html;
}

} // namespace NewTabPage
