#pragma once

#include <string>
#include "Storage.h"

namespace HistoryPage {

inline std::wstring EscapeHtml(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (c == L'&') out += L"&amp;";
        else if (c == L'<') out += L"&lt;";
        else if (c == L'>') out += L"&gt;";
        else if (c == L'"') out += L"&quot;";
        else out += c;
    }
    return out;
}

inline std::wstring GetHtml(bool dark) {
    const wchar_t* bg = dark ? L"#18181b" : L"#ffffff";
    const wchar_t* fg = dark ? L"#f4f4f5" : L"#18181b";
    const wchar_t* surface = dark ? L"#27272a" : L"#f4f4f5";
    const wchar_t* border = dark ? L"#3f3f46" : L"#e4e4e7";
    const wchar_t* muted = dark ? L"#a1a1aa" : L"#71717a";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>History</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable Text','Segoe UI',sans-serif;padding:40px 24px;display:flex;justify-content:center;}"
        L".wrap{width:100%;max-width:680px;}"
        L"h1{font-size:24px;font-weight:600;margin-bottom:20px;}"
        L".item{display:flex;justify-content:space-between;align-items:center;padding:12px 14px;border-radius:8px;"
        L"border:1px solid "; html += border; html += L";background:"; html += surface; html += L";margin-bottom:8px;text-decoration:none;color:"; html += fg; html += L";}"
        L".item:hover{border-color:#3b82f6;}"
        L".title{font-size:14px;font-weight:500;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:420px;}"
        L".url{font-size:12px;color:"; html += muted; html += L";overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:220px;}"
        L"</style></head><body>"
        L"<div class='wrap'><h1>History</h1>"
        L"<input id='q' type='text' placeholder='Search history...' oninput=\"var v=this.value.toLowerCase();document.querySelectorAll('.row').forEach(r=>r.style.display=r.textContent.toLowerCase().includes(v)?'flex':'none');\" "
        L"style='width:100%;padding:10px 12px;margin-bottom:16px;border-radius:8px;border:1px solid "; html += border; html += L";background:"; html += surface; html += L";color:"; html += fg; html += L";outline:none;'>";

    const auto& hist = Storage::GetHistory();
    if (hist.empty()) {
        html += L"<p style='color:"; html += muted; html += L"'>No history yet.</p>";
    } else {
        for (const auto& h : hist) {
            std::wstring url = EscapeHtml(h.url);
            std::wstring title = EscapeHtml(h.title.empty() ? h.url : h.title);
            html += L"<div class='row' style='display:flex;align-items:center;gap:10px;margin-bottom:8px;'>"
                    L"<a class='item' style='flex:1;margin-bottom:0;' href='"; html += url; html += L"'>"
                    L"<span class='title'>"; html += title; html += L"</span>"
                    L"<span class='url'>"; html += url; html += L"</span></a>"
                    L"<button data-url=\""; html += url; html += L"\" onclick=\"window.chrome.webview.postMessage('remove-history:'+this.dataset.url);this.closest('.row').remove();\" "
                    L"style='padding:8px 12px;border-radius:8px;border:1px solid "; html += border; html += L";background:transparent;color:"; html += muted; html += L";cursor:pointer;'>Delete</button>"
                    L"</div>";
        }
    }
    html += L"</div></body></html>";
    return html;
}

} // namespace HistoryPage
