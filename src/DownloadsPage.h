#pragma once

#include <string>
#include "Storage.h"

namespace DownloadsPage {

inline std::wstring GetHtml() {
    Storage::LoadDownloads();
    const auto& downloads = Storage::GetDownloads();

    std::wstring html =
        L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<style>"
        L"*{box-sizing:border-box;margin:0;padding:0;}"
        L"body{background:#0A0A0A;color:#F0F0F0;font-family:'Segoe UI Variable','Inter',sans-serif;font-weight:400;font-size:14px;height:100vh;display:flex;overflow:hidden;}"
        L".side{width:220px;background:#0A0A0A;padding:40px 12px 24px 24px;flex-shrink:0;}"
        L".side-title{font-size:12px;font-weight:600;color:#666666;letter-spacing:0.6px;text-transform:uppercase;padding:0 12px 12px;}"
        L".pill{padding:8px 12px;border-radius:8px;font-size:14px;color:#FFFFFF;background:#1A1A1A;font-weight:500;margin-bottom:4px;}"
        L".main{flex:1;overflow-y:auto;padding:40px;}"
        L".wrap{max-width:720px;}"
        L"h1{font-size:24px;font-weight:600;color:#FFFFFF;margin-bottom:24px;}"
        L".card{background:#1A1A1A;border-radius:12px;padding:6px 20px;margin-bottom:24px;}"
        L".row{display:flex;align-items:center;justify-content:space-between;padding:16px 0;border-bottom:1px solid #262626;gap:16px;}"
        L".row:last-child{border-bottom:none;}"
        L".info{min-width:0;flex:1;}"
        L".name{font-size:14px;font-weight:500;color:#FFFFFF;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;}"
        L".url{font-size:12px;color:#888888;margin-top:3px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;}"
        L".meta{text-align:right;flex-shrink:0;}"
        L".size{font-size:13px;color:#CCCCCC;}"
        L".status{font-size:12px;color:#4CAF50;margin-top:2px;}"
        L".empty{color:#888888;padding:20px 0;}"
        L"</style></head><body>"
        L"<div class='side'><div class='side-title'>Winter</div><div class='pill'>Downloads</div></div>"
        L"<div class='main'><div class='wrap'><h1>Downloads</h1><div class='card'>";

    if (downloads.empty()) {
        html += L"<div class='empty'>No downloads yet.</div>";
    } else {
        for (const auto& d : downloads) {
            html += L"<div class='row'><div class='info'>"
                    L"<div class='name'>" + d.name + L"</div>"
                    L"<div class='url'>" + d.url + L"</div>"
                    L"</div><div class='meta'>"
                    L"<div class='size'>" + d.size + L"</div>"
                    L"<div class='status'>" + d.status + L"</div>"
                    L"</div></div>"
                    L"<div class='actions'>"
                    L"<button data-url=\"" + d.url + L"\" onclick=\"window.chrome.webview.postMessage('pause-download:'+this.dataset.url);\" style='padding:4px 8px;border-radius:4px;border:1px solid #6b6b6b;background:#2a2a2a;color:#ccc;font-size:11px;cursor:pointer;'>Pause</button>"
                    L"<button data-url=\"" + d.url + L"\" onclick=\"window.chrome.webview.postMessage('cancel-download:'+this.dataset.url);\" style='padding:4px 8px;border-radius:4px;border:1px solid #6b6b6b;background:#2a2a2a;color:#ccc;font-size:11px;cursor:pointer;margin-left:4px;'>Cancel</button>"
                    L"</div>";
        }
    }

    html += L"</div></div></div></body></html>";
    return html;
}

} // namespace DownloadsPage
