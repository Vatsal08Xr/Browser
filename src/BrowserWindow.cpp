#include "BrowserWindow.h"
#include "ComCallback.h"
#include "Design.h"
#include "Omnibox.h"
#include "Session.h"
#include "Settings.h"
#include "Storage.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <shlobj.h>

namespace {
constexpr wchar_t kWindowClass[] = L"SearchBrowserWindow";
constexpr int kOmniboxId = 1001;
constexpr UINT_PTR kToastTimerId = 1;
constexpr int kSidebarPadding = 12;
constexpr int kNavRowTop = 10;
constexpr int kNavBtnSize = 32;
constexpr int kNavBtnGap = 6;
constexpr int kOmniboxTop = kNavRowTop + kNavBtnSize + 8;
constexpr int kOmniboxHeight = 34;
constexpr int kTabHeight = 34;
constexpr int kTabGap = 4;
constexpr int kTabListTop = kOmniboxTop + kOmniboxHeight + 12;
constexpr float kCornerRadius = 8.0f;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
} // namespace

bool BrowserWindow::Create(HINSTANCE hInstance, int nCmdShow) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;

    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(
        0,
        kWindowClass,
        L"Search",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        nullptr, nullptr, hInstance, this
    );

    if (!hwnd_) return false;

    MARGINS margins = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    ApplyTheme();
    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
    return true;
}

