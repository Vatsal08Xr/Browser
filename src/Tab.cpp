#include "Tab.h"
#include "AdBlock.h"
#include "ComCallback.h"
#include "Design.h"
#include "NewTabPage.h"
#include "BookmarksPage.h"
#include "DownloadsPage.h"
#include "HistoryPage.h"
#include "Settings.h"
#include "SettingsPage.h"
#include "Storage.h"
#include <wincodec.h>
#include <wincred.h>
#include <shellapi.h>
#include <fstream>

using Microsoft::WRL::ComPtr;

Tab::Tab(uint64_t id, const std::wstring& url)
    : id_(id), url_(url) {}

Tab::~Tab() {
    find_.Reset();
    if (controller_) {
        controller_->Close();
        controller_.Reset();
    }
    webview_.Reset();
    env_.Reset();
}

void Tab::EnsureWebView(
    HWND parentHwnd,
    ICoreWebView2Environment* env,
    const RECT& bounds,
    std::function<void(Tab*)> onStateChanged,
    std::function<bool(UINT vk, bool ctrl, bool alt)> onAccelerator,
    std::function<void(const std::wstring&, const std::wstring&, INT64, INT64, bool)> onDownload
) {
    if (controller_ || isInitializing_ || !env) return;
    isInitializing_ = true;
    TouchActive();
    env_ = env;

    env->CreateCoreWebView2Controller(
        parentHwnd,
        MakeCallback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [this, parentHwnd, env, bounds, onStateChanged, onAccelerator, onDownload](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                isInitializing_ = false;
                if (FAILED(result) || !controller) return result;

                controller_ = controller;
                controller_->get_CoreWebView2(&webview_);
                controller_->put_Bounds(bounds);
                controller_->put_IsVisible(isVisible_ ? TRUE : FALSE);
                UINT dpi = GetDpiForWindow(parentHwnd);
                if (dpi > 0) SetRasterizationScale(static_cast<double>(dpi) / 96.0);
                UpdateBackgroundColor(Settings::IsDarkMode());
                if (onStateChanged) onStateChanged(this);
                PostMessageW(parentHwnd, WM_SIZE, 0, 0);

                if (onAccelerator) {
                    EventRegistrationToken accelToken;
                    controller_->add_AcceleratorKeyPressed(
                        MakeCallback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
                            [onAccelerator](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT {
                                COREWEBVIEW2_KEY_EVENT_KIND kind;
                                if (FAILED(args->get_KeyEventKind(&kind))) return S_OK;
                                if (kind != COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN &&
                                    kind != COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) {
                                    return S_OK;
                                }
                                UINT vk = 0;
                                if (FAILED(args->get_VirtualKey(&vk))) return S_OK;
                                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                                bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                                if (onAccelerator(vk, ctrl, alt)) {
                                    args->put_Handled(TRUE);
                                }
                                return S_OK;
                            }
                        ).Get(),
                        &accelToken
                    );
                }

                if (webview_) {
                    ComPtr<ICoreWebView2Settings> settings;
                    if (SUCCEEDED(webview_->get_Settings(&settings)) && settings) {
                        settings->put_IsStatusBarEnabled(FALSE);
                        settings->put_AreDefaultContextMenusEnabled(TRUE);
                        ComPtr<ICoreWebView2Settings4> settings4;
                        if (SUCCEEDED(settings->QueryInterface(IID_ICoreWebView2Settings4, reinterpret_cast<void**>(settings4.GetAddressOf()))) && settings4) {
                            settings4->put_IsPasswordAutosaveEnabled(TRUE);
                            settings4->put_IsGeneralAutofillEnabled(TRUE);
                        }
                    }

                    EventRegistrationToken token;
                    webview_->add_DocumentTitleChanged(
                        MakeCallback<ICoreWebView2DocumentTitleChangedEventHandler>(
                            [this, onStateChanged](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                                LPWSTR rawTitle = nullptr;
                                if (SUCCEEDED(sender->get_DocumentTitle(&rawTitle)) && rawTitle) {
                                    title_ = rawTitle;
                                    CoTaskMemFree(rawTitle);
                                    if (onStateChanged) onStateChanged(this);
                                }
                                return S_OK;
                            }
                        ).Get(),
                        &token
                    );

                    webview_->add_NavigationStarting(
                        MakeCallback<ICoreWebView2NavigationStartingEventHandler>(
                            [this, onStateChanged](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                                isLoading_ = true;
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                    std::wstring next(uri);
                                    CoTaskMemFree(uri);
                                    if (next.rfind(L"data:", 0) != 0 &&
                                        !(next == L"about:blank" && url_.rfind(L"search://", 0) == 0)) {
                                        url_ = next;
                                    }
                                }
                                if (onStateChanged) onStateChanged(this);
                                return S_OK;
                            }
                        ).Get(),
                        &token
                    );

                    webview_->add_NavigationCompleted(
                        MakeCallback<ICoreWebView2NavigationCompletedEventHandler>(
                            [this, onStateChanged](ICoreWebView2* sender, ICoreWebView2NavigationCompletedEventArgs*) -> HRESULT {
                                isLoading_ = false;
                                if (pendingScrollY_ > 0) {
                                    int targetY = pendingScrollY_;
                                    pendingScrollY_ = -1;
                                    scrollY_ = targetY;
                                    std::wstring js = L"(function(y){var t=0;function go(){window.scrollTo(0,y);if(Math.abs(window.scrollY-y)>20&&t++<10)setTimeout(go,120);}requestAnimationFrame(go);})(" + std::to_wstring(targetY) + L");";
                                    sender->ExecuteScript(js.c_str(), nullptr);
                                } else {
                                    scrollY_ = 0;
                                }
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(sender->get_Source(&uri)) && uri) {
                                    std::wstring next(uri);
                                    CoTaskMemFree(uri);
                                    if (next.rfind(L"data:", 0) != 0 &&
                                        !(next == L"about:blank" && url_.rfind(L"search://", 0) == 0)) {
                                        url_ = next;
                                        Storage::AddHistory(url_, title_);
                                    }
                                }
                                if (onStateChanged) onStateChanged(this);
                                return S_OK;
                            }
                        ).Get(),
                        &token
                    );

                    // 1. Network-level Ad & Tracker Blocking
                    webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                    EventRegistrationToken blockToken;
                    webview_->add_WebResourceRequested(
                        MakeCallback<ICoreWebView2WebResourceRequestedEventHandler>(
                            [env](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                ComPtr<ICoreWebView2WebResourceRequest> req;
                                if (FAILED(args->get_Request(&req)) || !req) return S_OK;
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(req->get_Uri(&uri)) && uri) {
                                    if (Settings::IsAdBlockEnabled() && AdBlock::IsBlockedUrl(uri)) {
                                        ComPtr<ICoreWebView2WebResourceResponse> resp;
                                        if (SUCCEEDED(env->CreateWebResourceResponse(nullptr, 403, L"Blocked", L"", &resp)) && resp) {
                                            args->put_Response(resp.Get());
                                        }
                                    }
                                    CoTaskMemFree(uri);
                                }
                                return S_OK;
                            }
                        ).Get(),
                        &blockToken
                    );

                    // 2. Favicon changed handler (ICoreWebView2_15)
                    ComPtr<ICoreWebView2_15> webview15;
                    if (SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_15, reinterpret_cast<void**>(webview15.GetAddressOf()))) && webview15) {
                        EventRegistrationToken favToken;
                        webview15->add_FaviconChanged(
                            MakeCallback<ICoreWebView2FaviconChangedEventHandler>(
                                [this, webview15, onStateChanged](ICoreWebView2*, IUnknown*) -> HRESULT {
                                    if (url_.rfind(L"search://", 0) == 0) return S_OK;
                                    webview15->GetFavicon(
                                        COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG,
                                        MakeCallback<ICoreWebView2GetFaviconCompletedHandler>(
                                            [this, onStateChanged](HRESULT hr, IStream* stream) -> HRESULT {
                                                if (FAILED(hr) || !stream) return S_OK;
                                                ComPtr<IWICImagingFactory> wic;
                                                if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return S_OK;
                                                ComPtr<IWICBitmapDecoder> decoder;
                                                if (FAILED(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder))) return S_OK;
                                                ComPtr<IWICBitmapFrameDecode> frame;
                                                if (FAILED(decoder->GetFrame(0, &frame))) return S_OK;
                                                ComPtr<IWICFormatConverter> conv;
                                                if (FAILED(wic->CreateFormatConverter(&conv))) return S_OK;
                                                if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return S_OK;
                                                UINT w = 0, h = 0;
                                                conv->GetSize(&w, &h);
                                                if (w > 0 && h > 0) {
                                                    faviconW_ = w;
                                                    faviconH_ = h;
                                                    faviconPixels_.resize(w * h * 4);
                                                    if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(faviconPixels_.size()), faviconPixels_.data()))) {
                                                        faviconDirty_ = true;
                                                        if (onStateChanged) onStateChanged(this);
                                                    }
                                                }
                                                return S_OK;
                                            }
                                        ).Get()
                                    );
                                    return S_OK;
                                }
                            ).Get(),
                            &favToken
                        );
                    }

                    // 2b. User scripts from %LOCALAPPDATA%\WinterBrowser\scripts\*.js
                    {
                        wchar_t localAppData[MAX_PATH] = {};
                        if (GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH) > 0) {
                            std::wstring dir = std::wstring(localAppData) + L"\\WinterBrowser\\scripts";
                            CreateDirectoryW((std::wstring(localAppData) + L"\\SearchBrowser").c_str(), nullptr);
                            CreateDirectoryW(dir.c_str(), nullptr);
                            WIN32_FIND_DATAW fd;
                            HANDLE hFind = FindFirstFileW((dir + L"\\*.js").c_str(), &fd);
                            if (hFind != INVALID_HANDLE_VALUE) {
                                do {
                                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                                        std::wstring full = dir + L"\\" + fd.cFileName;
                                        int len = WideCharToMultiByte(CP_UTF8, 0, full.c_str(), -1, nullptr, 0, nullptr, nullptr);
                                        std::string utf8Path(len > 0 ? len - 1 : 0, '\0');
                                        WideCharToMultiByte(CP_UTF8, 0, full.c_str(), -1, utf8Path.data(), len, nullptr, nullptr);
                                        std::ifstream f(utf8Path, std::ios::binary);
                                        if (f.is_open()) {
                                            std::string js((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                                            if (!js.empty()) {
                                                int wlen = MultiByteToWideChar(CP_UTF8, 0, js.data(), static_cast<int>(js.size()), nullptr, 0);
                                                std::wstring wjs(wlen, L'\0');
                                                MultiByteToWideChar(CP_UTF8, 0, js.data(), static_cast<int>(js.size()), wjs.data(), wlen);
                                                webview_->AddScriptToExecuteOnDocumentCreated(wjs.c_str(), nullptr);
                                            }
                                        }
                                    }
                                } while (FindNextFileW(hFind, &fd));
                                FindClose(hFind);
                            }
                        }
                    }

                    // 3. Thin, minimal scrollbar styling + password submit hook
                    webview_->AddScriptToExecuteOnDocumentCreated(
                        L"(function(){"
                        L"var s=document.createElement('style');"
                        L"s.textContent='::-webkit-scrollbar{width:8px;height:8px;}"
                        L"::-webkit-scrollbar-track{background:transparent;}"
                        L"::-webkit-scrollbar-thumb{background:rgba(128,128,128,0.35);border-radius:4px;}"
                        L"::-webkit-scrollbar-thumb:hover{background:rgba(128,128,128,0.55);}';"
                        L"(document.head||document.documentElement).appendChild(s);"
                        L"document.addEventListener('submit',function(e){"
                        L"var f=e.target;if(!f)return;"
                        L"var p=f.querySelector('input[type=password]');"
                        L"if(!p||!p.value)return;"
                        L"var u=f.querySelector('input[type=email],input[type=text],input[name*=user]');"
                        L"if(window.chrome&&window.chrome.webview){"
                        L"window.chrome.webview.postMessage('save-cred:'+location.host+'\\t'+(u?u.value:'')+'\\t'+p.value);"
                        L"}},true);"
                        L"var gx=0,gy=0,gt=null,gCool=0,ty0=0,tx0=0;"
                        L"function gSnap(){var el=document.documentElement;if(!el)return;el.style.transition='transform 0.38s cubic-bezier(0.175,0.885,0.32,1.275)';el.style.transform='translate3d(0,0,0)';"
                        L"var now=Date.now();if(now>=gCool){"
                        L"if(gx>100){gCool=now+600;if(window.chrome&&window.chrome.webview)window.chrome.webview.postMessage('nav:back');}"
                        L"else if(gx<-100){gCool=now+600;if(window.chrome&&window.chrome.webview)window.chrome.webview.postMessage('nav:forward');}"
                        L"else if(gy>100&&window.scrollY===0){gCool=now+1000;if(window.chrome&&window.chrome.webview)window.chrome.webview.postMessage('nav:reload');}"
                        L"}gx=0;gy=0;}"
                        L"window.addEventListener('wheel',function(e){"
                        L"var el=document.documentElement;if(!el)return;"
                        L"if(Math.abs(e.deltaX)>Math.abs(e.deltaY)&&Math.abs(e.deltaX)>4){"
                        L"gx=Math.max(-160,Math.min(160,gx-e.deltaX*0.6));el.style.transition='none';el.style.transform='translate3d('+gx+'px,0,0)';"
                        L"clearTimeout(gt);gt=setTimeout(gSnap,120);"
                        L"}else if(window.scrollY===0&&e.deltaY<-4){"
                        L"gy=Math.min(150,gy-e.deltaY*0.5);el.style.transition='none';el.style.transform='translate3d(0,'+gy+'px,0)';"
                        L"clearTimeout(gt);gt=setTimeout(gSnap,120);"
                        L"}},{passive:true});"
                        L"window.addEventListener('touchstart',function(e){if(e.touches.length===1){tx0=e.touches[0].clientX;ty0=e.touches[0].clientY;}},{passive:true});"
                        L"window.addEventListener('touchmove',function(e){if(e.touches.length!==1)return;var dx=e.touches[0].clientX-tx0,dy=e.touches[0].clientY-ty0,el=document.documentElement;if(!el)return;"
                        L"if(Math.abs(dx)>Math.abs(dy)&&Math.abs(dx)>10){gx=Math.max(-160,Math.min(160,dx*0.6));el.style.transition='none';el.style.transform='translate3d('+gx+'px,0,0)';}"
                        L"else if(window.scrollY===0&&dy>10){gy=Math.min(150,dy*0.5);el.style.transition='none';el.style.transform='translate3d(0,'+gy+'px,0)';}},{passive:true});"
                        L"window.addEventListener('touchend',function(){if(gx!==0||gy!==0)gSnap();},{passive:true});"
                        L"var __syT=null;function __sySend(){if(window.chrome&&window.chrome.webview)window.chrome.webview.postMessage('scrollY:'+Math.round(window.scrollY));}"
                        L"window.addEventListener('scroll',function(){clearTimeout(__syT);__syT=setTimeout(__sySend,250);},{passive:true});"
                        L"window.addEventListener('pagehide',__sySend,{passive:true});"
                        L"})();",
                        nullptr
                    );

                    // 4. Settings WebMessage handler
                    EventRegistrationToken msgToken;
                    webview_->add_WebMessageReceived(
                        MakeCallback<ICoreWebView2WebMessageReceivedEventHandler>(
                            [this, parentHwnd](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                LPWSTR raw = nullptr;
                                if (FAILED(args->TryGetWebMessageAsString(&raw)) || !raw) {
                                    LPWSTR jsonRaw = nullptr;
                                    if (SUCCEEDED(args->get_WebMessageAsJson(&jsonRaw)) && jsonRaw) {
                                        std::wstring json(jsonRaw);
                                        CoTaskMemFree(jsonRaw);
                                        if (json.find(L"\"save_name\"") != std::wstring::npos) {
                                            size_t vp = json.find(L"\"value\"");
                                            if (vp != std::wstring::npos) {
                                                size_t col = json.find(L':', vp);
                                                size_t q1 = (col != std::wstring::npos) ? json.find(L'"', col + 1) : std::wstring::npos;
                                                if (q1 != std::wstring::npos) {
                                                    std::wstring val;
                                                    for (size_t i = q1 + 1; i < json.size(); ++i) {
                                                        if (json[i] == L'\\' && i + 1 < json.size()) {
                                                            wchar_t nx = json[++i];
                                                            if (nx == L'n') val += L'\n';
                                                            else if (nx == L'r') val += L'\r';
                                                            else if (nx == L't') val += L'\t';
                                                            else val += nx;
                                                        } else if (json[i] == L'"') {
                                                            break;
                                                        } else {
                                                            val += json[i];
                                                        }
                                                    }
                                                    Settings::SetUserName(val);
                                                    Settings::Save();
                                                    PostMessageW(parentHwnd, WM_APP + 11, 0, 0);
                                                }
                                            }
                                        }
                                    }
                                    return S_OK;
                                }
                                if (raw) {
                                    std::wstring msg(raw);
                                    CoTaskMemFree(raw);
                                    if (msg == L"engine:google") Settings::SetSearchEngine(Settings::SearchEngine::Google);
                                    else if (msg == L"engine:bing") Settings::SetSearchEngine(Settings::SearchEngine::Bing);
                                    else if (msg == L"engine:duckduckgo") Settings::SetSearchEngine(Settings::SearchEngine::DuckDuckGo);
                                    else if (msg == L"theme:dark") {
                                        Settings::SetDarkMode(true);
                                        Settings::Save();
                                        SendMessageW(parentHwnd, WM_APP + 10, 0, 0);
                                        return S_OK;
                                    } else if (msg == L"theme:light") {
                                        Settings::SetDarkMode(false);
                                        Settings::Save();
                                        SendMessageW(parentHwnd, WM_APP + 10, 0, 0);
                                        return S_OK;
                                    } else if (msg.rfind(L"accent:", 0) == 0) {
                                        Settings::SetAccentColorHex(msg.substr(7));
                                        Settings::Save();
                                        SendMessageW(parentHwnd, WM_APP + 10, 0, 0);
                                        return S_OK;
                                    } else if (msg == L"adblock:on") Settings::SetAdBlockEnabled(true);
                                    else if (msg == L"adblock:off") Settings::SetAdBlockEnabled(false);
                                    else if (msg == L"startup:newtab") Settings::SetStartupMode(Settings::StartupMode::NewTab);
                                    else if (msg == L"startup:continue") Settings::SetStartupMode(Settings::StartupMode::ContinueSession);
                                    else if (msg == L"startup:url") Settings::SetStartupMode(Settings::StartupMode::SpecificUrl);
                                    else if (msg.rfind(L"startupUrl:", 0) == 0) Settings::SetStartupUrl(msg.substr(11));
                                    else if (msg.rfind(L"userName:", 0) == 0) {
                                        Settings::SetUserName(msg.substr(9));
                                        Settings::Save();
                                        PostMessageW(parentHwnd, WM_APP + 11, 0, 0);
                                        return S_OK;
                                    } else if (msg.rfind(L"scrollY:", 0) == 0) {
                                        scrollY_ = static_cast<int>(wcstol(msg.substr(8).c_str(), nullptr, 10));
                                        return S_OK;
                                    } else if (msg.rfind(L"shortcut:", 0) == 0) {
                                        std::wstring rest = msg.substr(9);
                                        size_t eq = rest.find(L'=');
                                        if (eq != std::wstring::npos) {
                                            Settings::SetShortcut(rest.substr(0, eq), rest.substr(eq + 1));
                                        }
                                    } else if (msg.rfind(L"hibernate:", 0) == 0) {
                                        Settings::SetHibernateMinutes(static_cast<int>(wcstol(msg.substr(10).c_str(), nullptr, 10)));
                                    } else if (msg == L"workspaces:on") {
                                        Settings::SetWorkspacesEnabled(true);
                                        Settings::Save();
                                        SendMessageW(parentHwnd, WM_APP + 10, 0, 0);
                                        return S_OK;
                                    } else if (msg == L"workspaces:off") {
                                        Settings::SetWorkspacesEnabled(false);
                                        Settings::Save();
                                        SendMessageW(parentHwnd, WM_APP + 10, 0, 0);
                                        return S_OK;
                                    }
                                    else if (msg == L"open-default-apps") {
                                        ShellExecuteW(parentHwnd, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
                                        return S_OK;
                                    } else if (msg == L"clear-history") {
                                        Storage::ClearHistory();
                                        return S_OK;
                                    } else if (msg == L"clear-browsing-data") {
                                        Storage::ClearHistory();
                                        ClearBrowsingData();
                                        PostMessageW(parentHwnd, WM_APP + 12, 0, 0);
                                        return S_OK;
                                    } else if (msg == L"nav:back") {
                                        GoBack();
                                        return S_OK;
                                    } else if (msg == L"nav:forward") {
                                        GoForward();
                                        return S_OK;
                                    } else if (msg == L"nav:reload") {
                                        Reload();
                                        return S_OK;
                                    }
                                    else if (msg.rfind(L"remove-bookmark:", 0) == 0) {
                                        Storage::RemoveBookmark(msg.substr(16));
                                        return S_OK;
                                    } else if (msg.rfind(L"remove-history:", 0) == 0) {
                                        Storage::RemoveHistory(msg.substr(15));
                                        return S_OK;
                                    } else if (msg.rfind(L"remove-read-later:", 0) == 0) {
                                        Storage::RemoveReadLater(msg.substr(20));
                                        return S_OK;
                                    } else if (msg.rfind(L"pause-download:", 0) == 0) {
                                        const auto& url = msg.substr(15);
                                        Storage::LoadDownloads();
                                        auto& downloads = Storage::GetDownloads();
                                        for (auto& d : downloads) {
                                            if (d.url == url && d.status != L"Paused") {
                                                d.status = L"Paused";
                                                break;
                                            }
                                        }
                                        Storage::SaveDownloads();
                                        return S_OK;
                                    } else if (msg.rfind(L"cancel-download:", 0) == 0) {
                                        const auto& url = msg.substr(15);
                                        Storage::LoadDownloads();
                                        auto& downloads = Storage::GetDownloads();
                                        auto it = std::find_if(downloads.begin(), downloads.end(),
                                                               [&](const DownloadEntry& e) { return e.url == url; });
                                        if (it != downloads.end()) {
                                            it->status = L"Cancelled";
                                        }
                                        Storage::SaveDownloads();
                                        return S_OK;
                                    } else if (msg.rfind(L"save-cred:", 0) == 0) {
                                        std::wstring payload = msg.substr(10);
                                        size_t t1 = payload.find(L'\t');
                                        size_t t2 = (t1 != std::wstring::npos) ? payload.find(L'\t', t1 + 1) : std::wstring::npos;
                                        if (t1 != std::wstring::npos && t2 != std::wstring::npos) {
                                            std::wstring host = payload.substr(0, t1);
                                            std::wstring user = payload.substr(t1 + 1, t2 - t1 - 1);
                                            std::wstring pass = payload.substr(t2 + 1);
                                            std::wstring prompt = L"Save password for " + host + L"?";
                                            if (MessageBoxW(parentHwnd, prompt.c_str(), L"Search", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                                                std::wstring target = L"SearchBrowser:" + host;
                                                CREDENTIALW cred = {};
                                                cred.Type = CRED_TYPE_GENERIC;
                                                cred.TargetName = const_cast<LPWSTR>(target.c_str());
                                                cred.CredentialBlobSize = static_cast<DWORD>(pass.size() * sizeof(wchar_t));
                                                cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<LPWSTR>(pass.c_str()));
                                                cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
                                                cred.UserName = const_cast<LPWSTR>(user.c_str());
                                                CredWriteW(&cred, 0);
                                            }
                                        }
                                        return S_OK;
                                    }
                                    Settings::Save();
                                }
                                return S_OK;
                            }
                        ).Get(),
                        &msgToken
                    );

                    // 5. DownloadStarting handler (ICoreWebView2_4)
                    ComPtr<ICoreWebView2_4> webview4;
                    if (onDownload && SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_4, reinterpret_cast<void**>(webview4.GetAddressOf()))) && webview4) {
                        EventRegistrationToken dlToken;
                        webview4->add_DownloadStarting(
                            MakeCallback<ICoreWebView2DownloadStartingEventHandler>(
                                [onDownload](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT {
                                    ComPtr<ICoreWebView2DownloadOperation> op;
                                    if (FAILED(args->get_DownloadOperation(&op)) || !op) return S_OK;

                                    std::wstring filename = L"Downloading...";
                                    std::wstring fullPath;
                                    LPWSTR path = nullptr;
                                    if (SUCCEEDED(op->get_ResultFilePath(&path)) && path) {
                                        fullPath = path;
                                        CoTaskMemFree(path);
                                        size_t slash = fullPath.find_last_of(L"\\/");
                                        filename = (slash != std::wstring::npos) ? fullPath.substr(slash + 1) : fullPath;
                                    }
                                    INT64 total = 0;
                                    op->get_TotalBytesToReceive(&total);
                                    std::wstring dlUrl;
                                    LPWSTR uriPtr = nullptr;
                                    if (SUCCEEDED(op->get_Uri(&uriPtr)) && uriPtr) {
                                        dlUrl = uriPtr;
                                        CoTaskMemFree(uriPtr);
                                    }
                                    wchar_t sizeBuf[64] = L"Unknown";
                                    if (total > 0) {
                                        if (total >= 1024 * 1024) swprintf_s(sizeBuf, L"%.1f MB", total / (1024.0 * 1024.0));
                                        else if (total >= 1024) swprintf_s(sizeBuf, L"%.1f KB", total / 1024.0);
                                        else swprintf_s(sizeBuf, L"%lld B", total);
                                    }
                                    Storage::AddDownload(filename, dlUrl, sizeBuf, L"Saved");
                                    onDownload(filename, fullPath, 0, total, false);

                                    EventRegistrationToken t1, t2;
                                    op->add_BytesReceivedChanged(
                                        MakeCallback<ICoreWebView2BytesReceivedChangedEventHandler>(
                                            [op, filename, fullPath, onDownload](ICoreWebView2DownloadOperation*, IUnknown*) -> HRESULT {
                                                INT64 rec = 0, tot = 0;
                                                op->get_BytesReceived(&rec);
                                                op->get_TotalBytesToReceive(&tot);
                                                onDownload(filename, fullPath, rec, tot, false);
                                                return S_OK;
                                            }
                                        ).Get(),
                                        &t1
                                    );
                                    op->add_StateChanged(
                                        MakeCallback<ICoreWebView2StateChangedEventHandler>(
                                            [op, filename, fullPath, onDownload](ICoreWebView2DownloadOperation*, IUnknown*) -> HRESULT {
                                                COREWEBVIEW2_DOWNLOAD_STATE st;
                                                if (SUCCEEDED(op->get_State(&st)) && st != COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) {
                                                    INT64 rec = 0, tot = 0;
                                                    op->get_BytesReceived(&rec);
                                                    op->get_TotalBytesToReceive(&tot);
                                                    onDownload(filename, fullPath, rec, tot, true);
                                                }
                                                return S_OK;
                                            }
                                        ).Get(),
                                        &t2
                                    );
                                    return S_OK;
                                }
                            ).Get(),
                            &dlToken
                        );
                    }

                    // 6. Custom Context Menu (ICoreWebView2_11)
                    ComPtr<ICoreWebView2_11> webview11;
                    if (SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_11, reinterpret_cast<void**>(webview11.GetAddressOf()))) && webview11) {
                        EventRegistrationToken ctxToken;
                        webview11->add_ContextMenuRequested(
                        MakeCallback<ICoreWebView2ContextMenuRequestedEventHandler>(
                            [this, parentHwnd](ICoreWebView2*, ICoreWebView2ContextMenuRequestedEventArgs* args) -> HRESULT {
                                args->put_Handled(TRUE);
                                POINT pt = {};
                                GetCursorPos(&pt);
                                std::vector<ContextMenuItem> items;
                                items.push_back({1, L"Back", false, false, {}, 0, false, !CanGoBack()});
                                items.push_back({2, L"Forward", false, false, {}, 0, false, !CanGoForward()});
                                items.push_back({3, L"Reload", false, false});
                                items.push_back({0, L"", false, true});
                                items.push_back({4, L"Copy", false, false});
                                items.push_back({5, L"Paste", false, false});
                                items.push_back({0, L"", false, true});
                                items.push_back({6, L"Inspect Element", false, false});

                                float scale = GetDpiForWindow(parentHwnd) / 96.0f;
                                if (scale <= 0.0f) scale = 1.0f;
                                pageContextMenu_.Show(parentHwnd, pt.x, pt.y, scale, true, std::move(items), [this](int cmd) {
                                    if (!webview_) return;
                                    if (cmd == 1) GoBack();
                                    else if (cmd == 2) GoForward();
                                    else if (cmd == 3) Reload();
                                    else if (cmd == 4) webview_->ExecuteScript(L"document.execCommand('copy');", nullptr);
                                    else if (cmd == 5) webview_->ExecuteScript(L"document.execCommand('paste');", nullptr);
                                    else if (cmd == 6) webview_->OpenDevToolsWindow();
                                });
                                return S_OK;
                            }
                        ).Get(),
                        &ctxToken
                    );
                    }

                    // 7. Audio playing indicator (ICoreWebView2_8)
                    ComPtr<ICoreWebView2_8> webview8;
                    if (SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_8, reinterpret_cast<void**>(webview8.GetAddressOf()))) && webview8) {
                        EventRegistrationToken audToken;
                        webview8->add_IsDocumentPlayingAudioChanged(
                            MakeCallback<ICoreWebView2IsDocumentPlayingAudioChangedEventHandler>(
                                [this, webview8, onStateChanged](ICoreWebView2*, IUnknown*) -> HRESULT {
                                    BOOL playing = FALSE;
                                    webview8->get_IsDocumentPlayingAudio(&playing);
                                    isPlayingAudio_ = (playing == TRUE);
                                    if (onStateChanged) onStateChanged(this);
                                    return S_OK;
                                }
                            ).Get(),
                            &audToken
                        );
                    }

                    if (url_ == L"search://settings") {
                        webview_->NavigateToString(SettingsPage::GetHtml(Design::IsSystemDarkMode()).c_str());
                    } else if (url_ == L"search://history") {
                        webview_->NavigateToString(HistoryPage::GetHtml(Design::IsSystemDarkMode()).c_str());
                    } else if (url_ == L"search://bookmarks") {
                        webview_->NavigateToString(BookmarksPage::GetHtml(Design::IsSystemDarkMode()).c_str());
                    } else if (url_ == L"search://read-later") {
                        webview_->NavigateToString(ReadLaterPage::GetHtml(Design::IsSystemDarkMode()).c_str());
                    } else if (url_ == L"search://downloads") {
                        webview_->NavigateToString(DownloadsPage::GetHtml().c_str());
                    } else if (!url_.empty() && url_ != L"about:blank") {
                        webview_->Navigate(url_.c_str());
                    } else {
                        webview_->NavigateToString(NewTabPage::GetHtml(Design::IsSystemDarkMode()).c_str());
                    }
                }
                return S_OK;
            }
        ).Get()
    );
}

