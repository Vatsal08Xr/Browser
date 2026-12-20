#pragma once

#include <string>
#include "Storage.h"

namespace ReadLaterPage {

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

inline std::wstring GetHtml(bool dark) {
    const auto& list = Storage::GetReadLater();

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>Read Later</title><style>"
        L":root{--bg:#18181b;--fg:#f4f4f5;--surface:#27272a;--border:#3f3f46;--muted:#a1a1aa;}"
        L"body.light{--bg:#ffffff;--fg:#18181b;--surface:#f4f4f5;--border:#e4e4e7;--muted:#71717a;}"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:var(--bg);color:var(--fg);"
        L"font-family:'Segoe UI Variable Text','Segoe UI',sans-serif;padding:40px 24px;display:flex;justify-content:center;"
        L"transition:background-color .22s ease,color .22s ease;}"
        L".wrap{width:100%;max-width:680px;}"
        L"h1{font-size:24px;font-weight:600;margin-bottom:20px;}"
        L".row{display:flex;align-items:center;justify-content:space-between;padding:10px 14px;border-radius:8px;"
        L"border:1px solid var(--border);background:var(--surface);margin-bottom:8px;gap:12px;"
        L"transition:background-color .22s ease,border-color .22s ease;}"
        L".link{flex:1;min-width:0;text-decoration:none;color:var(--fg);display:flex;flex-direction:column;gap:2px;transition:color .22s ease;}"
        L".title{font-size:14px;font-weight:500;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:400px;}"
        L".url{font-size:12px;color:var(--muted);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:200px;transition:color .22s ease;}"
        L"input#q{width:100%;padding:10px 12px;margin-bottom:16px;border-radius:8px;border:1px solid var(--border);"
        L"background:var(--surface);color:var(--fg);outline:none;transition:background-color .22s ease,color .22s ease,border-color .22s ease;}"
        L"button{padding:6px 12px;border-radius:6px;border:1px solid var(--border);"
        L"background:transparent;color:var(--muted);cursor:pointer;font-size:12px;transition:color .22s ease,border-color .22s ease;}"
        L"button:hover{color:#ef4444;border-color:#ef4444;}"
        L".empty{color:var(--muted);transition:color .22s ease;}"
        L"@media (prefers-reduced-motion:reduce){*{transition:none!important;}}"
        L"</style></head><body class='"; html += (dark ? L"" : L"light"); html += L"'><div class='wrap'><h1>Read Later</h1>"
        L"<input id='q' type='text' placeholder='Search read-later items...' oninput=\"var v=this.value.toLowerCase();document.querySelectorAll('.row').forEach(r=>r.style.display=r.textContent.toLowerCase().includes(v)?'flex':'none');\">";

    if (list.empty()) {
        html += L"<p class='empty'>No read-later items yet.</p>";
    } else {
        for (size_t i = 0; i < list.size(); ++i) {
            std::wstring url = EscapeHtml(list[i].url);
            std::wstring title = EscapeHtml(list[i].title.empty() ? list[i].url : list[i].title);
            html += L"<div class='row' id='r"; html += std::to_wstring(i); html += L"'>"
                    L"<a class='link' href='"; html += url; html += L"'>"
                    L"<span class='title'>"; html += title; html += L"</span>"
                    L"<span class='url'>"; html += url; html += L"</span></a>"
                    L"<button data-url=\""; html += url; html += L"\" onclick=\"window.chrome.webview.postMessage('remove-read-later:'+this.dataset.url);this.closest('.row').remove();\">Remove</button>"
                    L"</div>";
        }
    }
    html += L"</div></body></html>";
    return html;
}

} // namespace ReadLaterPage