LRESULT CALLBACK BrowserWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    BrowserWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<BrowserWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<BrowserWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK BrowserWindow::OmniboxProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR dwRefData
) {
    auto* self = reinterpret_cast<BrowserWindow*>(dwRefData);
    if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        if (self) InvalidateRect(self->hwnd_, nullptr, FALSE);
    }
    if (msg == WM_CHAR) {
        if (wParam == 0x7F || (wParam < 32 && wParam != VK_BACK && wParam != VK_RETURN)) {
            return 0;
        }
    }
    if (msg == WM_KEYDOWN) {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrl) {
            switch (wParam) {
                case 'A': SendMessageW(hwnd, EM_SETSEL, 0, -1); return 0;
                case 'C': SendMessageW(hwnd, WM_COPY, 0, 0); return 0;
                case 'X': SendMessageW(hwnd, WM_CUT, 0, 0); return 0;
                case 'V': SendMessageW(hwnd, WM_PASTE, 0, 0); return 0;
                case 'Z': SendMessageW(hwnd, WM_UNDO, 0, 0); return 0;
                case VK_LEFT:
                case VK_RIGHT: {
                    DWORD start = 0, end = 0;
                    SendMessageW(hwnd, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
                    int len = GetWindowTextLengthW(hwnd);
                    std::wstring text(len, L'\0');
                    GetWindowTextW(hwnd, text.data(), len + 1);
                    size_t pos = end;
                    if (wParam == VK_LEFT) {
                        while (pos > 0 && iswspace(text[pos - 1])) --pos;
                        while (pos > 0 && !iswspace(text[pos - 1])) --pos;
                    } else {
                        while (pos < static_cast<size_t>(len) && !iswspace(text[pos])) ++pos;
                        while (pos < static_cast<size_t>(len) && iswspace(text[pos])) ++pos;
                    }
                    SendMessageW(hwnd, EM_SETSEL, pos, pos);
                    return 0;
                }
            }
        }
        if (wParam == VK_RETURN) {
            int len = GetWindowTextLengthW(hwnd);
            std::wstring text(len, L'\0');
            GetWindowTextW(hwnd, text.data(), len + 1);
            std::wstring url = Omnibox::ResolveInput(text);

            if (self && !self->tabs_.empty()) {
                self->tabs_[self->activeTabIndex_]->Navigate(url);
                SetFocus(self->hwnd_);
            }
            return 0;
        }
        if (ctrl && (wParam == VK_BACK || wParam == VK_DELETE)) {
            DWORD start = 0, end = 0;
            SendMessageW(hwnd, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
            if (start != end) {
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
                return 0;
            }
            int len = GetWindowTextLengthW(hwnd);
            std::wstring text(len, L'\0');
            GetWindowTextW(hwnd, text.data(), len + 1);
            if (wParam == VK_BACK && start > 0) {
                size_t pos = start;
                while (pos > 0 && iswspace(text[pos - 1])) --pos;
                while (pos > 0 && !iswspace(text[pos - 1])) --pos;
                SendMessageW(hwnd, EM_SETSEL, pos, start);
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
            } else if (wParam == VK_DELETE && start < static_cast<DWORD>(len)) {
                size_t pos = start;
                while (pos < static_cast<size_t>(len) && !iswspace(text[pos])) ++pos;
                while (pos < static_cast<size_t>(len) && iswspace(text[pos])) ++pos;
                SendMessageW(hwnd, EM_SETSEL, start, pos);
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
            }
            return 0;
        }
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT BrowserWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            OnCreate();
            return 0;
        case WM_SIZE:
            OnSize();
            return 0;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_LBUTTONDOWN:
            OnLButtonDown(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_LBUTTONUP:
            OnLButtonUp(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_MBUTTONDOWN:
            OnMButtonDown(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_RBUTTONUP:
            OnRButtonUp(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_COMMAND:
            if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == kOmniboxId) {
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE:
            OnMouseMove(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_TIMER:
            if (wParam == kToastTimerId) {
                KillTimer(hwnd_, kToastTimerId);
                toastText_.clear();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_CTLCOLOREDIT: {
            if (reinterpret_cast<HWND>(lParam) == omnibox_) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                const auto& theme = Design::CurrentTheme();
                SetTextColor(hdc, theme.textPrimary);
                SetBkColor(hdc, theme.surfaceBg);
                if (!omniboxBrush_) {
                    omniboxBrush_ = CreateSolidBrush(theme.surfaceBg);
                }
                return reinterpret_cast<LRESULT>(omniboxBrush_);
            }
            break;
        }
        case WM_SETTINGCHANGE:
            ApplyTheme();
            InvalidateRect(hwnd_, nullptr, TRUE);
            return 0;
        case WM_DESTROY:
            SaveSession();
            DiscardDeviceResources();
            if (uiFont_) DeleteObject(uiFont_);
            if (omniboxBrush_) DeleteObject(omniboxBrush_);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void BrowserWindow::OnCreate() {
    Settings::Load();
    Storage::LoadBookmarks();
    Storage::LoadHistory();
    InitDirect2D();

    uiFont_ = CreateFontW(
        -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text"
    );

    omnibox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        kSidebarPadding + 10, kOmniboxTop + 8,
        sidebarWidth_ - 2 * kSidebarPadding - 38, kOmniboxHeight - 16,
        hwnd_, reinterpret_cast<HMENU>(kOmniboxId), nullptr, nullptr
    );
    SendMessageW(omnibox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SendMessageW(omnibox_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search or enter address..."));
    SetWindowSubclass(omnibox_, OmniboxProc, 1, reinterpret_cast<DWORD_PTR>(this));

    InitWebViewEnvironment();

    Session::State saved;
    if (Session::Load(saved) && !saved.tabs.empty()) {
        for (const auto& t : saved.tabs) {
            auto tab = std::make_unique<Tab>(nextTabId_++, t.url);
            if (!t.title.empty()) tab->SetTitle(t.title);
            tabs_.push_back(std::move(tab));
        }
        SwitchToTab(saved.activeIndex);
    } else {
        CreateTab(L"https://duckduckgo.com", true);
    }
}

void BrowserWindow::InitWebViewEnvironment() {
    wchar_t localAppData[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
    std::wstring userDataFolder = std::wstring(localAppData) + L"\\SearchBrowser\\WebView2";

    CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        userDataFolder.c_str(),
        nullptr,
        MakeCallback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || !env) return result;
                webViewEnv_ = env;
                if (!tabs_.empty()) {
                    tabs_[activeTabIndex_]->EnsureWebView(
                        hwnd_, webViewEnv_.Get(), GetWebViewBounds(),
                        [this](Tab* tab) {
                            if (tab == tabs_[activeTabIndex_].get()) {
                                UpdateOmniboxText();
                            }
                            InvalidateRect(hwnd_, nullptr, FALSE);
                        },
                        [this](UINT vk, bool ctrl, bool alt) {
                            return HandleShortcut(vk, ctrl, alt);
                        },
                        [this](const std::wstring& fn, INT64 rec, INT64 tot, bool done) {
                            dlFilename_ = fn;
                            dlReceived_ = rec;
                            dlTotal_ = tot;
                            dlActive_ = !done;
                            InvalidateRect(hwnd_, nullptr, FALSE);
                        }
                    );
                }
                return S_OK;
            }
        ).Get()
    );
}

void BrowserWindow::CreateTab(const std::wstring& url, bool activate) {
    auto tab = std::make_unique<Tab>(nextTabId_++, url);
    tabs_.push_back(std::move(tab));
    if (activate) {
        SwitchToTab(tabs_.size() - 1);
    } else {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void BrowserWindow::CloseTab(size_t index) {
    if (index >= tabs_.size()) return;
    tabs_.erase(tabs_.begin() + index);
    if (tabs_.empty()) {
        PostQuitMessage(0);
        return;
    }
    if (activeTabIndex_ >= tabs_.size()) {
        activeTabIndex_ = tabs_.size() - 1;
    }
    SwitchToTab(activeTabIndex_);
}

void BrowserWindow::SwitchToTab(size_t index) {
    if (index >= tabs_.size()) return;
    for (size_t i = 0; i < tabs_.size(); ++i) {
        tabs_[i]->Show(i == index);
    }
    activeTabIndex_ = index;
    Tab* active = tabs_[activeTabIndex_].get();
    active->SetBounds(GetWebViewBounds());
    if (webViewEnv_ && !active->IsLoaded()) {
        active->EnsureWebView(
            hwnd_, webViewEnv_.Get(), GetWebViewBounds(),
            [this](Tab* tab) {
                if (!tabs_.empty() && tab == tabs_[activeTabIndex_].get()) {
                    UpdateOmniboxText();
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            },
            [this](UINT vk, bool ctrl, bool alt) {
                return HandleShortcut(vk, ctrl, alt);
            },
            [this](const std::wstring& fn, INT64 rec, INT64 tot, bool done) {
                dlFilename_ = fn;
                dlReceived_ = rec;
                dlTotal_ = tot;
                dlActive_ = !done;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        );
    }
    UpdateOmniboxText();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void BrowserWindow::ToggleSidebar() {
    sidebarVisible_ = !sidebarVisible_;
    ShowWindow(omnibox_, sidebarVisible_ ? SW_SHOW : SW_HIDE);
    OnSize();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void BrowserWindow::FocusOmnibox() {
    if (!sidebarVisible_) ToggleSidebar();
    SetFocus(omnibox_);
    SendMessageW(omnibox_, EM_SETSEL, 0, -1);
}

void BrowserWindow::UpdateOmniboxText() {
    if (tabs_.empty()) return;
    const std::wstring& url = tabs_[activeTabIndex_]->Url();
    SetWindowTextW(omnibox_, url == L"about:blank" ? L"" : url.c_str());
}

void BrowserWindow::ApplyTheme() {
    BOOL dark = Design::IsSystemDarkMode() ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    if (omniboxBrush_) {
        DeleteObject(omniboxBrush_);
        omniboxBrush_ = nullptr;
    }
}

RECT BrowserWindow::GetWebViewBounds() const {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    if (sidebarVisible_) {
        rc.left += sidebarWidth_;
    }
    return rc;
}

void BrowserWindow::OnSize() {
    if (renderTarget_) {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        renderTarget_->Resize(D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top));
    }
    if (omnibox_ && sidebarVisible_) {
        MoveWindow(
            omnibox_,
            kSidebarPadding + 10, kOmniboxTop + 8,
            sidebarWidth_ - 2 * kSidebarPadding - 38, kOmniboxHeight - 16,
            TRUE
        );
    }
    if (!tabs_.empty()) {
        tabs_[activeTabIndex_]->SetBounds(GetWebViewBounds());
    }
}

D2D1_COLOR_F BrowserWindow::ToD2DColor(COLORREF c, float alpha) {
    return D2D1::ColorF(
        GetRValue(c) / 255.0f,
        GetGValue(c) / 255.0f,
        GetBValue(c) / 255.0f,
        alpha
    );
}

void BrowserWindow::InitDirect2D() {
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory_.GetAddressOf());
    DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf())
    );
    if (dwriteFactory_) {
        dwriteFactory_->CreateTextFormat(
            L"Segoe UI Variable Text",
            nullptr,
            DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            13.5f,
            L"en-us",
            textFormat_.GetAddressOf()
        );
        if (textFormat_) {
            textFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            textFormat_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trimming = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            textFormat_->SetTrimming(&trimming, nullptr);
        }
        dwriteFactory_->CreateTextFormat(
            L"Segoe UI Variable Text",
            nullptr,
            DWRITE_FONT_WEIGHT_MEDIUM,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            18.0f,
            L"en-us",
            iconFormat_.GetAddressOf()
        );
        if (iconFormat_) {
            iconFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            iconFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }
}

void BrowserWindow::DiscardDeviceResources() {
    renderTarget_.Reset();
}

void BrowserWindow::EnsureRenderTarget() {
    if (renderTarget_ || !d2dFactory_) return;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);
    d2dFactory_->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd_, size),
        renderTarget_.GetAddressOf()
    );
}

void BrowserWindow::OnPaint() {
    PAINTSTRUCT ps;
    BeginPaint(hwnd_, &ps);
    EnsureRenderTarget();

    if (renderTarget_) {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        const auto& theme = Design::CurrentTheme();

        renderTarget_->BeginDraw();
        renderTarget_->Clear(ToD2DColor(theme.windowBg));

        if (sidebarVisible_) {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            renderTarget_->CreateSolidColorBrush(ToD2DColor(theme.sidebarBg), brush.GetAddressOf());

            D2D1_RECT_F sidebarRect = D2D1::RectF(0.0f, 0.0f, static_cast<float>(sidebarWidth_), static_cast<float>(rc.bottom));
            renderTarget_->FillRectangle(sidebarRect, brush.Get());

            // Sidebar right border
            brush->SetColor(ToD2DColor(theme.border));
            renderTarget_->DrawLine(
                D2D1::Point2F(static_cast<float>(sidebarWidth_) - 0.5f, 0.0f),
                D2D1::Point2F(static_cast<float>(sidebarWidth_) - 0.5f, static_cast<float>(rc.bottom)),
                brush.Get(), 1.0f
            );

            // Minimal navigation buttons (Back, Forward, Reload) + New Tab (+)
            const wchar_t* navIcons[4] = {L"←", L"→", L"↻", L"+"};
            bool canBack = !tabs_.empty() && tabs_[activeTabIndex_]->CanGoBack();
            bool canFwd  = !tabs_.empty() && tabs_[activeTabIndex_]->CanGoForward();
            for (int b = 0; b < 4; ++b) {
                bool enabled = (b == 0) ? canBack : (b == 1) ? canFwd : true;
                float x = (b < 3)
                    ? static_cast<float>(kSidebarPadding + b * (kNavBtnSize + kNavBtnGap))
                    : static_cast<float>(sidebarWidth_ - kSidebarPadding - kNavBtnSize);
                float y = static_cast<float>(kNavRowTop);
                D2D1_RECT_F buttonRect = D2D1::RectF(x, y, x + 32.0f, y + 32.0f);
                D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(buttonRect, 4.0f, 4.0f);
                if (enabled && pressedNavBtn_ == b) {
                    brush->SetColor(ToD2DColor(theme.border));
                    renderTarget_->FillRoundedRectangle(roundedRect, brush.Get());
                    renderTarget_->DrawRoundedRectangle(roundedRect, brush.Get(), 1.0f);
                } else if (enabled && hoveredNavBtn_ == b) {
                    brush->SetColor(ToD2DColor(theme.hoverTabBg));
                    renderTarget_->FillRoundedRectangle(roundedRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.border));
                    renderTarget_->DrawRoundedRectangle(roundedRect, brush.Get(), 1.0f);
                }
                if (iconFormat_) {
                    brush->SetColor(ToD2DColor(theme.textPrimary, enabled ? 0.9f : 0.30f));
                    renderTarget_->DrawText(
                        navIcons[b], 1, iconFormat_.Get(), buttonRect, brush.Get(),
                        D2D1_DRAW_TEXT_OPTIONS_CLIP
                    );
                }
            }

            // Rounded Omnibox container
            D2D1_ROUNDED_RECT omniRect = D2D1::RoundedRect(
                D2D1::RectF(
                    static_cast<float>(kSidebarPadding),
                    static_cast<float>(kOmniboxTop),
                    static_cast<float>(sidebarWidth_ - kSidebarPadding),
                    static_cast<float>(kOmniboxTop + kOmniboxHeight)
                ),
                kCornerRadius, kCornerRadius
            );
            brush->SetColor(ToD2DColor(theme.surfaceBg));
            renderTarget_->FillRoundedRectangle(omniRect, brush.Get());

            if (omnibox_ && GetWindowTextLengthW(omnibox_) > 0 && iconFormat_) {
                brush->SetColor(ToD2DColor(theme.textSecondary));
                D2D1_RECT_F clearRect = D2D1::RectF(
                    static_cast<float>(sidebarWidth_ - kSidebarPadding - 28),
                    static_cast<float>(kOmniboxTop),
                    static_cast<float>(sidebarWidth_ - kSidebarPadding - 4),
                    static_cast<float>(kOmniboxTop + kOmniboxHeight)
                );
                renderTarget_->DrawText(L"×", 1, iconFormat_.Get(), clearRect, brush.Get());
            }

            // Tabs (draw non-dragged tabs first, then dragged tab on top at 80% opacity)
            auto drawTab = [&](size_t i, float opacity) {
                float top = static_cast<float>(kTabListTop + static_cast<int>(i) * (kTabHeight + kTabGap));
                D2D1_ROUNDED_RECT tabRect = D2D1::RoundedRect(
                    D2D1::RectF(
                        static_cast<float>(kSidebarPadding),
                        top,
                        static_cast<float>(sidebarWidth_ - kSidebarPadding),
                        top + static_cast<float>(kTabHeight)
                    ),
                    kCornerRadius, kCornerRadius
                );

                if (i == activeTabIndex_) {
                    brush->SetColor(ToD2DColor(theme.activeTabBg, opacity));
                    renderTarget_->FillRoundedRectangle(tabRect, brush.Get());
                } else if (static_cast<int>(i) == hoveredTabIndex_) {
                    brush->SetColor(ToD2DColor(theme.hoverTabBg, opacity));
                    renderTarget_->FillRoundedRectangle(tabRect, brush.Get());
                }

                float textLeft = tabRect.rect.left + 12.0f;
                if (tabs_[i]->HasFavicon()) {
                    Microsoft::WRL::ComPtr<ID2D1Bitmap> bmp;
                    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
                    );
                    if (SUCCEEDED(renderTarget_->CreateBitmap(
                            D2D1::SizeU(tabs_[i]->FaviconWidth(), tabs_[i]->FaviconHeight()),
                            tabs_[i]->FaviconPixels().data(),
                            tabs_[i]->FaviconWidth() * 4,
                            &props,
                            bmp.GetAddressOf())) && bmp) {
                        float favTop = tabRect.rect.top + (kTabHeight - 16.0f) * 0.5f;
                        D2D1_RECT_F favRect = D2D1::RectF(
                            tabRect.rect.left + 10.0f,
                            favTop,
                            tabRect.rect.left + 26.0f,
                            favTop + 16.0f
                        );
                        renderTarget_->DrawBitmap(bmp.Get(), favRect, opacity);
                        textLeft = tabRect.rect.left + 32.0f;
                    }
                }

                if (textFormat_) {
                    brush->SetColor(ToD2DColor(i == activeTabIndex_ ? theme.textPrimary : theme.textSecondary, opacity));
                    std::wstring title = tabs_[i]->Title().empty() ? tabs_[i]->Url() : tabs_[i]->Title();
                    D2D1_RECT_F textRect = D2D1::RectF(
                        textLeft,
                        tabRect.rect.top,
                        tabRect.rect.right - 28.0f,
                        tabRect.rect.bottom
                    );
                    renderTarget_->DrawText(
                        title.c_str(),
                        static_cast<UINT32>(title.size()),
                        textFormat_.Get(),
                        textRect,
                        brush.Get()
                    );
                }

                if ((static_cast<int>(i) == hoveredTabIndex_ || i == activeTabIndex_) && iconFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary, opacity));
                    D2D1_RECT_F closeRect = D2D1::RectF(
                        tabRect.rect.right - 26.0f,
                        tabRect.rect.top,
                        tabRect.rect.right - 6.0f,
                        tabRect.rect.bottom
                    );
                    renderTarget_->DrawText(L"×", 1, iconFormat_.Get(), closeRect, brush.Get());
                }
            };

            if (bookmarksPanelOpen_) {
                // Bookmarks Panel (vertical list like tabs)
                const auto& list = Storage::GetBookmarks();
                if (textFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary, 0.8f));
                    D2D1_RECT_F hdrRect = D2D1::RectF(
                        static_cast<float>(kSidebarPadding + 4),
                        static_cast<float>(kTabListTop),
                        static_cast<float>(sidebarWidth_ - kSidebarPadding),
                        static_cast<float>(kTabListTop + 22)
                    );
                    renderTarget_->DrawText(L"BOOKMARKS", 9, textFormat_.Get(), hdrRect, brush.Get());
                }
                int bTop = kTabListTop + 26;
                if (list.empty() && textFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary, 0.6f));
                    D2D1_RECT_F emptyRect = D2D1::RectF(
                        static_cast<float>(kSidebarPadding + 8),
                        static_cast<float>(bTop),
                        static_cast<float>(sidebarWidth_ - kSidebarPadding - 8),
                        static_cast<float>(bTop + 28)
                    );
                    renderTarget_->DrawText(L"Press Ctrl+D to bookmark", 24, textFormat_.Get(), emptyRect, brush.Get());
                } else {
                    for (size_t i = 0; i < list.size(); ++i) {
                        float top = static_cast<float>(bTop + static_cast<int>(i) * (kTabHeight + kTabGap));
                        if (top + kTabHeight > rc.bottom - 52) break;
                        D2D1_ROUNDED_RECT itemRect = D2D1::RoundedRect(
                            D2D1::RectF(static_cast<float>(kSidebarPadding), top, static_cast<float>(sidebarWidth_ - kSidebarPadding), top + kTabHeight),
                            kCornerRadius, kCornerRadius
                        );
                        if (static_cast<int>(i) == hoveredTabIndex_) {
                            brush->SetColor(ToD2DColor(theme.hoverTabBg));
                            renderTarget_->FillRoundedRectangle(itemRect, brush.Get());
                        }
                        if (textFormat_) {
                            brush->SetColor(ToD2DColor(theme.textPrimary));
                            const std::wstring& label = list[i].title.empty() ? list[i].url : list[i].title;
                            D2D1_RECT_F tr = D2D1::RectF(itemRect.rect.left + 12.0f, itemRect.rect.top, itemRect.rect.right - 12.0f, itemRect.rect.bottom);
                            renderTarget_->DrawText(label.c_str(), static_cast<UINT32>(label.size()), textFormat_.Get(), tr, brush.Get());
                        }
                    }
                }
            } else {
                for (size_t i = 0; i < tabs_.size(); ++i) {
                    if (isDragging_ && static_cast<int>(i) == draggingTabIndex_) continue;
                    drawTab(i, 1.0f);
                }
                if (isDragging_ && draggingTabIndex_ >= 0 && static_cast<size_t>(draggingTabIndex_) < tabs_.size()) {
                    drawTab(static_cast<size_t>(draggingTabIndex_), 0.80f);
                }
            }

            // Toast or Download progress above bottom bar
            if ((!toastText_.empty() || !dlFilename_.empty()) && textFormat_) {
                float toastTop = static_cast<float>(rc.bottom - 82);
                D2D1_ROUNDED_RECT toastRect = D2D1::RoundedRect(
                    D2D1::RectF(static_cast<float>(kSidebarPadding), toastTop, static_cast<float>(sidebarWidth_ - kSidebarPadding), static_cast<float>(rc.bottom - 50)),
                    6.0f, 6.0f
                );
                brush->SetColor(ToD2DColor(theme.surfaceBg));
                renderTarget_->FillRoundedRectangle(toastRect, brush.Get());

                std::wstring msgText = !toastText_.empty() ? toastText_ : dlFilename_;
                if (toastText_.empty()) {
                    if (!dlActive_) msgText += L" (Done)";
                    else if (dlTotal_ > 0) msgText += L" (" + std::to_wstring((dlReceived_ * 100) / dlTotal_) + L"%)";
                }
                brush->SetColor(ToD2DColor(theme.textPrimary));
                D2D1_RECT_F tr = D2D1::RectF(toastRect.rect.left + 10.0f, toastRect.rect.top, toastRect.rect.right - 10.0f, toastRect.rect.bottom);
                renderTarget_->DrawText(msgText.c_str(), static_cast<UINT32>(msgText.size()), textFormat_.Get(), tr, brush.Get());
            }

            // Bottom-left bar: Bookmark vector ribbon (idx 0) + Settings gear (idx 1)
            float bottomY = static_cast<float>(rc.bottom - 42);
            for (int b = 0; b < 2; ++b) {
                float bx = static_cast<float>(kSidebarPadding + b * 38);
                D2D1_RECT_F bRect = D2D1::RectF(bx, bottomY, bx + 32.0f, bottomY + 32.0f);
                D2D1_ROUNDED_RECT rRect = D2D1::RoundedRect(bRect, 4.0f, 4.0f);
                if (hoveredBottomBtn_ == b || (b == 0 && bookmarksPanelOpen_)) {
                    brush->SetColor(ToD2DColor(b == 0 && bookmarksPanelOpen_ ? theme.activeTabBg : theme.hoverTabBg));
                    renderTarget_->FillRoundedRectangle(rRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.border));
                    renderTarget_->DrawRoundedRectangle(rRect, brush.Get(), 1.0f);
                }
                if (b == 0) {
                    // Vector bookmark ribbon
                    bool isBookmarked = !tabs_.empty() && Storage::IsBookmarked(tabs_[activeTabIndex_]->Url());
                    Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
                    if (SUCCEEDED(d2dFactory_->CreatePathGeometry(path.GetAddressOf())) && path) {
                        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
                        if (SUCCEEDED(path->Open(sink.GetAddressOf())) && sink) {
                            float cx = bx + 16.0f;
                            float cy = bottomY + 16.0f;
                            sink->BeginFigure(D2D1::Point2F(cx - 5.5f, cy - 7.0f), D2D1_FIGURE_BEGIN_FILLED);
                            sink->AddLine(D2D1::Point2F(cx + 5.5f, cy - 7.0f));
                            sink->AddLine(D2D1::Point2F(cx + 5.5f, cy + 7.5f));
                            sink->AddLine(D2D1::Point2F(cx, cy + 3.0f));
                            sink->AddLine(D2D1::Point2F(cx - 5.5f, cy + 7.5f));
                            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                            sink->Close();
                        }
                        if (isBookmarked) {
                            brush->SetColor(ToD2DColor(theme.accent));
                            renderTarget_->FillGeometry(path.Get(), brush.Get());
                        } else {
                            brush->SetColor(ToD2DColor(theme.textSecondary));
                            renderTarget_->DrawGeometry(path.Get(), brush.Get(), 1.5f);
                        }
                    }
                } else if (iconFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary));
                    renderTarget_->DrawText(L"⚙", 1, iconFormat_.Get(), bRect, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
        }

        HRESULT hr = renderTarget_->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET) {
            DiscardDeviceResources();
        }
    }

    EndPaint(hwnd_, &ps);
}