void Tab::SetBounds(const RECT& bounds) {
    if (controller_) {
        controller_->put_Bounds(bounds);
    }
}

void Tab::Show(bool visible) {
    isVisible_ = visible;
    if (controller_) {
        controller_->put_IsVisible(visible ? TRUE : FALSE);
    }
}

void Tab::Navigate(const std::wstring& url) {
    url_ = url;
    if (webview_) {
        if (url == L"search://settings") {
            webview_->NavigateToString(SettingsPage::GetHtml(Design::IsSystemDarkMode()).c_str());
        } else if (url == L"search://history") {
            webview_->NavigateToString(HistoryPage::GetHtml(Design::IsSystemDarkMode()).c_str());
        } else if (url == L"search://bookmarks") {
            webview_->NavigateToString(BookmarksPage::GetHtml(Design::IsSystemDarkMode()).c_str());
        } else if (url == L"search://downloads") {
            webview_->NavigateToString(DownloadsPage::GetHtml().c_str());
        } else if (url.empty() || url == L"about:blank") {
            webview_->NavigateToString(NewTabPage::GetHtml(Design::IsSystemDarkMode()).c_str());
        } else {
            webview_->Navigate(url.c_str());
        }
    }
}

void Tab::Reload() {
    if (url_.rfind(L"search://", 0) == 0 || url_ == L"about:blank" || url_.empty()) {
        Navigate(url_);
        return;
    }
    if (!webview_) return;
    webview_->ExecuteScript(
        L"Math.round(window.scrollY)",
        MakeCallback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this](HRESULT hr, LPCWSTR res) -> HRESULT {
                if (SUCCEEDED(hr) && res) {
                    int y = static_cast<int>(wcstol(res, nullptr, 10));
                    if (y > 0) pendingScrollY_ = y;
                }
                if (webview_) webview_->Reload();
                return S_OK;
            }
        ).Get()
    );
}

