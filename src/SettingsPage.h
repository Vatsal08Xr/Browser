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
    const wchar_t* chkDark = Settings::IsDarkMode() ? L"checked" : L"";
    const wchar_t* chkAd = Settings::IsAdBlockEnabled() ? L"checked" : L"";
    auto sm = Settings::GetStartupMode();
    const wchar_t* stNew = (sm == Settings::StartupMode::NewTab) ? L"checked" : L"";
    const wchar_t* stCont = (sm == Settings::StartupMode::ContinueSession) ? L"checked" : L"";
    const wchar_t* stUrl = (sm == Settings::StartupMode::SpecificUrl) ? L"checked" : L"";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'>"
        L"<title>Settings</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bg; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable Text','Segoe UI',sans-serif;"
        L"padding:48px 24px;display:flex;justify-content:center;}"
        L".card{width:100%;max-width:520px;}"
        L"h1{font-size:26px;font-weight:600;margin-bottom:28px;}"
        L".group{background:"; html += surface; html += L";border:1px solid "; html += border;
        html += L";border-radius:10px;padding:16px 18px;margin-bottom:14px;}"
        L".row{display:flex;align-items:center;justify-content:space-between;gap:16px;}"
        L".label{font-size:14px;font-weight:500;}"
        L".sub{font-size:12px;color:"; html += muted; html += L";margin-top:2px;}"
        L"select{padding:8px 12px;font-size:13.5px;border-radius:6px;"
        L"border:1px solid "; html += border; html += L";background:"; html += bg;
        html += L";color:"; html += fg; html += L";outline:none;cursor:pointer;}"
        L"input[type=checkbox]{width:18px;height:18px;accent-color:#3b82f6;cursor:pointer;}"
        L".status{margin-top:12px;font-size:13px;color:#3b82f6;opacity:0;transition:opacity .2s;}"
        L"</style></head><body><div class='card'>"
        L"<h1>Settings</h1>"
        L"<div class='group'><div class='row'>"
        L"<div><div class='label'>Search Engine</div><div class='sub'>Default engine for Omnibox &amp; New Tab</div></div>"
        L"<select id='engine' onchange=\"post('engine:'+this.value)\">"
        L"<option value='duckduckgo' "; html += selDDG; html += L">DuckDuckGo</option>"
        L"<option value='google' "; html += selGoo; html += L">Google</option>"
        L"<option value='bing' "; html += selBin; html += L">Bing</option>"
        L"</select></div></div>"
        L"<div class='group'><div class='row'>"
        L"<div><div class='label'>Dark Mode</div><div class='sub'>Use dark theme for sidebar and pages</div></div>"
        L"<input type='checkbox' "; html += chkDark; html += L" onchange=\"post(this.checked?'theme:dark':'theme:light');\">"
        L"</div></div>"
        L"<div class='group'><div class='row'>"
        L"<div><div class='label'>Ad &amp; Tracker Blocker</div><div class='sub'>Block known ad networks at the network level</div></div>"
        L"<input type='checkbox' "; html += chkAd; html += L" onchange=\"post(this.checked?'adblock:on':'adblock:off')\">"
        L"</div></div>"
        L"<div class='group'>"
        L"<div class='label' style='margin-bottom:10px;'>On Startup</div>"
        L"<div style='display:flex;flex-direction:column;gap:8px;font-size:13.5px;'>"
        L"<label style='display:flex;align-items:center;gap:8px;cursor:pointer;'><input type='radio' name='st' "; html += stNew; html += L" onchange=\"post('startup:newtab')\"> Open the New Tab page</label>"
        L"<label style='display:flex;align-items:center;gap:8px;cursor:pointer;'><input type='radio' name='st' "; html += stCont; html += L" onchange=\"post('startup:continue')\"> Continue where you left off</label>"
        L"<label style='display:flex;align-items:center;gap:8px;cursor:pointer;'><input type='radio' name='st' "; html += stUrl; html += L" onchange=\"post('startup:url')\"> Open a specific page</label>"
        L"<input type='text' value='"; html += Settings::GetStartupUrl(); html += L"' placeholder='https://example.com' "
        L"style='margin-left:22px;padding:7px 10px;border-radius:6px;border:1px solid "; html += border; html += L";background:"; html += bg; html += L";color:"; html += fg; html += L";outline:none;' "
        L"onchange=\"post('startupUrl:'+this.value)\" "
        L"oninput=\"post('startupUrl:'+this.value)\" "
        L"onkeydown=\"if(event.key==='Enter'){event.preventDefault();post('startupUrl:'+this.value);this.blur();}\">"
        L"</div></div>"
        L"<div class='group'><div class='row'>"
        L"<div><div class='label'>Default Browser</div><div class='sub'>Make Search your default web browser</div></div>"
        L"<button onclick=\"window.chrome.webview.postMessage('open-default-apps')\" "
        L"style='padding:8px 14px;border-radius:6px;border:1px solid "; html += border; html += L";background:"; html += bg; html += L";color:"; html += fg; html += L";cursor:pointer;font-size:13px;'>Set as Default Browser</button>"
        L"</div></div>"
        L"<div id='st' class='status'>Saved</div>"
        L"<script>function post(m){window.chrome.webview.postMessage(m);var s=document.getElementById('st');s.style.opacity=1;setTimeout(()=>s.style.opacity=0,1500);}</script>"
        L"</div></body></html>";
    return html;
}

} // namespace SettingsPage
