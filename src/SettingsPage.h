#pragma once

#include <string>
#include "Settings.h"

namespace SettingsPage {

inline std::wstring GetHtml(bool dark) {
    const wchar_t* bgMain = dark ? L"#0A0A0A" : L"#FFFFFF";
    const wchar_t* bgSide = dark ? L"#111111" : L"#F4F4F5";
    const wchar_t* card   = dark ? L"#1A1A1A" : L"#F9FAFB";
    const wchar_t* border = dark ? L"#262626" : L"#E4E4E7";
    const wchar_t* fg     = dark ? L"#FFFFFF" : L"#18181B";
    const wchar_t* muted  = dark ? L"#888888" : L"#71717A";
    const wchar_t* navAct = dark ? L"#1F1F1F" : L"#E4E4E7";

    auto eng = Settings::GetSearchEngine();
    const wchar_t* selDDG = (eng == Settings::SearchEngine::DuckDuckGo) ? L"selected" : L"";
    const wchar_t* selGoo = (eng == Settings::SearchEngine::Google) ? L"selected" : L"";
    const wchar_t* selBin = (eng == Settings::SearchEngine::Bing) ? L"selected" : L"";
    const wchar_t* chkDark = Settings::IsDarkMode() ? L"checked" : L"";
    const wchar_t* chkAd   = Settings::IsAdBlockEnabled() ? L"checked" : L"";
    auto sm = Settings::GetStartupMode();
    const wchar_t* stNew  = (sm == Settings::StartupMode::NewTab) ? L"checked" : L"";
    const wchar_t* stCont = (sm == Settings::StartupMode::ContinueSession) ? L"checked" : L"";
    const wchar_t* stUrl  = (sm == Settings::StartupMode::SpecificUrl) ? L"checked" : L"";

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'><title>Settings</title><style>"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bgMain; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable','Inter',-apple-system,sans-serif;height:100vh;display:flex;overflow:hidden;}"
        L".side{width:200px;background:"; html += bgSide; html += L";border-right:1px solid "; html += border;
        html += L";padding:24px 12px;display:flex;flex-direction:column;gap:4px;flex-shrink:0;}"
        L".side h2{font-size:13px;font-weight:600;color:"; html += muted; html += L";padding:0 10px 12px;letter-spacing:0.4px;}"
        L".nav{padding:8px 12px;border-radius:8px;font-size:13.5px;color:"; html += muted;
        html += L";cursor:pointer;transition:background .15s,color .15s;}"
        L".nav:hover{background:"; html += navAct; html += L";color:"; html += fg; html += L";}"
        L".nav.active{background:"; html += navAct; html += L";color:"; html += fg; html += L";font-weight:500;}"
        L".main{flex:1;overflow-y:auto;padding:40px 48px;}"
        L".pane{display:none;max-width:620px;}"
        L".pane.active{display:block;}"
        L"h1{font-size:22px;font-weight:600;margin-bottom:20px;}"
        L".sec{font-size:11px;font-weight:600;color:"; html += muted; html += L";letter-spacing:0.6px;margin:20px 0 8px 4px;text-transform:uppercase;}"
        L".card{background:"; html += card; html += L";border:1px solid "; html += border;
        html += L";border-radius:12px;overflow:hidden;margin-bottom:14px;}"
        L".row{display:flex;align-items:center;justify-content:space-between;padding:14px 18px;gap:16px;border-bottom:1px solid "; html += border; html += L";}"
        L".row:last-child{border-bottom:none;}"
        L".lbl{font-size:14px;font-weight:500;}"
        L".sub{font-size:12px;color:"; html += muted; html += L";margin-top:2px;}"
        L"select,input[type=text]{padding:7px 11px;font-size:13px;border-radius:8px;border:1px solid "; html += border;
        html += L";background:"; html += bgMain; html += L";color:"; html += fg; html += L";outline:none;}"
        L"button{padding:7px 14px;border-radius:8px;border:1px solid "; html += border;
        html += L";background:"; html += bgMain; html += L";color:"; html += fg; html += L";cursor:pointer;font-size:13px;font-weight:500;}"
        L"button:hover{border-color:#3b82f6;}"
        L".sw{position:relative;width:40px;height:22px;flex-shrink:0;}"
        L".sw input{opacity:0;width:0;height:0;}"
        L".sl{position:absolute;inset:0;background:#3f3f46;border-radius:22px;cursor:pointer;transition:background .2s;}"
        L".sl:before{content:'';position:absolute;height:16px;width:16px;left:3px;bottom:3px;background:#fff;border-radius:50%;transition:transform .2s;}"
        L".sw input:checked+.sl{background:#3b82f6;}"
        L".sw input:checked+.sl:before{transform:translateX(18px);}"
        L".toast{position:fixed;bottom:20px;right:24px;background:#3b82f6;color:#fff;padding:8px 16px;border-radius:8px;font-size:13px;opacity:0;transition:opacity .2s;pointer-events:none;}"
        L"</style></head><body>"
        L"<div class='side'><h2>Settings</h2>"
        L"<div class='nav active' onclick=\"show('general',this)\">General</div>"
        L"<div class='nav' onclick=\"show('appearance',this)\">Appearance</div>"
        L"<div class='nav' onclick=\"show('tabs',this)\">Tabs</div>"
        L"<div class='nav' onclick=\"show('search',this)\">Search</div>"
        L"<div class='nav' onclick=\"show('privacy',this)\">Privacy</div>"
        L"<div class='nav' onclick=\"show('advanced',this)\">Advanced</div>"
        L"</div><div class='main'>"