void Tab::GoBack() {
    if (webview_) webview_->GoBack();
}

void Tab::GoForward() {
    if (webview_) webview_->GoForward();
}

bool Tab::CanGoBack() const {
    BOOL can = FALSE;
    if (webview_) webview_->get_CanGoBack(&can);
    return can == TRUE;
}

bool Tab::CanGoForward() const {
    BOOL can = FALSE;
    if (webview_) webview_->get_CanGoForward(&can);
    return can == TRUE;
}

void Tab::ZoomIn() {
    if (!controller_) return;
    double z = 1.0;
    controller_->get_ZoomFactor(&z);
    controller_->put_ZoomFactor(std::min(5.0, z + 0.1));
}

void Tab::ZoomOut() {
    if (!controller_) return;
    double z = 1.0;
    controller_->get_ZoomFactor(&z);
    controller_->put_ZoomFactor(std::max(0.25, z - 0.1));
}

void Tab::ResetZoom() {
    if (controller_) controller_->put_ZoomFactor(1.0);
}

void Tab::FocusWebView() {
    if (controller_) controller_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void Tab::Find(const std::wstring& query, bool forward) {
    FindWithCount(query, forward, nullptr);
}

void Tab::ToggleReaderMode() {
    if (!webview_) return;
    webview_->ExecuteScript(
        L"(function(){"
        L"var id='__winter_reader_css',s=document.getElementById(id);"
        L"if(s){s.remove();return;}"
        L"s=document.createElement('style');s.id=id;"
        L"s.textContent='body{max-width:720px!important;margin:40px auto!important;padding:0 24px!important;font-size:18px!important;line-height:1.7!important;}"
        L"nav,aside,header,footer,.sidebar,.ad,[role=banner],[role=navigation],[role=complementary]{display:none!important;}';"
        L"(document.head||document.documentElement).appendChild(s);"
        L"})()",
        nullptr
    );
}

bool Tab::EnsureFind() {
    if (find_) return true;
    if (!webview_) return false;
    ComPtr<ICoreWebView2_28> wv28;
    if (FAILED(webview_->QueryInterface(IID_ICoreWebView2_28, reinterpret_cast<void**>(wv28.GetAddressOf()))) || !wv28) {
        return false;
    }
    if (FAILED(wv28->get_Find(&find_)) || !find_) {
        return false;
    }
    auto emitCounts = [this]() {
        if (!find_ || !findCallback_) return;
        INT32 count = 0, idx = -1;
        find_->get_MatchCount(&count);
        find_->get_ActiveMatchIndex(&idx);
        findCallback_(count > 0 ? (idx > 0 ? idx : 1) : 0, count);
    };
    EventRegistrationToken t1, t2;
    find_->add_MatchCountChanged(
        MakeCallback<ICoreWebView2FindMatchCountChangedEventHandler>(
            [emitCounts](ICoreWebView2Find*, IUnknown*) -> HRESULT {
                emitCounts();
                return S_OK;
            }
        ).Get(), &t1);
    find_->add_ActiveMatchIndexChanged(
        MakeCallback<ICoreWebView2FindActiveMatchIndexChangedEventHandler>(
            [emitCounts](ICoreWebView2Find*, IUnknown*) -> HRESULT {
                emitCounts();
                return S_OK;
            }
        ).Get(), &t2);
    return true;
}

void Tab::FindWithCount(const std::wstring& query, bool forward, std::function<void(int current, int total)> callback) {
    findCallback_ = callback;
    if (!webview_ || query.empty()) {
        StopFind();
        if (callback) callback(0, 0);
        return;
    }

    if (EnsureFind() && env_) {
        if (query == lastFindQuery_) {
            if (forward) find_->FindNext();
            else find_->FindPrevious();
            INT32 count = 0, idx = -1;
            find_->get_MatchCount(&count);
            find_->get_ActiveMatchIndex(&idx);
            if (callback) callback(count > 0 ? (idx > 0 ? idx : 1) : 0, count);
            return;
        }
        ComPtr<ICoreWebView2Environment15> env15;
        ComPtr<ICoreWebView2FindOptions> opts;
        if (SUCCEEDED(env_->QueryInterface(IID_ICoreWebView2Environment15, reinterpret_cast<void**>(env15.GetAddressOf()))) &&
            env15 && SUCCEEDED(env15->CreateFindOptions(&opts)) && opts) {
            lastFindQuery_ = query;
            opts->put_FindTerm(query.c_str());
            opts->put_IsCaseSensitive(FALSE);
            opts->put_ShouldHighlightAllMatches(TRUE);
            opts->put_ShouldMatchWord(FALSE);
            opts->put_SuppressDefaultFindDialog(TRUE);
            find_->Start(opts.Get(),
                MakeCallback<ICoreWebView2FindStartCompletedHandler>(
                    [this](HRESULT hr) -> HRESULT {
                        if (SUCCEEDED(hr) && find_) {
                            INT32 count = 0, idx = -1;
                            find_->get_MatchCount(&count);
                            find_->get_ActiveMatchIndex(&idx);
                            if (count > 0 && idx <= 0) {
                                find_->FindNext();
                                find_->get_ActiveMatchIndex(&idx);
                            }
                            if (findCallback_) {
                                findCallback_(count > 0 ? (idx > 0 ? idx : 1) : 0, count);
                            }
                        }
                        return S_OK;
                    }
                ).Get());
            return;
        }
    }

    // Fallback modeled after PageFind.swift: visible-only DOM walk + CSS.highlights + getClientRects()
    std::wstring escaped;
    for (wchar_t c : query) {
        if (c == L'\\' || c == L'\'') escaped += L'\\';
        escaped += c;
    }
    std::wstring script =
        L"(function(){"
        L"var q='" + escaped + L"';"
        L"var st=window.__sfState||(window.__sfState={q:'',idx:0,ranges:[],all:null,cur:null});"
        L"function clr(){if(st.all)st.all.clear();if(st.cur)st.cur.clear();st.ranges=[];}"
        L"function vis(el){if(!el||el.nodeType!==1)return false;if(getComputedStyle(el).visibility!=='visible')return false;var cur=el;while(cur&&cur.nodeType===1){"
        L"var tag=cur.localName;if(tag==='script'||tag==='style'||tag==='noscript'||tag==='template'||tag==='head'||tag==='title')return false;"
        L"if(cur.hidden)return false;"
        L"var cs=getComputedStyle(cur);if(cs.display==='none'||cs.opacity==='0'||cs.contentVisibility==='hidden')return false;"
        L"cur=cur.parentElement;}return true;}"
        L"if(st.q!==q){"
        L"clr();st.q=q;st.idx=0;"
        L"var root=document.body||document.documentElement;"
        L"var lq=q.toLowerCase(),w=root?document.createTreeWalker(root,NodeFilter.SHOW_TEXT,null):null,n;"
        L"while(w&&(n=w.nextNode())){if(!n.nodeValue||!vis(n.parentElement))continue;"
        L"var lv=n.nodeValue.toLowerCase(),pos=0,idx;"
        L"while((idx=lv.indexOf(lq,pos))!==-1){try{var r=document.createRange();r.setStart(n,idx);r.setEnd(n,idx+q.length);"
        L"var rs=r.getClientRects(),ok=false;for(var i=0;i<rs.length;i++){if(rs[i].width>0||rs[i].height>0){ok=true;break;}}"
        L"if(ok)st.ranges.push(r);}catch(_){}pos=idx+q.length;}}"
        L"}else if(st.ranges.length>0){"
        L"st.idx=(st.idx+" + std::wstring(forward ? L"1" : L"-1") + L"+st.ranges.length)%st.ranges.length;"
        L"}"
        L"if(st.ranges.length===0)return '0/0';"
        L"if(window.CSS&&CSS.highlights){"
        L"if(!st.sheet){st.sheet=new CSSStyleSheet();st.sheet.replaceSync('::highlight(sf-all){background:#ffff00;color:#000}::highlight(sf-cur){background:#ff9632;color:#000}');document.adoptedStyleSheets=[...document.adoptedStyleSheets,st.sheet];st.all=new Highlight();st.cur=new Highlight();st.cur.priority=1;CSS.highlights.set('sf-all',st.all);CSS.highlights.set('sf-cur',st.cur);}"
        L"st.all.clear();st.cur.clear();st.ranges.forEach(function(r){st.all.add(r);});st.cur.add(st.ranges[st.idx]);"
        L"}"
        L"var active=st.ranges[st.idx];var sel=window.getSelection();if(sel){sel.removeAllRanges();sel.addRange(active);}"
        L"var rc=active.getBoundingClientRect();window.scrollBy({top:rc.top-window.innerHeight/2,left:0,behavior:'smooth'});"
        L"return (st.idx+1)+'/'+st.ranges.length;"
        L"})()";
    if (!callback) {
        webview_->ExecuteScript(script.c_str(), nullptr);
        return;
    }
    webview_->ExecuteScript(script.c_str(),
        MakeCallback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [callback](HRESULT hr, LPCWSTR resultJson) -> HRESULT {
                int cur = 0, tot = 0;
                if (SUCCEEDED(hr) && resultJson) {
                    swscanf_s(resultJson, L"\"%d/%d\"", &cur, &tot);
                }
                callback(cur, tot);
                return S_OK;
            }
        ).Get());
}

