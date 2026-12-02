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

    const wchar_t* bg = dark ? L"#18181b" : L"#ffffff";
    const wchar_t* fg = dark ? L"#f4f4f5" : L"#18181b";
    const wchar_t* surface = dark ? L"#27272a" : L"#f4f4f5";
    const wchar_t* border = dark ? L"#3f3f46" : L"#e4e4e7";
    const wchar_t* muted = dark ? L"#a1a1aa" : L"#71717a";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>New Tab</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable Text','Segoe UI',sans-serif;"
        L"height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;}"
        L"h1{font-size:28px;font-weight:500;margin-bottom:24px;letter-spacing:-0.3px;}"
        L"form{width:100%;max-width:520px;padding:0 20px;}"
        L"input{width:100%;padding:14px 18px;font-size:15px;border-radius:12px;"
        L"border:1px solid "; html += border; html += L";background:"; html += surface;
        html += L";color:"; html += fg; html += L";outline:none;}"
        L"input::placeholder{color:"; html += muted; html += L";}"
        L"input:focus{border-color:#3b82f6;}"
        L"</style></head><body>"
        L"<h1>"; html += greeting; html += L"</h1>"
        L"<form onsubmit=\"event.preventDefault();var q=document.getElementById('q').value.trim();"
        L"if(q){location.href=(q.indexOf('.')>0&&q.indexOf(' ')<0)?(q.startsWith('http')?q:'https://'+q):'"; html += Settings::GetSearchUrlPrefix(); html += L"'+encodeURIComponent(q);}\">"
        L"<input id='q' type='text' placeholder='Search or enter address...' autofocus>"
        L"</form></body></html>";
    return html;
}

} // namespace NewTabPage
