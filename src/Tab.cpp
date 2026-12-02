#include "Tab.h"
#include "ComCallback.h"

using Microsoft::WRL::ComPtr;

Tab::Tab(uint64_t id, const std::wstring& url)
    : id_(id), url_(url) {}

Tab::~Tab() {
    if (controller_) {
        controller_->Close();
        controller_.Reset();
    }
    webview_.Reset();
}

void Tab::EnsureWebView(
    HWND parentHwnd,
    ICoreWebView2Environment* env,
    const RECT& bounds,
    std::function<void(Tab*)> onStateChanged,
    std::function<bool(UINT vk, bool ctrl, bool alt)> onAccelerator
) {
    if (controller_ || isInitializing_ || !env) return;
    isInitializing_ = true;

    env->CreateCoreWebView2Controller(
        parentHwnd,
        MakeCallback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [this, bounds, onStateChanged, onAccelerator](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                isInitializing_ = false;
                if (FAILED(result) || !controller) return result;

                controller_ = controller;
                controller_->get_CoreWebView2(&webview_);
                controller_->put_Bounds(bounds);
                controller_->put_IsVisible(isVisible_ ? TRUE : FALSE);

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
                                    url_ = uri;
                                    CoTaskMemFree(uri);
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
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(sender->get_Source(&uri)) && uri) {
                                    url_ = uri;
                                    CoTaskMemFree(uri);
                                }
                                if (onStateChanged) onStateChanged(this);
                                return S_OK;
                            }
                        ).Get(),
                        &token
                    );

                    if (!url_.empty() && url_ != L"about:blank") {
                        webview_->Navigate(url_.c_str());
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
        webview_->Navigate(url.c_str());
    }
}

void Tab::Reload() {
    if (webview_) webview_->Reload();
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
