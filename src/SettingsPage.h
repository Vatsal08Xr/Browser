#pragma once

#include <string>
#include "Settings.h"

namespace SettingsPage {

inline std::wstring GetHtml(bool dark) {
    const wchar_t* bg = dark ? L"#18181b" : L"#ffffff";
    const wchar_t* fg = dark ? L"#f4f4f5" : L"#18181b";
    const wchar_t* surface = dark ? L"#27272a" : L"#f4f4f5";
    const wchar_t* border = dark ? L"#3f3f46" : L"#e4e4e7";
    const wchar_t* muted = dark ? L"#a1a1aa" : L"#71717a";

    auto eng = Settings::GetSearchEngine();
    const wchar_t* selDDG = (eng == Settings::SearchEngine::DuckDuckGo) ? L"selected" : L"";
    const wchar_t* selGoo = (eng == Settings::SearchEngine::Google) ? L"selected" : L"";
    const wchar_t* selBin = (eng == Settings::SearchEngine::Bing) ? L"selected" : L"";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>Settings</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable Text','Segoe UI',sans-serif;"
        L"padding:48px 24px;display:flex;justify-content:center;}"
        L".card{width:100%;max-width:480px;}"
        L"h1{font-size:24px;font-weight:600;margin-bottom:24px;}"
        L"label{display:block;font-size:14px;color:"; html += muted; html += L";margin-bottom:8px;}"
        L"select{width:100%;padding:10px 12px;font-size:14px;border-radius:8px;"
        L"border:1px solid "; html += border; html += L";background:"; html += surface;
        html += L";color:"; html += fg; html += L";outline:none;cursor:pointer;}"
        L".status{margin-top:12px;font-size:13px;color:#3b82f6;opacity:0;transition:opacity .2s;}"
        L"</style></head><body><div class='card'>"
        L"<h1>Settings</h1>"
        L"<label for='engine'>Default Search Engine</label>"
        L"<select id='engine' onchange=\"window.chrome.webview.postMessage('engine:'+this.value);var s=document.getElementById('st');s.style.opacity=1;setTimeout(()=>s.style.opacity=0,1500);\">"
        L"<option value='duckduckgo' "; html += selDDG; html += L">DuckDuckGo</option>"
        L"<option value='google' "; html += selGoo; html += L">Google</option>"
        L"<option value='bing' "; html += selBin; html += L">Bing</option>"
        L"</select>"
        L"<div id='st' class='status'>Saved</div>"
        L"</div></body></html>";
    return html;
}

} // namespace SettingsPage