void Tab::StopFind() {
    lastFindQuery_.clear();
    findCallback_ = nullptr;
    if (find_) {
        find_->Stop();
    }
    if (!webview_) return;
    webview_->ExecuteScript(
        L"(function(){var st=window.__sfState;if(st){if(st.all)st.all.clear();if(st.cur)st.cur.clear();st.q='';st.ranges=[];}var s=window.getSelection();if(s)s.removeAllRanges();})()",
        nullptr
    );
}

void Tab::SetRasterizationScale(double scale) {
    if (!controller_) return;
    ComPtr<ICoreWebView2Controller3> ctrl3;
    if (SUCCEEDED(controller_->QueryInterface(IID_ICoreWebView2Controller3, reinterpret_cast<void**>(ctrl3.GetAddressOf()))) && ctrl3) {
        ctrl3->put_ShouldDetectMonitorScaleChanges(TRUE);
        ctrl3->put_RasterizationScale(scale);
    }
}

void Tab::UpdateBackgroundColor(bool dark) {
    if (!controller_) return;
    ComPtr<ICoreWebView2Controller2> ctrl2;
    if (SUCCEEDED(controller_->QueryInterface(IID_ICoreWebView2Controller2, reinterpret_cast<void**>(ctrl2.GetAddressOf()))) && ctrl2) {
        COREWEBVIEW2_COLOR bg = dark ? COREWEBVIEW2_COLOR{255, 10, 10, 10} : COREWEBVIEW2_COLOR{255, 255, 255, 255};
        ctrl2->put_DefaultBackgroundColor(bg);
    }
}