int BrowserWindow::TabIndexAt(int x, int y) const {
    if (!sidebarVisible_ || x < kSidebarPadding || x > sidebarWidth_ - kSidebarPadding) return -1;
    if (y < kTabListTop) return -1;
    int idx = (y - kTabListTop) / (kTabHeight + 4);
    if (idx >= 0 && static_cast<size_t>(idx) < tabs_.size()) {
        int top = kTabListTop + idx * (kTabHeight + 4);
        if (y <= top + kTabHeight) return idx;
    }
    return -1;
}

bool BrowserWindow::IsCloseButtonAt(int x, int, size_t) const {
    return x >= (sidebarWidth_ - kSidebarPadding - 24);
}

void BrowserWindow::OnLButtonDown(int x, int y) {
    if (sidebarVisible_ && y >= kNavRowTop && y <= kNavRowTop + kNavBtnSize) {
        for (int b = 0; b < 4; ++b) {
            int left = (b < 3)
                ? (kSidebarPadding + b * (kNavBtnSize + kNavBtnGap))
                : (sidebarWidth_ - kSidebarPadding - kNavBtnSize);
            if (x >= left && x <= left + kNavBtnSize) {
                pressedNavBtn_ = b;
                InvalidateRect(hwnd_, nullptr, FALSE);
                if (b == 0 && !tabs_.empty() && tabs_[activeTabIndex_]->CanGoBack()) tabs_[activeTabIndex_]->GoBack();
                else if (b == 1 && !tabs_.empty() && tabs_[activeTabIndex_]->CanGoForward()) tabs_[activeTabIndex_]->GoForward();
                else if (b == 2 && !tabs_.empty()) tabs_[activeTabIndex_]->Reload();
                else if (b == 3) {
                    bookmarksPanelOpen_ = false;
                    CreateTab(L"about:blank", true);
                    FocusOmnibox();
                }
                return;
            }
        }
    }

    if (sidebarVisible_ && y >= kOmniboxTop && y <= kOmniboxTop + kOmniboxHeight &&
        x >= sidebarWidth_ - kSidebarPadding - 28 && x <= sidebarWidth_ - kSidebarPadding) {
        if (omnibox_ && GetWindowTextLengthW(omnibox_) > 0) {
            SetWindowTextW(omnibox_, L"");
            SetFocus(omnibox_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
    }

    // Bottom-left bar: Bookmark panel toggle (0) & Settings (1)
    RECT rc;
    GetClientRect(hwnd_, &rc);
    int bottomY = rc.bottom - 42;
    if (sidebarVisible_ && y >= bottomY && y <= bottomY + 32) {
        for (int b = 0; b < 2; ++b) {
            int bx = kSidebarPadding + b * 38;
            if (x >= bx && x <= bx + 32) {
                if (b == 0) {
                    bookmarksPanelOpen_ = !bookmarksPanelOpen_;
                    hoveredTabIndex_ = -1;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else {
                    bookmarksPanelOpen_ = false;
                    CreateTab(L"search://settings", true);
                }
                return;
            }
        }
    }

    if (bookmarksPanelOpen_) {
        const auto& list = Storage::GetBookmarks();
        int bTop = kTabListTop + 26;
        if (sidebarVisible_ && y >= bTop && x >= kSidebarPadding && x <= sidebarWidth_ - kSidebarPadding) {
            int itemIdx = (y - bTop) / (kTabHeight + kTabGap);
            if (itemIdx >= 0 && static_cast<size_t>(itemIdx) < list.size() && !tabs_.empty()) {
                tabs_[activeTabIndex_]->Navigate(list[itemIdx].url);
                bookmarksPanelOpen_ = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
                SetFocus(hwnd_);
            }
        }
        return;
    }

    int idx = TabIndexAt(x, y);
    if (idx >= 0) {
        if (IsCloseButtonAt(x, y, static_cast<size_t>(idx))) {
            CloseTab(static_cast<size_t>(idx));
        } else {
            draggingTabIndex_ = idx;
            dragStartY_ = y;
            isDragging_ = false;
            SetCapture(hwnd_);
            SwitchToTab(static_cast<size_t>(idx));
        }
    }
}

void BrowserWindow::OnLButtonUp(int, int) {
    if (pressedNavBtn_ >= 0) {
        pressedNavBtn_ = -1;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    if (draggingTabIndex_ >= 0) {
        ReleaseCapture();
        draggingTabIndex_ = -1;
        isDragging_ = false;
    }
}

void BrowserWindow::OnMButtonDown(int x, int y) {
    if (bookmarksPanelOpen_) return;
    int idx = TabIndexAt(x, y);
    if (idx >= 0) {
        CloseTab(static_cast<size_t>(idx));
    }
}

void BrowserWindow::OnMouseMove(int x, int y) {
    if (draggingTabIndex_ >= 0) {
        if (!isDragging_ && std::abs(y - dragStartY_) > 6) {
            isDragging_ = true;
        }
        if (isDragging_ && !tabs_.empty()) {
            int target = (y - kTabListTop) / (kTabHeight + kTabGap);
            if (target < 0) target = 0;
            if (target >= static_cast<int>(tabs_.size())) target = static_cast<int>(tabs_.size()) - 1;
            if (target != draggingTabIndex_) {
                std::swap(tabs_[draggingTabIndex_], tabs_[target]);
                if (static_cast<int>(activeTabIndex_) == draggingTabIndex_) {
                    activeTabIndex_ = static_cast<size_t>(target);
                } else if (static_cast<int>(activeTabIndex_) == target) {
                    activeTabIndex_ = static_cast<size_t>(draggingTabIndex_);
                }
                draggingTabIndex_ = target;
                RECT tabArea = {0, kTabListTop, sidebarWidth_, kTabListTop + static_cast<int>(tabs_.size()) * (kTabHeight + kTabGap)};
                InvalidateRect(hwnd_, &tabArea, FALSE);
            }
        }
        return;
    }

    int navBtn = -1;
    if (sidebarVisible_ && y >= kNavRowTop && y <= kNavRowTop + kNavBtnSize) {
        for (int b = 0; b < 4; ++b) {
            int left = (b < 3)
                ? (kSidebarPadding + b * (kNavBtnSize + kNavBtnGap))
                : (sidebarWidth_ - kSidebarPadding - kNavBtnSize);
            if (x >= left && x <= left + kNavBtnSize) {
                navBtn = b;
                break;
            }
        }
    }

    RECT rc;
    GetClientRect(hwnd_, &rc);
    int bottomY = rc.bottom - 42;
    int bottomBtn = -1;
    if (sidebarVisible_ && y >= bottomY && y <= bottomY + 32) {
        for (int b = 0; b < 2; ++b) {
            int bx = kSidebarPadding + b * 38;
            if (x >= bx && x <= bx + 32) {
                bottomBtn = b;
                break;
            }
        }
    }
    if (bottomBtn != hoveredBottomBtn_) {
        auto invBtn = [&](int b) {
            if (b < 0) return;
            int bx = kSidebarPadding + b * 38;
            RECT r = {bx, bottomY, bx + 32, bottomY + 32};
            InvalidateRect(hwnd_, &r, FALSE);
        };
        invBtn(hoveredBottomBtn_);
        hoveredBottomBtn_ = bottomBtn;
        invBtn(hoveredBottomBtn_);
    }

    int idx = -1;
    if (bookmarksPanelOpen_) {
        int bTop = kTabListTop + 26;
        if (sidebarVisible_ && y >= bTop && x >= kSidebarPadding && x <= sidebarWidth_ - kSidebarPadding) {
            int cand = (y - bTop) / (kTabHeight + kTabGap);
            if (cand >= 0 && static_cast<size_t>(cand) < Storage::GetBookmarks().size()) {
                idx = cand;
            }
        }
    } else {
        idx = TabIndexAt(x, y);
    }

    if (navBtn != hoveredNavBtn_) {
        hoveredNavBtn_ = navBtn;
        RECT navArea = {0, kNavRowTop, sidebarWidth_, kNavRowTop + kNavBtnSize};
        InvalidateRect(hwnd_, &navArea, FALSE);
    }
    if (idx != hoveredTabIndex_) {
        hoveredTabIndex_ = idx;
        RECT listArea = {0, kTabListTop, sidebarWidth_, bottomY};
        InvalidateRect(hwnd_, &listArea, FALSE);
    }
}

void BrowserWindow::OnCommand(WORD) {}

void BrowserWindow::SaveSession() {
    Session::State state;
    state.activeIndex = activeTabIndex_;
    for (const auto& tab : tabs_) {
        state.tabs.push_back({tab->Url(), tab->Title()});
    }
    Session::Save(state);
}

bool BrowserWindow::HandleAccelerator(MSG* msg) {
    if (msg->message != WM_KEYDOWN && msg->message != WM_SYSKEYDOWN) return false;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    return HandleShortcut(static_cast<UINT>(msg->wParam), ctrl, alt);
}

bool BrowserWindow::HandleShortcut(UINT vk, bool ctrl, bool alt) {
    if (ctrl && !alt) {
        switch (vk) {
            case 'L':
                FocusOmnibox();
                return true;
            case 'T':
                CreateTab(L"about:blank", true);
                FocusOmnibox();
                return true;
            case 'W':
                CloseTab(activeTabIndex_);
                return true;
            case 'R':
                if (!tabs_.empty()) tabs_[activeTabIndex_]->Reload();
                return true;
            case 'S':
                ToggleSidebar();
                return true;
            case 'D':
                if (!tabs_.empty()) {
                    const auto& url = tabs_[activeTabIndex_]->Url();
                    Storage::ToggleBookmark(url, tabs_[activeTabIndex_]->Title());
                    toastText_ = Storage::IsBookmarked(url) ? L"Bookmark Added" : L"Bookmark Removed";
                    SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return true;
            case 'H':
                CreateTab(L"search://history", true);
                return true;
            case 'B':
                if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
                    bookmarksPanelOpen_ = !bookmarksPanelOpen_;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return true;
                }
                break;
            case VK_OEM_PLUS:
            case VK_ADD:
                if (!tabs_.empty()) tabs_[activeTabIndex_]->ZoomIn();
                return true;
            case VK_OEM_MINUS:
            case VK_SUBTRACT:
                if (!tabs_.empty()) tabs_[activeTabIndex_]->ZoomOut();
                return true;
            case '0':
            case VK_NUMPAD0:
                if (!tabs_.empty()) tabs_[activeTabIndex_]->ResetZoom();
                return true;
            default:
                if (vk >= '1' && vk <= '9') {
                    size_t idx = static_cast<size_t>(vk - '1');
                    if (idx < tabs_.size()) SwitchToTab(idx);
                    return true;
                }
                break;
        }
    }

    if (alt && !ctrl && !tabs_.empty()) {
        if (vk == VK_LEFT) {
            tabs_[activeTabIndex_]->GoBack();
            return true;
        }
        if (vk == VK_RIGHT) {
            tabs_[activeTabIndex_]->GoForward();
            return true;
        }
    }

    return false;
}

void BrowserWindow::OnRButtonUp(int x, int y) {
    int idx = TabIndexAt(x, y);
    if (idx < 0) return;

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"Reload");
    AppendMenuW(menu, MF_STRING, 2, L"Duplicate");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 3, L"Close Tab");

    POINT pt = {x, y};
    ClientToScreen(hwnd_, &pt);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);

    if (cmd == 1) {
        tabs_[idx]->Reload();
    } else if (cmd == 2) {
        CreateTab(tabs_[idx]->Url(), true);
    } else if (cmd == 3) {
        CloseTab(static_cast<size_t>(idx));
    }
}
