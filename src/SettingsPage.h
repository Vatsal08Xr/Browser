#pragma once

#include <string>
#include "Settings.h"

namespace SettingsPage {

inline std::wstring GetHtml(bool dark) {
    const wchar_t* bgMain = dark ? L"#0A0A0A" : L"#FFFFFF";
    const wchar_t* card   = dark ? L"#1A1A1A" : L"#F9FAFB";
    const wchar_t* border = dark ? L"#262626" : L"#E4E4E7";
    const wchar_t* fg     = dark ? L"#FFFFFF" : L"#18181B";
    const wchar_t* muted  = dark ? L"#888888" : L"#71717A";
    const wchar_t* btnBg  = dark ? L"#262626" : L"#E4E4E7";
    const wchar_t* inpBg  = dark ? L"#222222" : L"#FFFFFF";
    const wchar_t* inpBd  = dark ? L"#333333" : L"#D4D4D8";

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

    std::wstring accent = Settings::GetAccentColorHex();

    std::wstring html = L"<!DOCTYPE html><html><head><meta charset='utf-8'><title>Settings</title><style>"
        L":root{--accent:"; html += accent; html += L";}"
        L"*{box-sizing:border-box;margin:0;padding:0}"
        L"body{background:"; html += bgMain; html += L";color:"; html += fg;
        html += L";font-family:'Segoe UI Variable','Inter',sans-serif;font-weight:400;font-size:14px;height:100vh;display:flex;overflow:hidden;}"
        L".side{width:220px;background:"; html += bgMain; html += L";padding:40px 12px 24px 24px;display:flex;flex-direction:column;gap:4px;flex-shrink:0;}"
        L".pill{padding:8px 14px;border-radius:8px;font-size:14px;color:"; html += muted;
        html += L";cursor:pointer;transition:background .15s,color .15s;}"
        L".pill:hover{background:"; html += card; html += L";color:"; html += fg; html += L";}"
        L".pill.active{background:"; html += card; html += L";color:"; html += fg; html += L";font-weight:500;}"
        L".main{flex:1;overflow-y:auto;padding:60px 40px;}"
        L".wrap{width:100%;max-width:720px;margin:0 auto;}"
        L".pane{display:none;}"
        L".pane.active{display:block;}"
        L"h1{font-size:24px;font-weight:600;margin-bottom:20px;}"
        L".sec{font-size:11px;font-weight:600;color:"; html += muted; html += L";letter-spacing:0.6px;margin:24px 0 8px 4px;text-transform:uppercase;}"
        L".card{background:"; html += card; html += L";border-radius:12px;overflow:hidden;margin-bottom:24px;}"
        L".row{display:flex;align-items:center;justify-content:space-between;padding:16px 20px;gap:16px;border-bottom:1px solid "; html += border; html += L";}"
        L".row:last-child{border-bottom:none;}"
        L".lbl{font-size:14px;font-weight:500;}"
        L".sub{font-size:12px;color:"; html += muted; html += L";margin-top:3px;}"
        L"select{padding:8px 12px;font-size:13px;border-radius:8px;border:1px solid "; html += inpBd;
        html += L";background:"; html += inpBg; html += L";color:"; html += fg; html += L";outline:none;cursor:pointer;}"
        L"input[type=text]{width:100%;padding:10px 12px;font-size:13px;border-radius:8px;border:1px solid "; html += inpBd;
        html += L";background:"; html += inpBg; html += L";color:"; html += fg; html += L";outline:none;}"
        L"body.light,body.light .side{background:#F5F5F7;color:#1D1D1F;}"
        L"body.light .pill{color:#6E6E73;}"
        L"body.light .pill:hover,body.light .pill.active{background:#E5E5EA;color:#1D1D1F;}"
        L"body.light .card{background:#FFFFFF;border:1px solid #E5E5EA;}"
        L"body.light .row,body.light td,body.light th{border-bottom-color:#E5E5EA;}"
        L"body.light .sub,body.light .sec{color:#6E6E73;}"
        L"body.light select,body.light input[type=text]{background:#FFFFFF;color:#1D1D1F;border-color:#D1D1D6;}"
        L"body.light kbd{background:#F0F0F5;border-color:#D1D1D6;color:#1D1D1F;}"
        L"input[type=text]:focus{border-color:var(--accent);}"
        L"input[type=radio]{appearance:none;-webkit-appearance:none;width:18px;height:18px;border-radius:50%;border:1.5px solid #666;background:transparent;cursor:pointer;position:relative;flex-shrink:0;transition:border-color .15s,background .15s;}"
        L"input[type=radio]:checked{border-color:var(--accent);background:var(--accent);}"
        L"input[type=radio]:checked:after{content:'';position:absolute;top:4px;left:4px;width:7px;height:7px;border-radius:50%;background:#fff;}"
        L"button{padding:8px 16px;border-radius:8px;border:none;background:"; html += btnBg;
        html += L";color:"; html += fg; html += L";cursor:pointer;font-size:13px;font-weight:500;transition:opacity .15s;}"
        L"button:hover{opacity:0.85;}"
        L".sw{position:relative;width:40px;height:22px;flex-shrink:0;}"
        L".sw input{opacity:0;width:0;height:0;}"
        L".sl{position:absolute;inset:0;background:#3f3f46;border-radius:22px;cursor:pointer;transition:background .2s;}"
        L".sl:before{content:'';position:absolute;height:16px;width:16px;left:3px;bottom:3px;background:#fff;border-radius:50%;transition:transform .2s;}"
        L".sw input:checked+.sl{background:var(--accent);}"
        L".sw input:checked+.sl:before{transform:translateX(18px);}"
        L".dots{display:flex;align-items:center;gap:10px;flex-wrap:wrap;}"
        L".dot{width:22px;height:22px;border-radius:50%;cursor:pointer;border:2px solid transparent;transition:transform .15s,border-color .15s;}"
        L".dot:hover{transform:scale(1.12);}"
        L".dot.active{border-color:#fff;box-shadow:0 0 0 2px var(--accent);}"
        L"body.light .dot.active{border-color:#1D1D1F;}"
        L"table{width:100%;border-collapse:collapse;}"
        L"th{text-align:left;font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:0.6px;color:"; html += muted; html += L";padding:12px 20px;border-bottom:1px solid "; html += border; html += L";}"
        L"td{padding:13px 20px;border-bottom:1px solid "; html += border; html += L";vertical-align:middle;}"
        L"tr:last-child td{border-bottom:none;}"
        L"kbd{display:inline-block;padding:4px 10px;border-radius:6px;background:#262626;border:1px solid #383838;font-family:'Segoe UI Variable',monospace;font-size:12px;}"
        L".toast{position:fixed;bottom:24px;right:28px;background:var(--accent);color:#fff;padding:10px 18px;border-radius:8px;font-size:13px;font-weight:500;opacity:0;transition:opacity .2s;pointer-events:none;}"
        L"</style></head><body class='"; html += (Settings::IsDarkMode() ? L"" : L"light"); html += L"'>"
        L"<div class='side'>"
        L"<div class='pill active' onclick=\"show('general',this)\">General</div>"
        L"<div class='pill' onclick=\"show('appearance',this)\">Appearance</div>"
        L"<div class='pill' onclick=\"show('tabs',this)\">Tabs</div>"
        L"<div class='pill' onclick=\"show('search',this)\">Search</div>"
        L"<div class='pill' onclick=\"show('privacy',this)\">Privacy</div>"
        L"<div class='pill' onclick=\"show('shortcuts',this)\">Keyboard Shortcuts</div>"
        L"</div><div class='main'><div class='wrap'>"

        L"<div id='general' class='pane active'><h1>General</h1>"
        L"<div class='sec'>On Startup</div><div class='card'>"
        L"<label class='row' style='cursor:pointer;'><span>Open the New Tab page</span><input type='radio' name='st' "; html += stNew; html += L" onchange=\"post('startup:newtab')\"></label>"
        L"<label class='row' style='cursor:pointer;'><span>Continue where you left off</span><input type='radio' name='st' "; html += stCont; html += L" onchange=\"post('startup:continue')\"></label>"
        L"<div class='row' style='flex-direction:column;align-items:stretch;gap:12px;'>"
        L"<label style='display:flex;justify-content:space-between;align-items:center;cursor:pointer;'><span>Open a specific page</span><input type='radio' name='st' "; html += stUrl; html += L" onchange=\"post('startup:url')\"></label>"
        L"<input type='text' value='"; html += Settings::GetStartupUrl(); html += L"' placeholder='https://example.com' "
        L"onchange=\"post('startupUrl:'+this.value)\" oninput=\"post('startupUrl:'+this.value)\" "
        L"onkeydown=\"if(event.key==='Enter'){event.preventDefault();post('startupUrl:'+this.value);this.blur();}\">"
        L"</div></div>"
        L"<div class='sec'>Default Browser</div><div class='card'><div class='row'>"
        L"<div><div class='lbl'>Default Web Browser</div><div class='sub'>Open Windows Default Apps to set Winter</div></div>"
        L"<button onclick=\"post('open-default-apps')\">Set as Default</button>"
        L"</div></div></div>"

        L"<div id='appearance' class='pane'><h1>Appearance</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Dark Mode</div><div class='sub'>Deep black sidebar and dark internal pages</div></div>"
        L"<label class='sw'><input type='checkbox' "; html += chkDark; html += L" onchange=\"document.body.classList.toggle('light',!this.checked);post(this.checked?'theme:dark':'theme:light')\"><span class='sl'></span></label>"
        L"</div><div class='row'>"
        L"<div><div class='lbl'>Accent Color</div><div class='sub'>Used for active tab indicator, Omnibox focus ring, and toggles</div></div>"
        L"<div class='dots'>";

    static const wchar_t* kAccentPalette[] = {
        L"#3B82F6", L"#60A5FA", L"#A78BFA", L"#F472B6",
        L"#F87171", L"#FB923C", L"#FBBF24", L"#34D399"
    };
    for (const wchar_t* hex : kAccentPalette) {
        std::wstring h(hex);
        bool isActive = (_wcsicmp(h.c_str(), accent.c_str()) == 0);
        html += L"<div class='dot";
        if (isActive) html += L" active";
        html += L"' style='background:" + h + L"' onclick=\"setAccent('" + h + L"',this)\"></div>";
    }

    html +=
        L"</div></div></div></div>"

        L"<div id='tabs' class='pane'><h1>Tabs</h1>"
        L"<div class='card'><div class='row'>"
        L"<div><div class='lbl'>Tab Hibernation (Memory Saver)</div><div class='sub'>Hibernate inactive tabs to free RAM</div></div>"
        L"<select onchange=\"post('hibernate:'+this.value)\">"
        L"<option value='0'"; html += (Settings::GetHibernateMinutes() == 0 ? L" selected" : L""); html += L">Off</option>"
        L"<option value='5'"; html += (Settings::GetHibernateMinutes() == 5 ? L" selected" : L""); html += L">5 minutes</option>"
        L"<option value='15'"; html += (Settings::GetHibernateMinutes() == 15 ? L" selected" : L""); html += L">15 minutes</option>"
        L"<option value='30'"; html += (Settings::GetHibernateMinutes() == 30 ? L" selected" : L""); html += L">30 minutes</option>"
        L"<option value='60'"; html += (Settings::GetHibernateMinutes() == 60 ? L" selected" : L""); html += L">60 minutes</option>"
        L"</select></div><div class='row'>"
        L"<div><div class='lbl'>Enable Workspaces</div><div class='sub'>Show the Workspace switcher in the sidebar</div></div>"
        L"<label class='sw'><input type='checkbox' "; html += (Settings::IsWorkspacesEnabled() ? L"checked" : L""); html += L" onchange=\"post(this.checked?'workspaces:on':'workspaces:off')\"><span class='sl'></span></label>"
        L"</div><div class='row'>"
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
        L"<div><div class='lbl'>Clear Browsing Data</div><div class='sub'>Clear saved history, cache, and cookies</div></div>"
        L"<button onclick=\"clearBrowsingData()\">Clear Browsing Data</button>"
        L"</div></div></div>"

        L"<div id='shortcuts' class='pane'><h1>Keyboard Shortcuts</h1>"
        L"<div class='card'><table>"
        L"<thead><tr><th>Action</th><th>Shortcut</th><th style='text-align:right;'>Rebind</th></tr></thead><tbody>";

    for (const auto& s : Settings::GetShortcuts()) {
        html += L"<tr><td><div class='lbl'>" + s.label + L"</div></td>"
                L"<td><kbd>" + s.keys + L"</kbd></td>"
                L"<td style='text-align:right;'><button class='btn' onclick=\"rebind(this,'" + s.action + L"')\">Edit</button></td></tr>";
    }

    html +=
        L"</tbody></table></div></div>"
        L"</div></div><div id='st' class='toast'>Saved</div>"
        L"<script>"
        L"function showToast(msg){var s=document.getElementById('st');s.textContent=msg||'Saved';s.style.opacity=1;clearTimeout(window.__tId);window.__tId=setTimeout(()=>s.style.opacity=0,1800);}"
        L"function setAccent(hex,el){document.documentElement.style.setProperty('--accent',hex);document.querySelectorAll('.dot').forEach(d=>d.classList.remove('active'));el.classList.add('active');post('accent:'+hex);}"
        L"function clearBrowsingData(){window.chrome.webview.postMessage('clear-browsing-data');showToast('Browsing data cleared');}"
        L"function rebind(btn,act){"
        L"var kbd=btn.closest('tr').querySelector('kbd');"
        L"var prev=kbd.textContent;"
        L"btn.textContent='Press keys...';"
        L"function onKey(e){"
        L"e.preventDefault();e.stopPropagation();"
        L"if(['Control','Shift','Alt','Meta'].includes(e.key))return;"
        L"if(e.key==='Escape'&&!e.ctrlKey&&!e.shiftKey&&!e.altKey){kbd.textContent=prev;btn.textContent='Edit';document.removeEventListener('keydown',onKey,true);return;}"
        L"var p=[];if(e.ctrlKey)p.push('Ctrl');if(e.shiftKey)p.push('Shift');if(e.altKey)p.push('Alt');"
        L"var k=e.key===' '?'Space':(e.key.length===1?e.key.toUpperCase():e.key);"
        L"p.push(k);var c=p.join('+');kbd.textContent=c;btn.textContent='Edit';"
        L"document.removeEventListener('keydown',onKey,true);"
        L"post('shortcut:'+act+'='+c);"
        L"}"
        L"document.addEventListener('keydown',onKey,true);"
        L"}"
        L"function show(id,el){document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));"
        L"document.querySelectorAll('.pill').forEach(n=>n.classList.remove('active'));"
        L"document.getElementById(id).classList.add('active');el.classList.add('active');}"
        L"function post(m){window.chrome.webview.postMessage(m);showToast('Saved');}"
        L"</script></body></html>";
    return html;
}

} // namespace SettingsPage
