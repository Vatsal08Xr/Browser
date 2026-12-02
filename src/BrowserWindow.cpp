#include "BrowserWindow.h"
#include "ComCallback.h"
#include "Design.h"
#include "Omnibox.h"
#include "Session.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <shlobj.h>

namespace {
constexpr wchar_t kWindowClass[] = L"SearchBrowserWindow";
constexpr int kOmniboxId = 1001;
constexpr int kOmniboxHeight = 32;
constexpr int kSidebarPadding = 10;
constexpr int kTabHeight = 32;
constexpr int kTabListTop = kSidebarPadding + kOmniboxHeight + 10;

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
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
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
        case WM_MOUSEMOVE:
            OnMouseMove(LOWORD(lParam), HIWORD(lParam));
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
            if (uiFont_) DeleteObject(uiFont_);
            if (omniboxBrush_) DeleteObject(omniboxBrush_);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void BrowserWindow::OnCreate() {
    uiFont_ = CreateFontW(
        -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    omnibox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        kSidebarPadding, kSidebarPadding,
        sidebarWidth_ - 2 * kSidebarPadding, kOmniboxHeight,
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
    if (omnibox_ && sidebarVisible_) {
        MoveWindow(
            omnibox_,
            kSidebarPadding, kSidebarPadding,
            sidebarWidth_ - 2 * kSidebarPadding, kOmniboxHeight,
            TRUE
        );
    }
    if (!tabs_.empty()) {
        tabs_[activeTabIndex_]->SetBounds(GetWebViewBounds());
    }
}

void BrowserWindow::OnPaint() {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc;
    GetClientRect(hwnd_, &rc);

    const auto& theme = Design::CurrentTheme();

    if (sidebarVisible_) {
        RECT sidebarRc = {0, 0, sidebarWidth_, rc.bottom};
        HBRUSH bgBrush = CreateSolidBrush(theme.sidebarBg);
        FillRect(hdc, &sidebarRc, bgBrush);
        DeleteObject(bgBrush);

        // Right border of sidebar
        HPEN borderPen = CreatePen(PS_SOLID, 1, theme.border);
        HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, borderPen));
        MoveToEx(hdc, sidebarWidth_ - 1, 0, nullptr);
        LineTo(hdc, sidebarWidth_ - 1, rc.bottom);
        SelectObject(hdc, oldPen);
        DeleteObject(borderPen);

        SetBkMode(hdc, TRANSPARENT);
        HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, uiFont_));

        for (size_t i = 0; i < tabs_.size(); ++i) {
            int top = kTabListTop + static_cast<int>(i) * (kTabHeight + 4);
            RECT tabRc = {kSidebarPadding, top, sidebarWidth_ - kSidebarPadding, top + kTabHeight};

            if (i == activeTabIndex_) {
                HBRUSH activeBrush = CreateSolidBrush(theme.activeTabBg);
                FillRect(hdc, &tabRc, activeBrush);
                DeleteObject(activeBrush);
            } else if (static_cast<int>(i) == hoveredTabIndex_) {
                HBRUSH hoverBrush = CreateSolidBrush(theme.hoverTabBg);
                FillRect(hdc, &tabRc, hoverBrush);
                DeleteObject(hoverBrush);
            }

            SetTextColor(hdc, i == activeTabIndex_ ? theme.textPrimary : theme.textSecondary);
            RECT textRc = {tabRc.left + 10, tabRc.top, tabRc.right - 26, tabRc.bottom};
            std::wstring title = tabs_[i]->Title().empty() ? tabs_[i]->Url() : tabs_[i]->Title();
            DrawTextW(hdc, title.c_str(), -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            if (static_cast<int>(i) == hoveredTabIndex_ || i == activeTabIndex_) {
                RECT closeRc = {tabRc.right - 22, tabRc.top, tabRc.right - 6, tabRc.bottom};
                DrawTextW(hdc, L"×", -1, &closeRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }

        SelectObject(hdc, oldFont);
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
    int idx = TabIndexAt(x, y);
    if (idx >= 0) {
        if (IsCloseButtonAt(x, y, static_cast<size_t>(idx))) {
            CloseTab(static_cast<size_t>(idx));
        } else {
            SwitchToTab(static_cast<size_t>(idx));
        }
    }
}

void BrowserWindow::OnMouseMove(int x, int y) {
    int idx = TabIndexAt(x, y);
    if (idx != hoveredTabIndex_) {
        hoveredTabIndex_ = idx;
        InvalidateRect(hwnd_, nullptr, FALSE);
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
                CreateTab(L"https://duckduckgo.com", true);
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
