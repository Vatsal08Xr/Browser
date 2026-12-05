#pragma once

#include <string>
#include <windows.h>
#include "Settings.h"

namespace NewTabPage {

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
        L"<title>New Tab</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable','Segoe UI',sans-serif;"
        L"height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;}"
        L".greet{position:relative;z-index:1;display:flex;align-items:baseline;justify-content:center;flex-wrap:wrap;margin-bottom:10px;user-select:none;}"
        L".hi{font-size:28px;font-weight:500;letter-spacing:-0.3px;}"
        L".name{position:relative;z-index:1;font-family:'Great Vibes','Segoe Script',cursive;font-size:96px;line-height:0.9;color:"; html += accent;
        html += L";margin-left:10px;display:inline-block;vertical-align:baseline;}"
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