void Tab::ToggleMute() {
    if (!webview_) return;
    ComPtr<ICoreWebView2_8> webview8;
    if (SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_8, reinterpret_cast<void**>(webview8.GetAddressOf()))) && webview8) {
        isMuted_ = !isMuted_;
        webview8->put_IsMuted(isMuted_ ? TRUE : FALSE);
    }
}

void Tab::TouchActive() {
    lastActiveTime_ = std::chrono::steady_clock::now();
    isHibernated_ = false;
}

void Tab::Hibernate() {
    if (!controller_ || isHibernated_) return;
    find_.Reset();
    controller_->Close();
    controller_.Reset();
    webview_.Reset();
    env_.Reset();
    isLoading_ = false;
    isHibernated_ = true;
}

void Tab::UpdateNewTabUserName(const std::wstring& name) {
    if (!webview_) return;
    if (url_ != L"about:blank" && !url_.empty()) return;
    std::wstring escaped;
    for (wchar_t c : name) {
        if (c == L'\\' || c == L'\'') escaped += L'\\';
        else if (c == L'\n' || c == L'\r') continue;
        escaped += c;
    }
    std::wstring js = L"var u=document.querySelector('.username');if(u)u.innerText='" + escaped + L"';";
    webview_->ExecuteScript(js.c_str(), nullptr);
}