        L"<div id='general' class='pane active'><h1>General</h1>"
        L"<div class='sec'>On Startup</div><div class='card'>"
        L"<label class='row' style='cursor:pointer;'><span>Open the New Tab page</span><input type='radio' name='st' "; html += stNew; html += L" onchange=\"post('startup:newtab')\"></label>"
        L"<label class='row' style='cursor:pointer;'><span>Continue where you left off</span><input type='radio' name='st' "; html += stCont; html += L" onchange=\"post('startup:continue')\"></label>"
        L"<div class='row' style='flex-direction:column;align-items:stretch;gap:10px;'>"
        L"<label style='display:flex;justify-content:space-between;cursor:pointer;'><span>Open a specific page</span><input type='radio' name='st' "; html += stUrl; html += L" onchange=\"post('startup:url')\"></label>"
        L"<input type='text' value='"; html += Settings::GetStartupUrl(); html += L"' placeholder='https://example.com' "
        L"onchange=\"post('startupUrl:'+this.value)\" oninput=\"post('startupUrl:'+this.value)\" "
        L"onkeydown=\"if(event.key==='Enter'){event.preventDefault();post('startupUrl:'+this.value);this.blur();}\">"
        L"</div></div>"
        L"<div class='sec'>Default Browser</div><div class='card'><div class='row'>"
        L"<div><div class='lbl'>Default Web Browser</div><div class='sub'>Open Windows Default Apps to set Search</div></div>"
        L"<button onclick=\"post('open-default-apps')\">Set as Default</button>"
        L"</div></div></div>"

        L"<div id='appearance' class='pane'><h1>Appearance</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Dark Mode</div><div class='sub'>Deep black sidebar and dark internal pages</div></div>"
        L"<label class='sw'><input type='checkbox' "; html += chkDark; html += L" onchange=\"post(this.checked?'theme:dark':'theme:light')\"><span class='sl'></span></label>"
        L"</div></div></div>"

        L"<div id='tabs' class='pane'><h1>Tabs</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Pinned Tabs</div><div class='sub'>Right-click any tab to pin it as a 40x40 square at the top</div></div>"
        L"</div><div class='row'>"
        L"<div><div class='lbl'>Lazy Restoration</div><div class='sub'>Restored tabs stay unloaded until clicked to save RAM</div></div>"
        L"</div></div></div>"

        L"<div id='search' class='pane'><h1>Search</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Default Search Engine</div><div class='sub'>Used by the Omnibox and New Tab page</div></div>"
        L"<select onchange=\"post('engine:'+this.value)\">"
        L"<option value='duckduckgo' "; html += selDDG; html += L">DuckDuckGo</option>"
        L"<option value='google' "; html += selGoo; html += L">Google</option>"
        L"<option value='bing' "; html += selBin; html += L">Bing</option>"
        L"</select></div></div></div>"

        L"<div id='privacy' class='pane'><h1>Privacy</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Ad &amp; Tracker Blocker</div><div class='sub'>Block known ad networks at the network level</div></div>"
        L"<label class='sw'><input type='checkbox' "; html += chkAd; html += L" onchange=\"post(this.checked?'adblock:on':'adblock:off')\"><span class='sl'></span></label>"
        L"</div><div class='row'>"
        L"<div><div class='lbl'>Clear Browsing Data</div><div class='sub'>Remove all saved history entries</div></div>"
        L"<button onclick=\"post('clear-history')\">Clear History</button>"
        L"</div></div></div>"

        L"<div id='advanced' class='pane'><h1>Advanced</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Search for Windows</div><div class='sub'>Native Win32 + Direct2D + WebView2</div></div>"
        L"<span style='color:"; html += muted; html += L";font-size:13px;'>v0.1.0</span>"
        L"</div></div></div>"

        L"</div><div id='st' class='toast'>Saved</div>"
        L"<script>"
        L"function show(id,el){document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));"
        L"document.querySelectorAll('.nav').forEach(n=>n.classList.remove('active'));"
        L"document.getElementById(id).classList.add('active');el.classList.add('active');}"
        L"function post(m){window.chrome.webview.postMessage(m);var s=document.getElementById('st');s.style.opacity=1;setTimeout(()=>s.style.opacity=0,1400);}"
        L"</script></body></html>";
    return html;
}

} // namespace SettingsPage