void Tab::UpdateAccentColor(const std::wstring& hex) {
    if (!webview_) return;
    if (url_ == L"search://settings" || url_ == L"about:blank" || url_.empty()) {
        std::wstring js = L"document.documentElement.style.setProperty('--accent','" + hex + L"');";
        webview_->ExecuteScript(js.c_str(), nullptr);
    }
}

void Tab::ClearBrowsingData() {
    if (!webview_) return;
    ComPtr<ICoreWebView2_13> wv13;
    if (SUCCEEDED(webview_->QueryInterface(IID_ICoreWebView2_13, reinterpret_cast<void**>(wv13.GetAddressOf()))) && wv13) {
        ComPtr<ICoreWebView2Profile> prof;
        if (SUCCEEDED(wv13->get_Profile(&prof)) && prof) {
            ComPtr<ICoreWebView2Profile2> prof2;
            if (SUCCEEDED(prof->QueryInterface(IID_ICoreWebView2Profile2, reinterpret_cast<void**>(prof2.GetAddressOf()))) && prof2) {
                prof2->ClearBrowsingData(
                    COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE |
                    COREWEBVIEW2_BROWSING_DATA_KINDS_COOKIES |
                    COREWEBVIEW2_BROWSING_DATA_KINDS_BROWSING_HISTORY |
                    COREWEBVIEW2_BROWSING_DATA_KINDS_ALL_DOM_STORAGE,
                    nullptr
                );
            }
        }
    }
}
