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
#include <shellapi.h>
#include <algorithm>
#include <unordered_set>

namespace {
constexpr wchar_t kWindowClass[] = L"SearchBrowserWindow";
constexpr int kOmniboxId = 1001;
constexpr int kCmdBoxId = 1003;
constexpr int kGroupRenameBoxId = 1004;
constexpr int kTabRenameBoxId = 1005;
constexpr UINT_PTR kToastTimerId = 1;
constexpr UINT_PTR kHoverTimerId = 2;
constexpr UINT_PTR kHibernateTimerId = 3;
constexpr UINT_PTR kGroupAnimTimerId = 4;
constexpr UINT_PTR kSessionSaveTimerId = 6;
constexpr int kSplitDividerWidth = 6;
constexpr double kAnimDurationMs = 150.0;

void StartAnim(auto& anim, float target) {
    if (std::abs(anim.target - target) < 0.001f && anim.active) return;
    if (std::abs(anim.value - target) < 0.001f && !anim.active) return;
    anim.start = anim.value;
    anim.target = target;
    anim.startTime = std::chrono::steady_clock::now();
    anim.active = true;
}

bool StepAnim(auto& anim, std::chrono::steady_clock::time_point now) {
    if (!anim.active) return false;
    double elapsed = std::chrono::duration<double, std::milli>(now - anim.startTime).count();
    float t = static_cast<float>(std::clamp(elapsed / kAnimDurationMs, 0.0, 1.0));
    float eased = 1.0f - (1.0f - t) * (1.0f - t);
    anim.value = anim.start + (anim.target - anim.start) * eased;
    if (t >= 1.0f) {
        anim.value = anim.target;
        anim.active = false;
        return false;
    }
    return true;
}

HHOOK g_gestureHook = nullptr;
BrowserWindow* g_hookTarget = nullptr;

LRESULT CALLBACK GestureHookProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code >= 0 && wParam == PM_REMOVE && g_hookTarget) {
        MSG* m = reinterpret_cast<MSG*>(lParam);
        if (m->hwnd != g_hookTarget->Hwnd()) {
            if (m->message == WM_MOUSEHWHEEL) {
                SendMessageW(g_hookTarget->Hwnd(), WM_MOUSEHWHEEL, m->wParam, m->lParam);
            } else if (m->message == WM_MOUSEWHEEL) {
                SendMessageW(g_hookTarget->Hwnd(), WM_MOUSEWHEEL, m->wParam, m->lParam);
            }
        }
    }
    return CallNextHookEx(g_gestureHook, code, wParam, lParam);
}
constexpr int kSidebarPadding = 12;
constexpr int kNavRowTop = 10;
constexpr int kNavBtnSize = 32;
constexpr int kNavBtnGap = 6;
constexpr int kOmniboxTop = kNavRowTop + kNavBtnSize + 8;
constexpr int kOmniboxHeight = 34;
constexpr int kTabHeight = 34;
constexpr int kTabGap = 4;
constexpr int kWorkspaceTop = kOmniboxTop + kOmniboxHeight + 6;
inline int GetTabListTop() {
    return Settings::IsWorkspacesEnabled() ? (kWorkspaceTop + 30) : (kOmniboxTop + kOmniboxHeight + 12);
}
constexpr float kCornerRadius = 6.0f;

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
} // namespace

bool BrowserWindow::Create(HINSTANCE hInstance, int nCmdShow) {
    Settings::Load();
    int wx = CW_USEDEFAULT, wy = CW_USEDEFAULT, ww = 1280, wh = 820;
    bool wmax = false;
    Settings::GetWindowState(wx, wy, ww, wh, wmax);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;

    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(
        0,
        kWindowClass,
        L"Winter",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        wx, wy, ww, wh,
        nullptr, nullptr, hInstance, this
    );

    if (!hwnd_) return false;

    MARGINS margins = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    ApplyTheme();
    ShowWindow(hwnd_, wmax ? SW_SHOWMAXIMIZED : nCmdShow);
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
        if (self) {
            if (msg == WM_KILLFOCUS) {
                self->autocompleteItems_.clear();
                self->autocompleteIndex_ = -1;
            } else {
                self->UpdateAutocomplete();
            }
            InvalidateRect(self->hwnd_, nullptr, FALSE);
        }
    }
    if (msg == WM_CHAR) {
        if (wParam == 0x7F || (wParam < 32 && wParam != VK_BACK && wParam != VK_RETURN)) {
            return 0;
        }
    }
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_ESCAPE && self) {
            self->autocompleteItems_.clear();
            self->autocompleteIndex_ = -1;
            if (!self->tabs_.empty()) self->tabs_[self->activeTabIndex_]->FocusWebView();
            InvalidateRect(self->hwnd_, nullptr, FALSE);
            return 0;
        }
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
        if (wParam == VK_UP || wParam == VK_DOWN) {
            if (self && !self->autocompleteItems_.empty()) {
                int n = static_cast<int>(self->autocompleteItems_.size());
                if (wParam == VK_DOWN) {
                    self->autocompleteIndex_ = (self->autocompleteIndex_ + 1) % n;
                } else {
                    self->autocompleteIndex_ = (self->autocompleteIndex_ <= 0) ? (n - 1) : (self->autocompleteIndex_ - 1);
                }
                InvalidateRect(self->hwnd_, nullptr, FALSE);
                return 0;
            }
        }
        if (wParam == VK_RETURN) {
            std::wstring url;
            if (self && self->autocompleteIndex_ >= 0 &&
                static_cast<size_t>(self->autocompleteIndex_) < self->autocompleteItems_.size()) {
                url = self->autocompleteItems_[self->autocompleteIndex_].url;
            } else {
                int len = GetWindowTextLengthW(hwnd);
                std::wstring text(len, L'\0');
                GetWindowTextW(hwnd, text.data(), len + 1);
                url = Omnibox::ResolveInput(text);
            }
            if (self && !self->tabs_.empty()) {
                self->autocompleteItems_.clear();
                self->autocompleteIndex_ = -1;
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
        case WM_LBUTTONDBLCLK:
            OnLButtonDblClk(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_RBUTTONUP:
            OnRButtonUp(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_COMMAND:
            if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == kOmniboxId) {
                UpdateAutocomplete();
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == kCmdBoxId) {
                UpdateCommandPalette();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE:
            OnMouseMove(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_SETCURSOR: {
            if (isResizingSidebar_ || isDraggingSplitDivider_) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
            if (LOWORD(lParam) == HTCLIENT) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd_, &pt);
                int x = PxToDip(pt.x);
                if (sidebarVisible_ && std::abs(x - sidebarWidth_) <= 5) {
                    SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                    return TRUE;
                }
                if (splitViewActive_) {
                    RECT dr = GetSplitDividerRect();
                    if (pt.x >= dr.left - DipToPx(3) && pt.x <= dr.right + DipToPx(3)) {
                        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                        return TRUE;
                    }
                }
            }
            break;
        }
        case WM_MOUSELEAVE: {
            trackingMouseLeave_ = false;
            hoveredTabIndex_ = -1;
            hoveredNavBtn_ = -1;
            hoveredBottomBtn_ = -1;
            hoveredSplitDivider_ = false;
            for (auto& kv : tabHoverAnim_) StartAnim(kv.second, 0.0f);
            for (auto& a : navBtnAnim_) StartAnim(a, 0.0f);
            for (auto& a : bottomBtnAnim_) StartAnim(a, 0.0f);
            SetTimer(hwnd_, kHoverTimerId, 16, nullptr);
            return 0;
        }
        case WM_TIMER:
            if (wParam == kToastTimerId) {
                KillTimer(hwnd_, kToastTimerId);
                toastText_.clear();
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (wParam == kHoverTimerId) {
                bool animating = false;
                auto now = std::chrono::steady_clock::now();
                for (size_t i = 0; i < tabs_.size(); ++i) {
                    auto& anim = tabHoverAnim_[tabs_[i]->Id()];
                    float target = (static_cast<int>(i) == hoveredTabIndex_) ? 1.0f : 0.0f;
                    StartAnim(anim, target);
                    if (StepAnim(anim, now)) animating = true;
                    double spawnMs = std::chrono::duration<double, std::milli>(now - tabs_[i]->CreatedTime()).count();
                    if (spawnMs < kAnimDurationMs) animating = true;
                }
                for (int b = 0; b < 4; ++b) {
                    StartAnim(navBtnAnim_[b], (hoveredNavBtn_ == b) ? 1.0f : 0.0f);
                    if (StepAnim(navBtnAnim_[b], now)) animating = true;
                }
                for (int b = 0; b < 3; ++b) {
                    StartAnim(bottomBtnAnim_[b], (hoveredBottomBtn_ == b) ? 1.0f : 0.0f);
                    if (StepAnim(bottomBtnAnim_[b], now)) animating = true;
                }
                if (!animating) KillTimer(hwnd_, kHoverTimerId);
                RECT sidebarArea = {0, 0, DipToPx(sidebarWidth_), 0};
                RECT wrc;
                GetClientRect(hwnd_, &wrc);
                sidebarArea.bottom = wrc.bottom;
                InvalidateRect(hwnd_, &sidebarArea, FALSE);
            } else if (wParam == kSessionSaveTimerId) {
                SaveSession(false);
            } else if (wParam == kHibernateTimerId) {
                int mins = Settings::GetHibernateMinutes();
                if (mins > 0) {
                    auto now = std::chrono::steady_clock::now();
                    bool anyHibernated = false;
                    for (size_t i = 0; i < tabs_.size(); ++i) {
                        if (i == activeTabIndex_) continue;
                        if (tabs_[i]->IsLoaded() && !tabs_[i]->IsPinned() && !tabs_[i]->IsPlayingAudio()) {
                            if (now - tabs_[i]->LastActiveTime() >= std::chrono::minutes(mins)) {
                                tabs_[i]->Hibernate();
                                anyHibernated = true;
                            }
                        }
                    }
                    if (anyHibernated) InvalidateRect(hwnd_, nullptr, FALSE);
                }
            } else if (wParam == kGroupAnimTimerId) {
                bool animating = false;
                for (auto& kv : collapsedGroups_) {
                    float target = kv.second ? 0.0f : 1.0f;
                    float& cur = groupAnimProgress_[kv.first];
                    if (std::abs(cur - target) > 0.02f) {
                        cur += (target - cur) * 0.25f;
                        animating = true;
                    } else {
                        cur = target;
                    }
                }
                if (!animating) KillTimer(hwnd_, kGroupAnimTimerId);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_CTLCOLOREDIT: {
            HWND hEdit = reinterpret_cast<HWND>(lParam);
            if (hEdit == omnibox_ || hEdit == cmdBox_ || hEdit == groupRenameBox_) {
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
        case WM_APP + 10:
            UpdateTheme();
            return 0;
        case WM_APP + 11: {
            const auto& uname = Settings::GetUserName();
            for (auto& t : tabs_) {
                if (t && t->IsLoaded()) t->UpdateNewTabUserName(uname);
            }
            return 0;
        }
        case WM_APP + 12:
            toastText_ = L"Browsing data cleared";
            SetTimer(hwnd_, kToastTimerId, 2200, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            POINT pt = {static_cast<int>(static_cast<short>(LOWORD(lParam))), static_cast<int>(static_cast<short>(HIWORD(lParam)))};
            ScreenToClient(hwnd_, &pt);
            if (sidebarVisible_ && PxToDip(pt.x) < sidebarWidth_) {
                tabScrollOffset_ = std::clamp(tabScrollOffset_ - (delta / 120) * 36, 0, maxTabScroll_);
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            ULONGLONG now = GetTickCount64();
            if (delta > 0 && !tabs_.empty() && now - lastGestureTick_ > 1000) {
                if (now - lastPullTick_ > 300) pullDownDelta_ = 0;
                pullDownDelta_ += delta;
                lastPullTick_ = now;
                if (pullDownDelta_ >= 360) {
                    pullDownDelta_ = 0;
                    lastGestureTick_ = now;
                    Tab* active = tabs_[activeTabIndex_].get();
                    if (active && active->IsLoaded()) {
                        active->Reload();
                    }
                    return 0;
                }
            } else if (delta < 0) {
                pullDownDelta_ = 0;
            }
            break;
        }
        case WM_MOUSEHWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            ULONGLONG now = GetTickCount64();
            if (now - lastGestureTick_ > 600 && !tabs_.empty()) {
                if (delta <= -120) {
                    lastGestureTick_ = now;
                    tabs_[activeTabIndex_]->GoBack();
                    return 0;
                } else if (delta >= 120) {
                    lastGestureTick_ = now;
                    tabs_[activeTabIndex_]->GoForward();
                    return 0;
                }
            }
            break;
        }
        case WM_DPICHANGED: {
            UINT newDpi = HIWORD(wParam);
            if (newDpi == 0) newDpi = 96;
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(
                hwnd_, nullptr,
                suggested->left, suggested->top,
                suggested->right - suggested->left, suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE
            );
            if (renderTarget_) {
                renderTarget_->SetDpi(static_cast<float>(newDpi), static_cast<float>(newDpi));
            }
            if (uiFont_) DeleteObject(uiFont_);
            uiFont_ = CreateFontW(
                -MulDiv(14, newDpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text"
            );
            if (omnibox_) SendMessageW(omnibox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
            if (!tabs_.empty()) {
                tabs_[activeTabIndex_]->SetRasterizationScale(static_cast<double>(newDpi) / 96.0);
            }
            InvalidateRect(hwnd_, nullptr, TRUE);
            return 0;
        }
        case WM_DESTROY: {
            WINDOWPLACEMENT wp = {sizeof(wp)};
            if (GetWindowPlacement(hwnd_, &wp)) {
                RECT& r = wp.rcNormalPosition;
                Settings::SetWindowState(r.left, r.top, r.right - r.left, r.bottom - r.top, wp.showCmd == SW_SHOWMAXIMIZED);
                Settings::Save();
            }
            SaveSession(true);
            DiscardDeviceResources();
            if (uiFont_) DeleteObject(uiFont_);
            if (omniboxBrush_) DeleteObject(omniboxBrush_);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void BrowserWindow::OnCreate() {
    Settings::Load();
    ApplyTheme();
    Storage::LoadBookmarks();
    Storage::LoadHistory();
    InitDirect2D();

    uiFont_ = CreateFontW(
        -MulDiv(14, GetDpiForWindow(hwnd_), 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text"
    );

    omnibox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        DipToPx(kSidebarPadding + 10), DipToPx(kOmniboxTop + 8),
        DipToPx(sidebarWidth_ - 2 * kSidebarPadding - 20), DipToPx(kOmniboxHeight - 16),
        hwnd_, reinterpret_cast<HMENU>(kOmniboxId), nullptr, nullptr
    );
    SendMessageW(omnibox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SendMessageW(omnibox_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search or enter address..."));
    SetWindowSubclass(omnibox_, OmniboxProc, 1, reinterpret_cast<DWORD_PTR>(this));

    cmdBox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | ES_AUTOHSCROLL,
        DipToPx(kSidebarPadding + 8), DipToPx(GetTabListTop() + 4),
        DipToPx(sidebarWidth_ - 2 * kSidebarPadding - 16), DipToPx(26),
        hwnd_, reinterpret_cast<HMENU>(kCmdBoxId), nullptr, nullptr
    );
    SendMessageW(cmdBox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SendMessageW(cmdBox_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Type a command..."));

    groupRenameBox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | ES_AUTOHSCROLL,
        0, 0, 100, 22,
        hwnd_, reinterpret_cast<HMENU>(kGroupRenameBoxId), nullptr, nullptr
    );
    SendMessageW(groupRenameBox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SetWindowSubclass(groupRenameBox_, [](HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) -> LRESULT {
        auto* self = reinterpret_cast<BrowserWindow*>(ref);
        if (m == WM_KEYDOWN && wp == VK_RETURN) {
            wchar_t buf[128] = {};
            GetWindowTextW(h, buf, 128);
            std::wstring newName(buf);
            if (!newName.empty() && !self->renamingProfileOld_.empty()) {
                Settings::RenameProfile(self->renamingProfileOld_, newName);
                self->renamingProfileOld_.clear();
            } else if (!newName.empty() && !self->renamingGroupOld_.empty() && newName != self->renamingGroupOld_) {
                for (auto& t : self->tabs_) {
                    if (t->GroupName() == self->renamingGroupOld_) t->SetGroup(newName, t->GroupColor());
                }
                if (self->collapsedGroups_.count(self->renamingGroupOld_)) {
                    self->collapsedGroups_[newName] = self->collapsedGroups_[self->renamingGroupOld_];
                    self->collapsedGroups_.erase(self->renamingGroupOld_);
                }
            }
            self->renamingGroupOld_.clear();
            self->renamingProfileOld_.clear();
            ShowWindow(h, SW_HIDE);
            InvalidateRect(self->hwnd_, nullptr, FALSE);
            return 0;
        }
        if ((m == WM_KEYDOWN && wp == VK_ESCAPE) || m == WM_KILLFOCUS) {
            ShowWindow(h, SW_HIDE);
        }
        return DefSubclassProc(h, m, wp, lp);
    }, 2, reinterpret_cast<DWORD_PTR>(this));

    tabRenameBox_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | ES_AUTOHSCROLL,
        0, 0, 100, 22,
        hwnd_, reinterpret_cast<HMENU>(kTabRenameBoxId), nullptr, nullptr
    );
    SendMessageW(tabRenameBox_, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
    SetWindowSubclass(tabRenameBox_, [](HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ref) -> LRESULT {
        auto* self = reinterpret_cast<BrowserWindow*>(ref);
        if (m == WM_KEYDOWN && wp == VK_RETURN) {
            wchar_t buf[256] = {};
            GetWindowTextW(h, buf, 256);
            std::wstring newTitle(buf);
            if (!newTitle.empty() && self->renamingTabId_ != 0) {
                Tab* t = self->FindTabById(self->renamingTabId_);
                if (t) {
                    t->SetTitle(newTitle);
                }
                self->renamingTabId_ = 0;
            }
            ShowWindow(h, SW_HIDE);
            InvalidateRect(self->hwnd_, nullptr, FALSE);
            return 0;
        }
        if ((m == WM_KEYDOWN && wp == VK_ESCAPE) || m == WM_KILLFOCUS) {
            ShowWindow(h, SW_HIDE);
        }
        return DefSubclassProc(h, m, wp, lp);
    }, 3, reinterpret_cast<DWORD_PTR>(this));
    g_hookTarget = this;
    if (!g_gestureHook) {
        g_gestureHook = SetWindowsHookExW(WH_GETMESSAGE, GestureHookProc, nullptr, GetCurrentThreadId());
    }
    SetTimer(hwnd_, kHibernateTimerId, 300000, nullptr);  // 5min interval, matches hibernation check frequency
    SetTimer(hwnd_, kSessionSaveTimerId, 5000, nullptr);
    InitWebViewEnvironment();
    Session::LoadClosedTabs(closedTabs_);
    RestoreStartupTabs();
}

void BrowserWindow::RestoreStartupTabs() {
    auto mode = Settings::GetStartupMode();
    if (mode == Settings::StartupMode::SpecificUrl && !Settings::GetStartupUrl().empty()) {
        CreateTab(Omnibox::ResolveInput(Settings::GetStartupUrl()), true);
        SaveSession(false);
        return;
    }
    Session::State saved;
    bool hasSaved = Session::Load(saved) && !saved.tabs.empty();
    if (hasSaved && (!saved.cleanExit || mode == Settings::StartupMode::ContinueSession)) {
        for (const auto& t : saved.tabs) {
            auto tab = std::make_unique<Tab>(nextTabId_++, t.url);
            if (!t.title.empty()) tab->SetTitle(t.title);
            tab->SetPinned(t.pinned);
            if (t.scrollY > 0) tab->SetPendingScrollY(t.scrollY);
            if (!t.groupName.empty()) tab->SetGroup(t.groupName, t.groupColor);
            tabs_.push_back(std::move(tab));
        }
        SwitchToTab(saved.activeIndex < tabs_.size() ? saved.activeIndex : 0);
        if (!saved.cleanExit) {
            toastText_ = L"Session Restored";
            SetTimer(hwnd_, kToastTimerId, 2200, nullptr);
        }
    } else {
        CreateTab(L"about:blank", true);
        Session::State initState;
        initState.activeIndex = 0;
        initState.tabs.push_back({L"about:blank", L"New Tab", false});
        Session::SaveWorkspace(activeWorkspace_, initState);
    }
    SaveSession(false);
}

void BrowserWindow::SwitchProfile(const std::wstring& name) {
    if (name == Settings::GetActiveProfile()) return;
    SaveSession(true);
    CloseSplitView();
    bookmarkPopup_.Close();
    if (findOverlay_.IsVisible()) findOverlay_.Hide();

    tabs_.clear();
    activeTabIndex_ = 0;

    Settings::SwitchProfile(name);
    Settings::Load();
    Storage::LoadBookmarks();
    Storage::LoadHistory();
    Storage::LoadDownloads();
    Session::LoadClosedTabs(closedTabs_);

    ApplyTheme();
    RestoreStartupTabs();

    toastText_ = L"Profile: " + Settings::GetActiveProfile();
    SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void BrowserWindow::SwitchWorkspace(const std::wstring& name) {
    if (name == activeWorkspace_) return;
    CloseSplitView();
    if (!activeWorkspace_.empty() && !tabs_.empty()) {
        Session::State curState;
        curState.activeIndex = activeTabIndex_;
        for (const auto& t : tabs_) {
            curState.tabs.push_back({t->Url(), t->Title(), t->IsPinned(), Storage::IsReadLater(t->Url()), t->ScrollY(), t->GroupName(), t->GroupColor()});
        }
        Session::SaveWorkspace(activeWorkspace_, curState);
    }

    tabs_.clear();
    activeTabIndex_ = 0;
    activeWorkspace_ = name;

    Session::State nextState;
    if (Session::LoadWorkspace(name, nextState) && !nextState.tabs.empty()) {
        for (const auto& st : nextState.tabs) {
            auto tab = std::make_unique<Tab>(nextTabId_++, st.url);
            if (!st.title.empty()) tab->SetTitle(st.title);
            tab->SetPinned(st.pinned);
            if (st.scrollY > 0) tab->SetPendingScrollY(st.scrollY);
            if (!st.groupName.empty()) tab->SetGroup(st.groupName, st.groupColor);
            tabs_.push_back(std::move(tab));
        }
        SwitchToTab(nextState.activeIndex < tabs_.size() ? nextState.activeIndex : 0);
    } else {
        CreateTab(L"about:blank", true);
        Session::State initState;
        initState.activeIndex = 0;
        initState.tabs.push_back({L"about:blank", L"New Tab", false});
        Session::SaveWorkspace(activeWorkspace_, initState);
    }
    toastText_ = L"Workspace: " + activeWorkspace_;
    SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void BrowserWindow::ShowWorkspaceMenu() {
    if (contextMenu_.IsOpen() || contextMenu_.WasJustClosed()) {
        contextMenu_.Close();
        return;
    }
    auto list = Session::ListWorkspaces();
    std::vector<ContextMenuItem> items;
    for (size_t i = 0; i < list.size(); ++i) {
        items.push_back({static_cast<int>(100 + i), list[i], list[i] == activeWorkspace_, false});
    }
    items.push_back({0, L"", false, true});
    items.push_back({1, L"+ New Workspace", false, false});

    POINT pt = {DipToPx(kSidebarPadding), DipToPx(GetWorkspaceTop() + 26)};
    ClientToScreen(hwnd_, &pt);
    float scale = GetDpiForWindow(hwnd_) / 96.0f;
    contextMenu_.Show(hwnd_, pt.x, pt.y, scale, Design::IsSystemDarkMode(), std::move(items),
        [this, list](int cmd) {
            if (cmd == 1) {
                int n = static_cast<int>(list.size()) + 1;
                std::wstring nm;
                do {
                    nm = L"Workspace " + std::to_wstring(n++);
                } while (std::find(list.begin(), list.end(), nm) != list.end());
                SwitchWorkspace(nm);
            } else if (cmd >= 100 && static_cast<size_t>(cmd - 100) < list.size()) {
                SwitchWorkspace(list[static_cast<size_t>(cmd - 100)]);
            }
        },
        nullptr, nullptr,
        [this, list](int cmd, int sx, int sy) mutable {
            if (list.size() <= 1 || cmd < 100 || static_cast<size_t>(cmd - 100) >= list.size()) return;
            std::wstring target = list[static_cast<size_t>(cmd - 100)];
            if (target == L"Personal") return;
            std::vector<ContextMenuItem> witems = {{1, L"Delete Workspace", false, false}};
            float sc = GetDpiForWindow(hwnd_) / 96.0f;
            subContextMenu_.SetOnClose([this]() { contextMenu_.SetKeepOpenOnBlur(false); });
            subContextMenu_.Show(hwnd_, sx, sy, sc, Design::IsSystemDarkMode(), std::move(witems), [this, target](int wcmd) {
                contextMenu_.SetKeepOpenOnBlur(false);
                contextMenu_.Close();
                if (wcmd == 1) {
                    if (target == activeWorkspace_) {
                        CloseSplitView();
                        tabs_.clear();
                        activeTabIndex_ = 0;
                        activeWorkspace_.clear();
                    }
                    Session::DeleteWorkspace(target);
                    if (activeWorkspace_.empty()) {
                        auto rem = Session::ListWorkspaces();
                        SwitchWorkspace(rem.empty() ? L"Personal" : rem.front());
                    }
                    InvalidateRect(hwnd_, nullptr, TRUE);
                }
            });
        }
    );
}

void BrowserWindow::ShowProfileMenu() {
    if (contextMenu_.IsOpen() || contextMenu_.WasJustClosed()) {
        contextMenu_.Close();
        return;
    }
    auto profiles = Settings::ListProfiles();
    std::wstring active = Settings::GetActiveProfile();
    std::vector<ContextMenuItem> items;
    for (size_t i = 0; i < profiles.size(); ++i) {
        items.push_back({static_cast<int>(100 + i), profiles[i], profiles[i] == active, false});
    }
    items.push_back({0, L"", false, true});
    items.push_back({1, L"+ New Profile", false, false});

    RECT rc;
    GetClientRect(hwnd_, &rc);
    int bottomY = PxToDip(rc.bottom) - 42;
    POINT pt = {DipToPx(sidebarWidth_ - kSidebarPadding - 188), DipToPx(bottomY)};
    ClientToScreen(hwnd_, &pt);
    float scale = GetDpiForWindow(hwnd_) / 96.0f;
    contextMenu_.Show(hwnd_, pt.x, pt.y, scale, Design::IsSystemDarkMode(), std::move(items),
        [this, profiles](int cmd) {
            if (cmd == 1) {
                std::wstring newName = L"Profile " + std::to_wstring(profiles.size() + 1);
                Settings::CreateProfile(newName);
                SwitchProfile(newName);
            } else if (cmd >= 100 && static_cast<size_t>(cmd - 100) < profiles.size()) {
                SwitchProfile(profiles[static_cast<size_t>(cmd - 100)]);
            }
        },
        nullptr,
        [this, profiles, active](int cmd) {
            if (cmd >= 100 && static_cast<size_t>(cmd - 100) < profiles.size()) {
                std::wstring target = profiles[static_cast<size_t>(cmd - 100)];
                Settings::DeleteProfile(target);
                if (target == active) {
                    SwitchProfile(L"Default");
                }
            }
        },
        [this, profiles, active](int cmd, int sx, int sy) {
            if (cmd < 100 || static_cast<size_t>(cmd - 100) >= profiles.size()) return;
            std::wstring target = profiles[static_cast<size_t>(cmd - 100)];
            std::vector<ContextMenuItem> pitems;
            pitems.push_back({1, L"Rename Profile", false, false});
            if (target != L"Default") {
                pitems.push_back({2, L"Delete Profile", false, false});
            }
            float sc = GetDpiForWindow(hwnd_) / 96.0f;
            subContextMenu_.SetOnClose([this]() { contextMenu_.SetKeepOpenOnBlur(false); });
            subContextMenu_.Show(hwnd_, sx, sy, sc, Design::IsSystemDarkMode(), std::move(pitems), [this, target, active](int pcmd) {
                contextMenu_.SetKeepOpenOnBlur(false);
                contextMenu_.Close();
                if (pcmd == 1 && groupRenameBox_) {
                    renamingProfileOld_ = target;
                    renamingGroupOld_.clear();
                    RECT wrc;
                    GetClientRect(hwnd_, &wrc);
                    int bY = PxToDip(wrc.bottom) - 42;
                    int px = sidebarWidth_ - kSidebarPadding - 108;
                    SetWindowTextW(groupRenameBox_, target.c_str());
                    MoveWindow(groupRenameBox_, DipToPx(px + 6), DipToPx(bY + 6), DipToPx(96), DipToPx(20), TRUE);
                    ShowWindow(groupRenameBox_, SW_SHOW);
                    SetFocus(groupRenameBox_);
                    SendMessageW(groupRenameBox_, EM_SETSEL, 0, -1);
                } else if (pcmd == 2) {
                    if (target == active) {
                        tabs_.clear();
                        activeTabIndex_ = 0;
                    }
                    Settings::DeleteProfile(target);
                    if (target == active) SwitchProfile(L"Default");
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            });
        }
    );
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
                            if (!tabs_.empty() && tab == tabs_[activeTabIndex_].get()) {
                                tab->SetBounds(GetWebViewBounds());
                                if (!tab->IsLoading()) UpdateOmniboxText();
                            }
                            InvalidateRect(hwnd_, nullptr, FALSE);
                        },
                        [this](UINT vk, bool ctrl, bool alt) {
                            return HandleShortcut(vk, ctrl, alt);
                        },
                        [this](const std::wstring& fn, const std::wstring& fp, INT64 rec, INT64 tot, bool done) {
                            dlFilename_ = fn;
                            dlFilePath_ = fp;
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
    if (url.rfind(L"search://", 0) == 0) {
        for (size_t i = 0; i < tabs_.size(); ++i) {
            if (tabs_[i]->Url() == url) {
                SwitchToTab(i);
                return;
            }
        }
    }
    auto tab = std::make_unique<Tab>(nextTabId_++, url);
    tabs_.push_back(std::move(tab));
    SetTimer(hwnd_, kHoverTimerId, 16, nullptr);
    if (activate) {
        SwitchToTab(tabs_.size() - 1);
    } else {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void BrowserWindow::CloseTab(size_t index) {
    if (index >= tabs_.size()) return;
    uint64_t closedId = tabs_[index]->Id();
    const std::wstring& closedUrl = tabs_[index]->Url();
    if (!closedUrl.empty() && closedUrl != L"about:blank") {
        closedTabs_.push_back(closedUrl);
        Session::SaveClosedTabs(closedTabs_);
    }
    tabHoverAnim_.erase(closedId);
    tabs_.erase(tabs_.begin() + index);
    if (splitViewActive_ && (closedId == splitLeftId_ || closedId == splitRightId_)) {
        CloseSplitView();
    }
    if (tabs_.empty()) {
        activeTabIndex_ = 0;
        PostQuitMessage(0);
        return;
    }
    if (activeTabIndex_ >= tabs_.size()) {
        activeTabIndex_ = tabs_.size() - 1;
    }
    SwitchToTab(activeTabIndex_);
}

Tab* BrowserWindow::FindTabById(uint64_t id) const {
    for (const auto& t : tabs_) {
        if (t && t->Id() == id) return t.get();
    }
    return nullptr;
}

int BrowserWindow::FindTabIndexById(uint64_t id) const {
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i] && tabs_[i]->Id() == id) return static_cast<int>(i);
    }
    return -1;
}

RECT BrowserWindow::GetSplitDividerRect() const {
    RECT content = GetWebViewBounds();
    int divPx = DipToPx(kSplitDividerWidth);
    int availW = std::max(0L, (content.right - content.left) - divPx);
    int leftW = static_cast<int>(availW * splitRatio_);
    return { content.left + leftW, content.top, content.left + leftW + divPx, content.bottom };
}

void BrowserWindow::UpdateWebViewBounds() {
    if (tabs_.empty()) return;
    if (splitViewActive_) {
        Tab* leftTab = FindTabById(splitLeftId_);
        Tab* rightTab = FindTabById(splitRightId_);
        if (leftTab && rightTab) {
            RECT content = GetWebViewBounds();
            RECT div = GetSplitDividerRect();
            RECT leftRc = { content.left, content.top, div.left, content.bottom };
            RECT rightRc = { div.right, content.top, content.right, content.bottom };
            leftTab->SetBounds(leftRc);
            rightTab->SetBounds(rightRc);
            return;
        }
        splitViewActive_ = false;
        splitLeftId_ = 0;
        splitRightId_ = 0;
    }
    tabs_[activeTabIndex_]->SetBounds(GetWebViewBounds());
}

void BrowserWindow::OpenSplitView(size_t leftIndex) {
    if (leftIndex >= tabs_.size()) return;
    uint64_t leftId = tabs_[leftIndex]->Id();

    auto rightTab = std::make_unique<Tab>(nextTabId_++, L"about:blank");
    uint64_t rightId = rightTab->Id();
    size_t insertPos = leftIndex + 1;
    tabs_.insert(tabs_.begin() + insertPos, std::move(rightTab));
    SetTimer(hwnd_, kHoverTimerId, 16, nullptr);

    splitViewActive_ = true;
    splitLeftId_ = leftId;
    splitRightId_ = rightId;
    splitRatio_ = 0.5f;

    for (size_t i = 0; i < tabs_.size(); ++i) {
        bool vis = (tabs_[i]->Id() == splitLeftId_ || tabs_[i]->Id() == splitRightId_);
        tabs_[i]->Show(vis);
    }
    activeTabIndex_ = insertPos;

    auto initTab = [this](Tab* t, const RECT& b) {
        if (!t) return;
        t->TouchActive();
        t->SetBounds(b);
        if (webViewEnv_ && !t->IsLoaded()) {
            t->EnsureWebView(
                hwnd_, webViewEnv_.Get(), b,
                [this](Tab* tab) {
                    if (!tabs_.empty() && tab == tabs_[activeTabIndex_].get() && !tab->IsLoading()) {
                        UpdateOmniboxText();
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                },
                [this](UINT vk, bool ctrl, bool alt) {
                    return HandleShortcut(vk, ctrl, alt);
                },
                [this](const std::wstring& fn, const std::wstring& fp, INT64 rec, INT64 tot, bool done) {
                    dlFilename_ = fn;
                    dlFilePath_ = fp;
                    dlReceived_ = rec;
                    dlTotal_ = tot;
                    dlActive_ = !done;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            );
        }
    };

    RECT content = GetWebViewBounds();
    RECT div = GetSplitDividerRect();
    RECT leftRc = { content.left, content.top, div.left, content.bottom };
    RECT rightRc = { div.right, content.top, content.right, content.bottom };
    initTab(FindTabById(splitLeftId_), leftRc);
    initTab(FindTabById(splitRightId_), rightRc);

    UpdateOmniboxText();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void BrowserWindow::CloseSplitView() {
    if (!splitViewActive_) return;
    splitViewActive_ = false;
    splitLeftId_ = 0;
    splitRightId_ = 0;
    for (size_t i = 0; i < tabs_.size(); ++i) {
        tabs_[i]->Show(i == activeTabIndex_);
    }
    UpdateWebViewBounds();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void BrowserWindow::SwitchToTab(size_t index) {
    if (index >= tabs_.size()) return;
    if (index != activeTabIndex_ && findOverlay_.IsVisible()) {
        findOverlay_.Hide();
    }
    uint64_t targetId = tabs_[index]->Id();
    bool stayInSplit = splitViewActive_ && (targetId == splitLeftId_ || targetId == splitRightId_);
    if (!stayInSplit && splitViewActive_) {
        splitViewActive_ = false;
        splitLeftId_ = 0;
        splitRightId_ = 0;
    }
    for (size_t i = 0; i < tabs_.size(); ++i) {
        bool vis = stayInSplit
            ? (tabs_[i]->Id() == splitLeftId_ || tabs_[i]->Id() == splitRightId_)
            : (i == index);
        tabs_[i]->Show(vis);
    }
    activeTabIndex_ = index;
    Tab* active = tabs_[activeTabIndex_].get();
    active->TouchActive();
    UpdateWebViewBounds();
    RECT initBounds = GetWebViewBounds();
    if (stayInSplit) {
        RECT div = GetSplitDividerRect();
        initBounds = (targetId == splitLeftId_)
            ? RECT{initBounds.left, initBounds.top, div.left, initBounds.bottom}
            : RECT{div.right, initBounds.top, initBounds.right, initBounds.bottom};
    }
    if (webViewEnv_ && !active->IsLoaded()) {
        active->EnsureWebView(
            hwnd_, webViewEnv_.Get(), initBounds,
            [this](Tab* tab) {
                if (!tabs_.empty() && tab == tabs_[activeTabIndex_].get() && !tab->IsLoading()) {
                    UpdateOmniboxText();
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
            },
            [this](UINT vk, bool ctrl, bool alt) {
                return HandleShortcut(vk, ctrl, alt);
            },
            [this](const std::wstring& fn, const std::wstring& fp, INT64 rec, INT64 tot, bool done) {
                dlFilename_ = fn;
                dlFilePath_ = fp;
                dlReceived_ = rec;
                dlTotal_ = tot;
                dlActive_ = !done;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        );
    }
    currentUrl_ = active->Url();
    UpdateOmniboxText();
    active->FocusWebView();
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
    if (tabs_.empty() || !omnibox_) return;
    currentUrl_ = tabs_[activeTabIndex_]->Url();
    const wchar_t* target = (currentUrl_ == L"about:blank") ? L"" : currentUrl_.c_str();
    int len = GetWindowTextLengthW(omnibox_);
    std::wstring current(len, L'\0');
    if (len > 0) GetWindowTextW(omnibox_, current.data(), len + 1);
    if (current != target) {
        SetWindowTextW(omnibox_, target);
    }
}

void BrowserWindow::ApplyTheme() {
    BOOL dark = Design::IsSystemDarkMode() ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, 20, &dark, sizeof(dark));
    DwmSetWindowAttribute(hwnd_, 19, &dark, sizeof(dark));
    if (omniboxBrush_) {
        DeleteObject(omniboxBrush_);
        omniboxBrush_ = nullptr;
    }
    if (omnibox_) InvalidateRect(omnibox_, nullptr, TRUE);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, TRUE);
}

void BrowserWindow::UpdateTheme() {
    ApplyTheme();
    DiscardDeviceResources();
    bool dark = Settings::IsDarkMode();
    std::wstring accentHex = Settings::GetAccentColorHex();
    for (auto& t : tabs_) {
        if (t && t->IsLoaded()) {
            t->UpdateBackgroundColor(dark);
            t->UpdateAccentColor(accentHex);
        }
    }
    if (omnibox_) {
        InvalidateRect(omnibox_, nullptr, TRUE);
        UpdateWindow(omnibox_);
    }
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, TRUE);
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

int BrowserWindow::DipToPx(int dip) const {
    UINT dpi = hwnd_ ? GetDpiForWindow(hwnd_) : 96;
    return MulDiv(dip, dpi ? dpi : 96, 96);
}

int BrowserWindow::PxToDip(int px) const {
    UINT dpi = hwnd_ ? GetDpiForWindow(hwnd_) : 96;
    return MulDiv(px, 96, dpi ? dpi : 96);
}

RECT BrowserWindow::GetWebViewBounds() const {
    RECT rc;
    GetClientRect(hwnd_, &rc);
    if (sidebarVisible_) {
        rc.left += DipToPx(sidebarWidth_);
    }
    return rc;
}

int BrowserWindow::GetBookmarksBarTop() const {
    return kOmniboxTop + kOmniboxHeight + 6;
}

int BrowserWindow::GetWorkspaceTop() const {
    return kWorkspaceTop;
}

int BrowserWindow::GetTabListTopLayout() const {
    return GetTabListTop();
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
            DipToPx(kSidebarPadding + 10), DipToPx(kOmniboxTop + 8),
            DipToPx(sidebarWidth_ - 2 * kSidebarPadding - 20), DipToPx(kOmniboxHeight - 16),
            TRUE
        );
    }
    if (findOverlay_.IsVisible()) {
        float scale = GetDpiForWindow(hwnd_) / 96.0f;
        if (scale <= 0.0f) scale = 1.0f;
        RECT rc;
        GetClientRect(hwnd_, &rc);
        POINT pt = { rc.right - static_cast<int>(360 * scale), static_cast<int>(52 * scale) };
        ClientToScreen(hwnd_, &pt);
        findOverlay_.UpdatePosition(pt.x, pt.y);
    }
    UpdateWebViewBounds();
    InvalidateRect(hwnd_, nullptr, TRUE);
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
            13.0f,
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
        dwriteFactory_->CreateTextFormat(
            L"Segoe Fluent Icons",
            nullptr,
            DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            16.0f,
            L"en-us",
            fluentIconFormat_.GetAddressOf()
        );
        if (fluentIconFormat_) {
            fluentIconFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fluentIconFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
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
    if (renderTarget_) {
        UINT dpi = GetDpiForWindow(hwnd_);
        if (dpi == 0) dpi = 96;
        renderTarget_->SetDpi(static_cast<float>(dpi), static_cast<float>(dpi));
    }
}

void BrowserWindow::DrawBookmarkRibbon(ID2D1SolidColorBrush* brush, float cx, float cy, bool filled, D2D1_COLOR_F color) {
    if (!d2dFactory_ || !renderTarget_ || !brush) return;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
    if (FAILED(d2dFactory_->CreatePathGeometry(path.GetAddressOf())) || !path) return;

    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(path->Open(sink.GetAddressOf())) && sink) {
        // Clean modern bookmark ribbon: rounded top corners + crisp inverted V cutout
        sink->BeginFigure(D2D1::Point2F(cx - 5.0f, cy - 5.5f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx - 3.5f, cy - 7.0f), D2D1::SizeF(1.5f, 1.5f), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sink->AddLine(D2D1::Point2F(cx + 3.5f, cy - 7.0f));
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx + 5.0f, cy - 5.5f), D2D1::SizeF(1.5f, 1.5f), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sink->AddLine(D2D1::Point2F(cx + 5.0f, cy + 7.0f));
        sink->AddLine(D2D1::Point2F(cx, cy + 3.0f));
        sink->AddLine(D2D1::Point2F(cx - 5.0f, cy + 7.0f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
    }

    brush->SetColor(color);
    if (filled) {
        renderTarget_->FillGeometry(path.Get(), brush);
    } else {
        renderTarget_->DrawGeometry(path.Get(), brush, 1.5f);
    }
}

D2D1_RECT_F BrowserWindow::GetBookmarkPopupRect(const RECT& rc) const {
    const auto& list = Storage::GetBookmarks();
    size_t count = std::min<size_t>(list.size(), 6);
    float topSectionH = (count == 0) ? 44.0f : (16.0f + count * 30.0f);
    float actionsH = 76.0f; // 2 rows of 34px + 8px padding
    float totalH = topSectionH + 1.0f + actionsH;
    float bottom = static_cast<float>(PxToDip(rc.bottom) - 52);
    float top = std::max(12.0f, bottom - totalH);
    return D2D1::RectF(
        static_cast<float>(kSidebarPadding),
        top,
        static_cast<float>(sidebarWidth_ - kSidebarPadding),
        bottom
    );
}

void BrowserWindow::UpdateAutocomplete() {
    autocompleteItems_.clear();
    autocompleteIndex_ = -1;
    if (!omnibox_ || GetFocus() != omnibox_) return;
    int len = GetWindowTextLengthW(omnibox_);
    if (len <= 0) return;
    std::wstring q(len, L'\0');
    GetWindowTextW(omnibox_, q.data(), len + 1);
    std::transform(q.begin(), q.end(), q.begin(), ::towlower);

    auto match = [&](const Storage::Entry& e) {
        std::wstring u = e.url, t = e.title;
        std::transform(u.begin(), u.end(), u.begin(), ::towlower);
        std::transform(t.begin(), t.end(), t.begin(), ::towlower);
        return u.find(q) != std::wstring::npos || t.find(q) != std::wstring::npos;
    };

    std::unordered_set<std::wstring> seen;
    for (const auto& b : Storage::GetBookmarks()) {
        if (match(b) && seen.insert(b.url).second) autocompleteItems_.push_back(b);
        if (autocompleteItems_.size() >= 5) return;
    }
    for (const auto& h : Storage::GetHistory()) {
        if (match(h) && seen.insert(h.url).second) autocompleteItems_.push_back(h);
        if (autocompleteItems_.size() >= 5) return;
    }
}

void BrowserWindow::UpdateCommandPalette() {
    static const std::vector<std::pair<int, std::wstring>> kAllCmds = {
        {1, L"New Tab"},
        {2, L"Toggle Dark Mode"},
        {3, L"Clear History"},
        {4, L"Open Settings"},
        {5, L"Open History"},
        {6, L"Open Bookmarks"},
        {7, L"Toggle Sidebar"},
        {8, L"Toggle Reader Mode"},
        {9, L"Toggle Mute"},
        {10, L"Save to Read Later"},
        {11, L"Open Read Later"},
        {12, L"Open Downloads"},
        {13, L"New Tab Page"},
        {14, L"Reopen Closed Tab"},
        {15, L"Toggle Split View"},
        {16, L"Close Other Tabs"},
        {17, L"Zoom In"},
        {18, L"Zoom Out"},
        {19, L"Reset Zoom"},
    };
    std::wstring q;
    if (cmdBox_) {
        int len = GetWindowTextLengthW(cmdBox_);
        if (len > 0) {
            q.resize(len);
            GetWindowTextW(cmdBox_, q.data(), len + 1);
            std::transform(q.begin(), q.end(), q.begin(), ::towlower);
        }
    }
    const std::wstring prevQuery = cmdQuery_;
    const int prevSel = cmdSelectedIndex_;
    const int prevScroll = cmdScrollOffset_;
    int prevCmdId = -1;
    std::wstring prevCmdLabel;
    if (prevSel >= 0 && static_cast<size_t>(prevSel) < cmdFiltered_.size()) {
        prevCmdId = cmdFiltered_[prevSel].first;
        prevCmdLabel = cmdFiltered_[prevSel].second;
    }
    cmdFiltered_.clear();
    cmdSelectedIndex_ = 0;
    // cmdScrollOffset_ is preserved across filter updates; caller can reset if needed
    for (const auto& c : kAllCmds) {
        if (q.empty()) {
            cmdFiltered_.push_back(c);
        } else {
            std::wstring lbl = c.second;
            std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::towlower);
            if (lbl.find(q) != std::wstring::npos) cmdFiltered_.push_back(c);
        }
    }
    // Tabs are appended so switching between them is available from the same
    // palette. The filter must drop tabs when it is not open.
    if (cmdPaletteOpen_) {
        for (size_t i = 0; i < tabs_.size(); ++i) {
            std::wstring lbl = L"Tab: " + (tabs_[i]->Title().empty() ? tabs_[i]->Url() : tabs_[i]->Title());
            std::wstring lblL = lbl;
            std::transform(lblL.begin(), lblL.end(), lblL.begin(), ::towlower);
            if (q.empty() || lblL.find(q) != std::wstring::npos) {
                cmdFiltered_.push_back({1000 + static_cast<int>(i), lbl});
            }
        }
    }
    // Preserve selection when query didn't change and selected item is still visible.
    // On query change, reset to top (selection 0, scroll 0).
    if (q == prevQuery) {
        // Check if the previously-selected command is still in the filtered list
        bool stillThere = false;
        int newIdx = 0;
        for (size_t i = 0; i < cmdFiltered_.size(); ++i) {
            if (cmdFiltered_[i].first == prevCmdId && cmdFiltered_[i].second == prevCmdLabel) {
                stillThere = true;
                newIdx = static_cast<int>(i);
                break;
            }
        }
        if (stillThere) {
            cmdSelectedIndex_ = newIdx;
            cmdScrollOffset_ = prevScroll;
        } else {
            cmdSelectedIndex_ = 0;
            cmdScrollOffset_ = 0;
        }
    } else {
        // Query changed, reset to top
        cmdSelectedIndex_ = 0;
        cmdScrollOffset_ = 0;
    }
    // Clamp scroll so that at least one item is in view and the list isn't
    // scrolled past its end. If the list is shorter than the viewport, no
    // scroll is needed.
    const int listSize = static_cast<int>(cmdFiltered_.size());
    if (listSize <= 0) {
        cmdScrollOffset_ = 0;
    } else {
        const int maxScroll = std::max(0, listSize - 1);
        if (cmdScrollOffset_ < 0) cmdScrollOffset_ = 0;
        else if (cmdScrollOffset_ > maxScroll) cmdScrollOffset_ = maxScroll;
    }
    cmdQuery_ = q;
}

void BrowserWindow::ExecuteCommand(int id) {
    cmdPaletteOpen_ = false;
    ShowWindow(cmdBox_, SW_HIDE);
    if (id >= 1000) {
        size_t tIdx = static_cast<size_t>(id - 1000);
        if (tIdx < tabs_.size()) SwitchToTab(tIdx);
    } else if (id == 1) {
        CreateTab(L"about:blank", true);
        FocusOmnibox();
    } else if (id == 2) {
        Settings::SetDarkMode(!Settings::IsDarkMode());
        Settings::Save();
        ApplyTheme();
    } else if (id == 3) {
        Storage::ClearHistory();
        toastText_ = L"History Cleared";
        SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
    } else if (id == 4) {
        CreateTab(L"search://settings", true);
    } else if (id == 5) {
        CreateTab(L"search://history", true);
    } else if (id == 6) {
        CreateTab(L"search://bookmarks", true);
    } else if (id == 7) {
        ToggleSidebar();
    } else if (id == 8) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ToggleReaderMode();
    } else if (id == 9) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ToggleMute();
    } else if (id == 10) {
        if (!tabs_.empty()) {
            const auto& url = tabs_[activeTabIndex_]->Url();
            if (Storage::IsReadLater(url)) {
                Storage::RemoveReadLater(url);
                toastText_ = L"Removed from Read Later";
            } else {
                Storage::AddReadLater(url, tabs_[activeTabIndex_]->Title());
                toastText_ = L"Saved to Read Later";
            }
            SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    } else if (id == 11) {
        CreateTab(L"search://read-later", true);
    } else if (id == 12) {
        CreateTab(L"search://downloads", true);
    } else if (id == 13) {
        CreateTab(L"about:blank", true);
        FocusOmnibox();
    } else if (id == 14) {
        if (!closedTabs_.empty()) {
            std::wstring url = std::move(closedTabs_.back());
            closedTabs_.pop_back();
            Session::SaveClosedTabs(closedTabs_);
            CreateTab(url, true);
        }
    } else if (id == 15) {
        if (splitViewActive_) {
            CloseSplitView();
        } else {
            OpenSplitView(activeTabIndex_);
        }
    } else if (id == 16) {
        if (tabs_.size() > 1) {
            // Close every tab except the active one. Identify the kept tab
            // by pointer so the index bookkeeping can't drift as the vector
            // shrinks, then re-activate it by index at the end.
            Tab* kept = tabs_[activeTabIndex_].get();
            for (size_t i = tabs_.size(); i > 0; --i) {
                if (tabs_[i - 1].get() == kept) continue;
                CloseTab(i - 1);
            }
            for (size_t i = 0; i < tabs_.size(); ++i) {
                if (tabs_[i].get() == kept) {
                    activeTabIndex_ = i;
                    break;
                }
            }
            if (!tabs_.empty()) SwitchToTab(activeTabIndex_);
        }
    } else if (id == 17) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ZoomIn();
    } else if (id == 18) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ZoomOut();
    } else if (id == 19) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ResetZoom();
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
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
            float clientH = static_cast<float>(PxToDip(rc.bottom));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
            renderTarget_->CreateSolidColorBrush(ToD2DColor(theme.sidebarBg), brush.GetAddressOf());

            D2D1_RECT_F sidebarRect = D2D1::RectF(0.0f, 0.0f, static_cast<float>(sidebarWidth_), clientH);
            renderTarget_->FillRectangle(sidebarRect, brush.Get());

            // Sidebar right border
            brush->SetColor(ToD2DColor(theme.border));
            renderTarget_->DrawLine(
                D2D1::Point2F(static_cast<float>(sidebarWidth_) - 0.5f, 0.0f),
                D2D1::Point2F(static_cast<float>(sidebarWidth_) - 0.5f, clientH),
                brush.Get(), 1.0f
            );

            // Minimal navigation buttons (Back, Forward, Reload, New Tab) using Segoe Fluent Icons
            const wchar_t* navIcons[4] = {L"\uE72B", L"\uE72A", L"\uE72C", L"\uE710"};
            bool canBack = !tabs_.empty() && tabs_[activeTabIndex_]->CanGoBack();
            bool canFwd  = !tabs_.empty() && tabs_[activeTabIndex_]->CanGoForward();
            auto* navFmt = fluentIconFormat_ ? fluentIconFormat_.Get() : iconFormat_.Get();
            for (int b = 0; b < 4; ++b) {
                bool enabled = (b == 0) ? canBack : (b == 1) ? canFwd : true;
                float x = (b < 3)
                    ? static_cast<float>(kSidebarPadding + b * (kNavBtnSize + kNavBtnGap))
                    : static_cast<float>(sidebarWidth_ - kSidebarPadding - kNavBtnSize);
                float y = static_cast<float>(kNavRowTop);
                D2D1_RECT_F buttonRect = D2D1::RectF(x, y, x + 32.0f, y + 32.0f);
                D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(buttonRect, 6.0f, 6.0f);
                if (enabled && pressedNavBtn_ == b) {
                    brush->SetColor(ToD2DColor(theme.border));
                    renderTarget_->FillRoundedRectangle(roundedRect, brush.Get());
                } else if (enabled) {
                    float ha = navBtnAnim_[b].value;
                    if (ha > 0.01f) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg, ha));
                        renderTarget_->FillRoundedRectangle(roundedRect, brush.Get());
                    }
                }
                if (navFmt) {
                    brush->SetColor(ToD2DColor(theme.textPrimary, enabled ? 0.9f : 0.30f));
                    renderTarget_->DrawText(
                        navIcons[b], 1, navFmt, buttonRect, brush.Get(),
                        D2D1_DRAW_TEXT_OPTIONS_CLIP
                    );
                }
            }

            // Rounded Omnibox container (8px radius, accent focus ring)
            D2D1_ROUNDED_RECT omniRect = D2D1::RoundedRect(
                D2D1::RectF(
                    static_cast<float>(kSidebarPadding),
                    static_cast<float>(kOmniboxTop),
                    static_cast<float>(sidebarWidth_ - kSidebarPadding),
                    static_cast<float>(kOmniboxTop + kOmniboxHeight)
                ),
                8.0f, 8.0f
            );
            brush->SetColor(ToD2DColor(theme.surfaceBg));
            renderTarget_->FillRoundedRectangle(omniRect, brush.Get());
            if (omnibox_ && GetFocus() == omnibox_) {
                brush->SetColor(ToD2DColor(theme.accent));
                renderTarget_->DrawRoundedRectangle(omniRect, brush.Get(), 1.5f);
            }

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

            auto now = std::chrono::steady_clock::now();
            auto getTabHover = [&](uint64_t id, size_t idx) -> float {
                auto it = tabHoverAnim_.find(id);
                if (it != tabHoverAnim_.end()) return it->second.value;
                return (static_cast<int>(idx) == hoveredTabIndex_) ? 1.0f : 0.0f;
            };
            auto getTabFadeIn = [&](size_t idx) -> float {
                double ms = std::chrono::duration<double, std::milli>(now - tabs_[idx]->CreatedTime()).count();
                return static_cast<float>(std::clamp(ms / kAnimDurationMs, 0.0, 1.0));
            };

            // Count pinned tabs
            size_t pinnedCount = 0;
            for (const auto& t : tabs_) if (t->IsPinned()) ++pinnedCount;
            float regularTop = static_cast<float>(GetTabListTopLayout()) + (pinnedCount > 0 ? 52.0f : 0.0f);

            // Draw pinned tabs as 40x40 squares in a row
            for (size_t i = 0; i < pinnedCount; ++i) {
                float fadeIn = getTabFadeIn(i);
                float px = static_cast<float>(kSidebarPadding + static_cast<int>(i) * 44);
                float py = static_cast<float>(GetTabListTopLayout());
                D2D1_ROUNDED_RECT pRect = D2D1::RoundedRect(D2D1::RectF(px, py, px + 40.0f, py + 40.0f), 8.0f, 8.0f);
                if (i == activeTabIndex_) {
                    brush->SetColor(ToD2DColor(theme.activeTabBg, fadeIn));
                    renderTarget_->FillRoundedRectangle(pRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.accent, fadeIn));
                    renderTarget_->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(px + 11.0f, py + 36.5f, px + 29.0f, py + 39.5f), 1.5f, 1.5f),
                        brush.Get()
                    );
                } else {
                    float ha = getTabHover(tabs_[i]->Id(), i);
                    if (ha > 0.01f) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg, ha * fadeIn));
                        renderTarget_->FillRoundedRectangle(pRect, brush.Get());
                    }
                }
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
                        D2D1_RECT_F favRect = D2D1::RectF(px + 12.0f, py + 12.0f, px + 28.0f, py + 28.0f);
                        renderTarget_->DrawBitmap(bmp.Get(), favRect, fadeIn);
                    }
                }
            }
            if (pinnedCount > 0) {
                brush->SetColor(ToD2DColor(theme.border));
                renderTarget_->DrawLine(
                    D2D1::Point2F(static_cast<float>(kSidebarPadding), regularTop - 6.0f),
                    D2D1::Point2F(static_cast<float>(sidebarWidth_ - kSidebarPadding), regularTop - 6.0f),
                    brush.Get(), 1.0f
                );
            }

            // Tabs (draw non-dragged regular tabs first, then dragged ghost following cursor)
            auto drawTab = [&](size_t i, float opacity, float overrideTop = -1.0f) {
                float effOpacity = opacity * getTabFadeIn(i);
                float h = static_cast<float>(kTabHeight);
                float top = (overrideTop >= 0.0f) ? overrideTop : (regularTop + static_cast<int>(i - pinnedCount) * (kTabHeight + kTabGap));
                D2D1_ROUNDED_RECT tabRect = D2D1::RoundedRect(
                    D2D1::RectF(
                        static_cast<float>(kSidebarPadding),
                        top,
                        static_cast<float>(sidebarWidth_ - kSidebarPadding),
                        top + h
                    ),
                    kCornerRadius, kCornerRadius
                );

                bool isSplitPeer = splitViewActive_ && (tabs_[i]->Id() == splitLeftId_ || tabs_[i]->Id() == splitRightId_);
                if (i == activeTabIndex_) {
                    brush->SetColor(ToD2DColor(theme.activeTabBg, effOpacity));
                    renderTarget_->FillRoundedRectangle(tabRect, brush.Get());
                    if (tabs_[i]->GroupName().empty()) {
                        brush->SetColor(ToD2DColor(theme.accent, effOpacity));
                        renderTarget_->FillRoundedRectangle(
                            D2D1::RoundedRect(D2D1::RectF(tabRect.rect.left, tabRect.rect.top + 6.0f, tabRect.rect.left + 3.0f, tabRect.rect.bottom - 6.0f), 1.5f, 1.5f),
                            brush.Get()
                        );
                    }
                } else if (isSplitPeer) {
                    brush->SetColor(ToD2DColor(theme.activeTabBg, 0.55f * effOpacity));
                    renderTarget_->FillRoundedRectangle(tabRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.accent, 0.45f * effOpacity));
                    renderTarget_->DrawRoundedRectangle(tabRect, brush.Get(), 1.0f);
                } else {
                    float ha = getTabHover(tabs_[i]->Id(), i);
                    if (ha > 0.01f) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg, effOpacity * ha));
                        renderTarget_->FillRoundedRectangle(tabRect, brush.Get());
                    }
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
                        renderTarget_->DrawBitmap(bmp.Get(), favRect, effOpacity);
                        textLeft = tabRect.rect.left + 32.0f;
                    }
                } else if (tabs_[i]->Url().rfind(L"search://", 0) == 0) {
                    const auto& u = tabs_[i]->Url();
                    float cx = tabRect.rect.left + 18.0f;
                    float cy = tabRect.rect.top + h * 0.5f;
                    if (u == L"search://bookmarks") {
                        DrawBookmarkRibbon(brush.Get(), cx, cy, false, ToD2DColor(theme.textSecondary, effOpacity));
                    } else if (fluentIconFormat_) {
                        const wchar_t* glyph = (u == L"search://settings") ? L"\uE713" : L"\uE81C";
                        brush->SetColor(ToD2DColor(theme.textSecondary, effOpacity));
                        D2D1_RECT_F iconRc = D2D1::RectF(tabRect.rect.left + 8.0f, tabRect.rect.top, tabRect.rect.left + 28.0f, tabRect.rect.bottom);
                        renderTarget_->DrawText(glyph, 1, fluentIconFormat_.Get(), iconRc, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                    }
                    textLeft = tabRect.rect.left + 32.0f;
                }

                if (textFormat_) {
                    brush->SetColor(ToD2DColor(i == activeTabIndex_ ? theme.textPrimary : theme.textSecondary, effOpacity));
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

                if (tabs_[i]->IsHibernated() && textFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary, 0.7f * effOpacity));
                    D2D1_RECT_F zRect = D2D1::RectF(
                        tabRect.rect.right - 52.0f,
                        tabRect.rect.top,
                        tabRect.rect.right - 26.0f,
                        tabRect.rect.bottom
                    );
                    renderTarget_->DrawText(L"zzz", 3, textFormat_.Get(), zRect, brush.Get());
                } else if ((tabs_[i]->IsPlayingAudio() || tabs_[i]->IsMuted()) && fluentIconFormat_) {
                    brush->SetColor(ToD2DColor(tabs_[i]->IsMuted() ? theme.textSecondary : theme.accent, effOpacity));
                    D2D1_RECT_F spkRect = D2D1::RectF(
                        tabRect.rect.right - 46.0f,
                        tabRect.rect.top,
                        tabRect.rect.right - 26.0f,
                        tabRect.rect.bottom
                    );
                    const wchar_t* spk = tabs_[i]->IsMuted() ? L"\uE74F" : L"\uE767";
                    renderTarget_->DrawText(spk, 1, fluentIconFormat_.Get(), spkRect, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }

                if ((static_cast<int>(i) == hoveredTabIndex_ || i == activeTabIndex_) && iconFormat_) {
                    brush->SetColor(ToD2DColor(theme.textSecondary, effOpacity));
                    D2D1_RECT_F closeRect = D2D1::RectF(
                        tabRect.rect.right - 26.0f,
                        tabRect.rect.top,
                        tabRect.rect.right - 6.0f,
                        tabRect.rect.bottom
                    );
                    renderTarget_->DrawText(L"×", 1, iconFormat_.Get(), closeRect, brush.Get());
                }
            };

            // Workspace switcher pill
            if (Settings::IsWorkspacesEnabled()) {
                float wsTop = static_cast<float>(GetWorkspaceTop());
                D2D1_ROUNDED_RECT wsRect = D2D1::RoundedRect(
                    D2D1::RectF(static_cast<float>(kSidebarPadding), wsTop, static_cast<float>(sidebarWidth_ - kSidebarPadding), wsTop + 24.0f),
                    6.0f, 6.0f
                );
                brush->SetColor(ToD2DColor(theme.surfaceBg));
                renderTarget_->FillRoundedRectangle(wsRect, brush.Get());
                if (textFormat_) {
                    std::wstring wsLbl = activeWorkspace_ + L" ▾";
                    brush->SetColor(ToD2DColor(theme.textSecondary));
                    renderTarget_->DrawText(wsLbl.c_str(), static_cast<UINT32>(wsLbl.size()), textFormat_.Get(),
                                            D2D1::RectF(wsRect.rect.left + 10.0f, wsRect.rect.top, wsRect.rect.right - 10.0f, wsRect.rect.bottom), brush.Get());
                }
            }

            groupHeaderHits_.clear();
            groupBounds_.clear();
            int listTop = GetTabListTopLayout() + (pinnedCount > 0 ? 52 : 0);
            int curY = listTop - tabScrollOffset_;
            float clipBottom = static_cast<float>(PxToDip(rc.bottom)) - 50.0f;
            renderTarget_->PushAxisAlignedClip(
                D2D1::RectF(0.0f, static_cast<float>(listTop), static_cast<float>(sidebarWidth_), clipBottom),
                D2D1_ANTIALIAS_MODE_PER_PRIMITIVE
            );
            std::wstring lastGrp;
            for (size_t i = pinnedCount; i < tabs_.size(); ++i) {
                const auto& grp = tabs_[i]->GroupName();
                if (!grp.empty() && grp != lastGrp) {
                    lastGrp = grp;
                    bool collapsed = collapsedGroups_[grp];
                    RECT hr = {kSidebarPadding, curY, sidebarWidth_ - kSidebarPadding, curY + 24};
                    groupHeaderHits_.push_back({hr, grp, tabs_[i]->GroupColor()});
                    groupBounds_.push_back({grp, tabs_[i]->GroupColor(), curY, curY + 24});
                    if (dragHoverGroup_ == grp) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg));
                        renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(static_cast<float>(hr.left), static_cast<float>(hr.top), static_cast<float>(hr.right), static_cast<float>(hr.bottom)), 6.0f, 6.0f), brush.Get());
                        brush->SetColor(ToD2DColor(theme.accent));
                        renderTarget_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(static_cast<float>(hr.left), static_cast<float>(hr.top), static_cast<float>(hr.right), static_cast<float>(hr.bottom)), 6.0f, 6.0f), brush.Get(), 1.0f);
                    }

                    brush->SetColor(ToD2DColor(tabs_[i]->GroupColor()));
                    renderTarget_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(static_cast<float>(kSidebarPadding + 8), static_cast<float>(curY + 12)), 4.0f, 4.0f), brush.Get());

                    if (textFormat_ && !(groupRenameBox_ && IsWindowVisible(groupRenameBox_) && renamingGroupOld_ == grp)) {
                        std::wstring hdr = (collapsed ? L"▸ " : L"▾ ") + grp;
                        brush->SetColor(ToD2DColor(theme.textSecondary));
                        renderTarget_->DrawText(hdr.c_str(), static_cast<UINT32>(hdr.size()), textFormat_.Get(),
                                                D2D1::RectF(static_cast<float>(kSidebarPadding + 18), static_cast<float>(curY), static_cast<float>(sidebarWidth_ - kSidebarPadding), static_cast<float>(curY + 24)),
                                                brush.Get());
                    } else if (groupRenameBox_ && IsWindowVisible(groupRenameBox_) && renamingGroupOld_ == grp) {
                        D2D1_ROUNDED_RECT rBg = D2D1::RoundedRect(
                            D2D1::RectF(static_cast<float>(kSidebarPadding + 16), static_cast<float>(curY + 1), static_cast<float>(sidebarWidth_ - kSidebarPadding), static_cast<float>(curY + 23)),
                            6.0f, 6.0f
                        );
                        brush->SetColor(ToD2DColor(theme.surfaceBg));
                        renderTarget_->FillRoundedRectangle(rBg, brush.Get());
                        brush->SetColor(ToD2DColor(theme.border));
                        renderTarget_->DrawRoundedRectangle(rBg, brush.Get(), 1.0f);
                    }
                    curY += 26;
                }
                float anim = 1.0f;
                if (!grp.empty()) {
                    auto it = groupAnimProgress_.find(grp);
                    anim = (it != groupAnimProgress_.end()) ? it->second : (collapsedGroups_[grp] ? 0.0f : 1.0f);
                }
                if (anim < 0.05f) continue;
                if (!(isDragging_ && static_cast<int>(i) == draggingTabIndex_)) {
                    if (!grp.empty()) {
                        brush->SetColor(ToD2DColor(tabs_[i]->GroupColor(), 0.10f * anim));
                        renderTarget_->FillRoundedRectangle(
                            D2D1::RoundedRect(D2D1::RectF(static_cast<float>(kSidebarPadding), static_cast<float>(curY), static_cast<float>(sidebarWidth_ - kSidebarPadding), static_cast<float>(curY + kTabHeight)), kCornerRadius, kCornerRadius),
                            brush.Get()
                        );
                    }
                    drawTab(i, anim, static_cast<float>(curY));
                    if (!grp.empty()) {
                        brush->SetColor(ToD2DColor(tabs_[i]->GroupColor(), anim));
                        renderTarget_->FillRoundedRectangle(
                            D2D1::RoundedRect(D2D1::RectF(static_cast<float>(kSidebarPadding), static_cast<float>(curY + 4), static_cast<float>(kSidebarPadding + 3), static_cast<float>(curY + kTabHeight - 4)), 1.5f, 1.5f),
                            brush.Get()
                        );
                    }
                }
                curY += static_cast<int>((kTabHeight + kTabGap) * anim);
                if (!grp.empty() && !groupBounds_.empty() && groupBounds_.back().name == grp) {
                    groupBounds_.back().bottom = curY;
                }
            }
            if (isDragging_ && draggingTabIndex_ >= 0 && static_cast<size_t>(draggingTabIndex_) < tabs_.size()) {
                float ghostTop = static_cast<float>(dragCurrentY_ - kTabHeight / 2);
                drawTab(static_cast<size_t>(draggingTabIndex_), 0.75f, ghostTop);
            }
            renderTarget_->PopAxisAlignedClip();
            int totalContentH = (curY + tabScrollOffset_) - listTop;
            int visibleH = (PxToDip(rc.bottom) - 50) - listTop;
            maxTabScroll_ = std::max(0, totalContentH - visibleH);
            if (tabScrollOffset_ > maxTabScroll_) tabScrollOffset_ = maxTabScroll_;

            // Omnibox Autocomplete dropdown
            if (!autocompleteItems_.empty() && textFormat_) {
                float acTop = static_cast<float>(kOmniboxTop + kOmniboxHeight + 4);
                float acH = static_cast<float>(autocompleteItems_.size() * 30 + 8);
                D2D1_ROUNDED_RECT acBg = D2D1::RoundedRect(
                    D2D1::RectF(static_cast<float>(kSidebarPadding), acTop, static_cast<float>(sidebarWidth_ - kSidebarPadding), acTop + acH),
                    8.0f, 8.0f
                );
                brush->SetColor(ToD2DColor(theme.surfaceBg));
                renderTarget_->FillRoundedRectangle(acBg, brush.Get());
                brush->SetColor(ToD2DColor(theme.border));
                renderTarget_->DrawRoundedRectangle(acBg, brush.Get(), 1.0f);
                for (size_t i = 0; i < autocompleteItems_.size(); ++i) {
                    D2D1_RECT_F r = D2D1::RectF(acBg.rect.left + 6, acTop + 4 + i * 30.0f, acBg.rect.right - 6, acTop + 4 + (i + 1) * 30.0f);
                    if (static_cast<int>(i) == autocompleteIndex_) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg));
                        renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush.Get());
                    }
                    brush->SetColor(ToD2DColor(theme.textPrimary));
                    const std::wstring& lbl = autocompleteItems_[i].title.empty() ? autocompleteItems_[i].url : autocompleteItems_[i].title;
                    renderTarget_->DrawText(lbl.c_str(), static_cast<UINT32>(lbl.size()), textFormat_.Get(), D2D1::RectF(r.left + 8, r.top, r.right - 8, r.bottom), brush.Get());
                }
            }

            // Command Palette overlay (Ctrl+K)
            if (cmdPaletteOpen_ && textFormat_) {
                const float rowH = 28.0f;
                const int maxRows = 12;
                const int visibleRows = static_cast<int>(cmdFiltered_.size());
                const int startRow = static_cast<int>(cmdScrollOffset_);
                const int rowsToDraw = std::min(maxRows, visibleRows - startRow);
                float cpTop = static_cast<float>(GetTabListTop());
                float cpH = static_cast<float>(40 + rowsToDraw * rowH);
                D2D1_ROUNDED_RECT cpBg = D2D1::RoundedRect(
                    D2D1::RectF(static_cast<float>(kSidebarPadding), cpTop, static_cast<float>(sidebarWidth_ - kSidebarPadding), cpTop + cpH),
                    8.0f, 8.0f
                );
                brush->SetColor(ToD2DColor(theme.surfaceBg));
                renderTarget_->FillRoundedRectangle(cpBg, brush.Get());
                brush->SetColor(ToD2DColor(theme.accent));
                renderTarget_->DrawRoundedRectangle(cpBg, brush.Get(), 1.0f);
                for (int i = 0; i < rowsToDraw; ++i) {
                    const size_t idx = startRow + static_cast<size_t>(i);
                    D2D1_RECT_F r = D2D1::RectF(cpBg.rect.left + 6, cpTop + 36 + i * rowH, cpBg.rect.right - 6, cpTop + 36 + (i + 1) * rowH);
                    if (static_cast<int>(idx) == cmdSelectedIndex_) {
                        brush->SetColor(ToD2DColor(theme.hoverTabBg));
                        renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), brush.Get());
                    }
                    brush->SetColor(ToD2DColor(theme.textPrimary));
                    renderTarget_->DrawText(cmdFiltered_[idx].second.c_str(), static_cast<UINT32>(cmdFiltered_[idx].second.size()), textFormat_.Get(), D2D1::RectF(r.left + 8, r.top, r.right - 8, r.bottom), brush.Get());
                }
                if (visibleRows > maxRows) {
                    brush->SetColor(ToD2DColor(theme.textSecondary));
                    D2D1_RECT_F scrollBar = D2D1::RectF(cpBg.rect.right - 4, cpTop + 36, cpBg.rect.right - 2, cpTop + 36 + rowsToDraw * rowH);
                    renderTarget_->FillRectangle(scrollBar, brush.Get());
                }
            }

            // Toast or Download progress above bottom bar
            if ((!toastText_.empty() || !dlFilename_.empty()) && textFormat_) {
                float toastTop = clientH - 82.0f;
                D2D1_ROUNDED_RECT toastRect = D2D1::RoundedRect(
                    D2D1::RectF(static_cast<float>(kSidebarPadding), toastTop, static_cast<float>(sidebarWidth_ - kSidebarPadding), clientH - 50.0f),
                    6.0f, 6.0f
                );
                brush->SetColor(ToD2DColor(theme.surfaceBg));
                renderTarget_->FillRoundedRectangle(toastRect, brush.Get());

                std::wstring msgText = !toastText_.empty() ? toastText_ : dlFilename_;
                if (toastText_.empty()) {
                    if (!dlActive_) msgText = L"Download Complete: " + dlFilename_;
                    else if (dlTotal_ > 0) {
                        int pct = static_cast<int>((dlReceived_ * 100) / dlTotal_);
                        float w = (toastRect.rect.right - toastRect.rect.left) * (pct / 100.0f);
                        D2D1_ROUNDED_RECT progRect = D2D1::RoundedRect(
                            D2D1::RectF(toastRect.rect.left, toastRect.rect.top, toastRect.rect.left + w, toastRect.rect.bottom),
                            6.0f, 6.0f
                        );
                        brush->SetColor(ToD2DColor(theme.accent, 0.28f));
                        renderTarget_->FillRoundedRectangle(progRect, brush.Get());
                        msgText += L" (" + std::to_wstring(pct) + L"%)";
                    }
                }
                brush->SetColor(ToD2DColor(theme.textPrimary));
                D2D1_RECT_F tr = D2D1::RectF(toastRect.rect.left + 10.0f, toastRect.rect.top, toastRect.rect.right - 10.0f, toastRect.rect.bottom);
                renderTarget_->DrawText(msgText.c_str(), static_cast<UINT32>(msgText.size()), textFormat_.Get(), tr, brush.Get());
            }

            // Bottom-left bar: Bookmark vector ribbon (idx 0) + Settings gear (idx 1) + Profile Switcher (idx 2)
            float bottomY = clientH - 42.0f;
            for (int b = 0; b < 2; ++b) {
                float bx = static_cast<float>(kSidebarPadding + b * 38);
                D2D1_RECT_F bRect = D2D1::RectF(bx, bottomY, bx + 32.0f, bottomY + 32.0f);
                D2D1_ROUNDED_RECT rRect = D2D1::RoundedRect(bRect, 6.0f, 6.0f);
                float ba = bottomBtnAnim_[b].value;
                if (b == 0 && bookmarksPanelOpen_) {
                    brush->SetColor(ToD2DColor(theme.activeTabBg));
                    renderTarget_->FillRoundedRectangle(rRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.border));
                    renderTarget_->DrawRoundedRectangle(rRect, brush.Get(), 1.0f);
                } else if (ba > 0.01f) {
                    brush->SetColor(ToD2DColor(theme.hoverTabBg, ba));
                    renderTarget_->FillRoundedRectangle(rRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.border, ba));
                    renderTarget_->DrawRoundedRectangle(rRect, brush.Get(), 1.0f);
                }
                if (b == 0) {
                    bool isBookmarked = !tabs_.empty() && Storage::IsBookmarked(tabs_[activeTabIndex_]->Url());
                    DrawBookmarkRibbon(
                        brush.Get(), bx + 16.0f, bottomY + 16.0f,
                        isBookmarked,
                        ToD2DColor(isBookmarked ? theme.accent : theme.textSecondary)
                    );
                } else if (fluentIconFormat_ || iconFormat_) {
                    auto* fmt = fluentIconFormat_ ? fluentIconFormat_.Get() : iconFormat_.Get();
                    brush->SetColor(ToD2DColor(theme.textSecondary));
                    renderTarget_->DrawText(L"\uE713", 1, fmt, bRect, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
            {
                float px = static_cast<float>(sidebarWidth_ - kSidebarPadding - 32);
                D2D1_RECT_F pRect = D2D1::RectF(px, bottomY, px + 32.0f, bottomY + 32.0f);
                D2D1_ROUNDED_RECT prRect = D2D1::RoundedRect(pRect, 16.0f, 16.0f);
                float pa = bottomBtnAnim_[2].value;
                if (pa > 0.01f) {
                    brush->SetColor(ToD2DColor(theme.hoverTabBg, pa));
                    renderTarget_->FillRoundedRectangle(prRect, brush.Get());
                    brush->SetColor(ToD2DColor(theme.border, pa));
                    renderTarget_->DrawRoundedRectangle(prRect, brush.Get(), 1.0f);
                }
                if (fluentIconFormat_ || iconFormat_) {
                    auto* fmt = fluentIconFormat_ ? fluentIconFormat_.Get() : iconFormat_.Get();
                    brush->SetColor(ToD2DColor(theme.textSecondary));
                    renderTarget_->DrawText(L"\uE77B", 1, fmt, pRect, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
            }
        }

        if (splitViewActive_) {
            RECT dr = GetSplitDividerRect();
            float dl = static_cast<float>(PxToDip(dr.left));
            float dt = static_cast<float>(PxToDip(dr.top));
            float drt = static_cast<float>(PxToDip(dr.right));
            float db = static_cast<float>(PxToDip(dr.bottom));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> divBrush;
            renderTarget_->CreateSolidColorBrush(ToD2DColor(theme.sidebarBg), divBrush.GetAddressOf());
            if (divBrush) {
                renderTarget_->FillRectangle(D2D1::RectF(dl, dt, drt, db), divBrush.Get());
                divBrush->SetColor(ToD2DColor((isDraggingSplitDivider_ || hoveredSplitDivider_) ? theme.accent : theme.border));
                float midX = (dl + drt) * 0.5f;
                float midY = (dt + db) * 0.5f;
                renderTarget_->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(midX - 1.5f, midY - 22.0f, midX + 1.5f, midY + 22.0f), 1.5f, 1.5f),
                    divBrush.Get()
                );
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
    int tabTop = GetTabListTopLayout();
    if (y < tabTop) return -1;

    size_t pinnedCount = 0;
    for (const auto& t : tabs_) if (t->IsPinned()) ++pinnedCount;
    if (pinnedCount > 0 && y < tabTop + 40) {
        int pIdx = (x - kSidebarPadding) / 44;
        if (pIdx >= 0 && static_cast<size_t>(pIdx) < pinnedCount) return pIdx;
        return -1;
    }

    int regularTop = tabTop + (pinnedCount > 0 ? 52 : 0);
    RECT wrc;
    GetClientRect(hwnd_, &wrc);
    if (y < regularTop || y >= PxToDip(wrc.bottom) - 50) return -1;
    int curY = regularTop - tabScrollOffset_;
    std::wstring lastGrp;
    for (size_t i = pinnedCount; i < tabs_.size(); ++i) {
        const auto& grp = tabs_[i]->GroupName();
        if (!grp.empty() && grp != lastGrp) {
            curY += 26;
            lastGrp = grp;
        }
        if (!grp.empty()) {
            auto it = collapsedGroups_.find(grp);
            if (it != collapsedGroups_.end() && it->second) continue;
        }
        if (y >= curY && y <= curY + kTabHeight) return static_cast<int>(i);
        curY += kTabHeight + kTabGap;
    }
    return -1;
}

bool BrowserWindow::IsCloseButtonAt(int x, int, size_t) const {
    return x >= (sidebarWidth_ - kSidebarPadding - 24);
}

void BrowserWindow::OnLButtonDown(int pxX, int pxY) {
    int x = PxToDip(pxX);
    int y = PxToDip(pxY);
    if (sidebarVisible_ && std::abs(x - sidebarWidth_) <= 5) {
        isResizingSidebar_ = true;
        SetCapture(hwnd_);
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return;
    }
    if (splitViewActive_) {
        RECT dr = GetSplitDividerRect();
        if (pxX >= dr.left - DipToPx(3) && pxX <= dr.right + DipToPx(3)) {
            isDraggingSplitDivider_ = true;
            SetCapture(hwnd_);
            SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
            return;
        }
    }
    if (sidebarVisible_ && Settings::IsWorkspacesEnabled() && y >= GetWorkspaceTop() && y <= GetWorkspaceTop() + 24 && x >= kSidebarPadding && x <= sidebarWidth_ - kSidebarPadding) {
        ShowWorkspaceMenu();
        return;
    }
    if (sidebarVisible_) {
        for (const auto& h : groupHeaderHits_) {
            if (x >= h.rect.left && x <= h.rect.right && y >= h.rect.top && y <= h.rect.bottom) {
                if (groupAnimProgress_.find(h.name) == groupAnimProgress_.end()) {
                    groupAnimProgress_[h.name] = collapsedGroups_[h.name] ? 0.0f : 1.0f;
                }
                collapsedGroups_[h.name] = !collapsedGroups_[h.name];
                SetTimer(hwnd_, kGroupAnimTimerId, 16, nullptr);
                InvalidateRect(hwnd_, nullptr, FALSE);
                return;
            }
        }
    }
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

    // Bottom-left bar: Bookmark popup toggle (0) & Settings (1)
    RECT rc;
    GetClientRect(hwnd_, &rc);
    int bottomY = PxToDip(rc.bottom) - 42;
    if (sidebarVisible_ && y >= bottomY && y <= bottomY + 32) {
        int px = sidebarWidth_ - kSidebarPadding - 32;
        if (x >= px && x <= px + 32) {
            bookmarkPopup_.Close();
            ShowProfileMenu();
            return;
        }
        for (int b = 0; b < 2; ++b) {
            int bx = kSidebarPadding + b * 38;
            if (x >= bx && x <= bx + 32) {
                if (b == 0) {
                    ToggleBookmarkPopup();
                } else {
                    bookmarkPopup_.Close();
                    CreateTab(L"search://settings", true);
                }
                return;
            }
        }
    }

    // Click on completed Download toast to open the file
    if (!dlActive_ && !dlFilePath_.empty() && sidebarVisible_ &&
        y >= PxToDip(rc.bottom) - 82 && y <= PxToDip(rc.bottom) - 50 &&
        x >= kSidebarPadding && x <= sidebarWidth_ - kSidebarPadding) {
        ShellExecuteW(hwnd_, L"open", dlFilePath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }

    int idx = TabIndexAt(x, y);
    if (idx >= 0) {
        if ((tabs_[idx]->IsPlayingAudio() || tabs_[idx]->IsMuted()) &&
            x >= sidebarWidth_ - kSidebarPadding - 46 && x < sidebarWidth_ - kSidebarPadding - 26) {
            tabs_[idx]->ToggleMute();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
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
    if (isResizingSidebar_) {
        isResizingSidebar_ = false;
        ReleaseCapture();
        return;
    }
    if (isDraggingSplitDivider_) {
        isDraggingSplitDivider_ = false;
        ReleaseCapture();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (pressedNavBtn_ >= 0) {
        pressedNavBtn_ = -1;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    if (draggingTabIndex_ >= 0) {
        ReleaseCapture();
        if (isDragging_ && !dragHoverGroup_.empty() && static_cast<size_t>(draggingTabIndex_) < tabs_.size()) {
            COLORREF col = RGB(96, 165, 250);
            for (const auto& gb : groupBounds_) {
                if (gb.name == dragHoverGroup_) { col = gb.color; break; }
            }
            tabs_[draggingTabIndex_]->SetGroup(dragHoverGroup_, col);
        } else if (isDragging_ && static_cast<size_t>(draggingTabIndex_) < tabs_.size()) {
            tabs_[draggingTabIndex_]->SetGroup(L"", RGB(96, 165, 250));
        }
        dragHoverGroup_.clear();
        draggingTabIndex_ = -1;
        isDragging_ = false;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void BrowserWindow::OnMButtonDown(int pxX, int pxY) {
    int x = PxToDip(pxX);
    int y = PxToDip(pxY);
    if (bookmarksPanelOpen_) return;

    int idx = TabIndexAt(x, y);
    if (idx >= 0) {
        CloseTab(static_cast<size_t>(idx));
    }
}

void BrowserWindow::OnLButtonDblClk(int pxX, int pxY) {
    int x = PxToDip(pxX);
    int y = PxToDip(pxY);
    int idx = TabIndexAt(x, y);
    if (idx >= 0 && tabRenameBox_) {
        renamingTabId_ = tabs_[idx]->Id();
        SetWindowTextW(tabRenameBox_, tabs_[idx]->Title().c_str());
        // Simplified position calculation
        int tabY = GetTabListTop() + idx * (kTabHeight + kTabGap);
        MoveWindow(tabRenameBox_, DipToPx(kSidebarPadding + 12), DipToPx(tabY + 4), DipToPx(sidebarWidth_ - 2 * kSidebarPadding - 24), DipToPx(26), TRUE);
        ShowWindow(tabRenameBox_, SW_SHOW);
        SetFocus(tabRenameBox_);
        SendMessageW(tabRenameBox_, EM_SETSEL, 0, -1);
    }
}

void BrowserWindow::OnMouseMove(int pxX, int pxY) {
    if (!trackingMouseLeave_) {
        TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd_, 0};
        if (TrackMouseEvent(&tme)) trackingMouseLeave_ = true;
    }
    int x = PxToDip(pxX);
    int y = PxToDip(pxY);
    if (isResizingSidebar_) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        sidebarWidth_ = std::clamp(x, 180, 420);
        OnSize();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (isDraggingSplitDivider_ && splitViewActive_) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        RECT content = GetWebViewBounds();
        int divPx = DipToPx(kSplitDividerWidth);
        int availW = std::max(1L, (content.right - content.left) - divPx);
        float ratio = static_cast<float>(pxX - content.left - divPx / 2) / static_cast<float>(availW);
        splitRatio_ = std::clamp(ratio, 0.2f, 0.8f);
        UpdateWebViewBounds();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (sidebarVisible_ && std::abs(x - sidebarWidth_) <= 5) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
    }
    if (splitViewActive_) {
        RECT dr = GetSplitDividerRect();
        bool hovDiv = (pxX >= dr.left - DipToPx(3) && pxX <= dr.right + DipToPx(3));
        if (hovDiv) SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        if (hovDiv != hoveredSplitDivider_) {
            hoveredSplitDivider_ = hovDiv;
            InvalidateRect(hwnd_, &dr, FALSE);
        }
    }
    if (draggingTabIndex_ >= 0) {
        dragCurrentY_ = y;
        if (!isDragging_ && std::abs(y - dragStartY_) > 6) {
            isDragging_ = true;
        }
        if (isDragging_ && !tabs_.empty()) {
            int target = (y - GetTabListTop()) / (kTabHeight + kTabGap);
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
            }
            dragHoverGroup_.clear();
            for (const auto& gb : groupBounds_) {
                if (dragCurrentY_ >= gb.top && dragCurrentY_ <= gb.bottom) {
                    dragHoverGroup_ = gb.name;
                    break;
                }
            }
            RECT tabArea = {0, GetTabListTop(), sidebarWidth_, GetTabListTop() + static_cast<int>(tabs_.size()) * (kTabHeight + kTabGap) + kTabHeight + 60};
            InvalidateRect(hwnd_, &tabArea, FALSE);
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
    int bottomY = PxToDip(rc.bottom) - 42;
    int bottomBtn = -1;
    if (sidebarVisible_ && y >= bottomY && y <= bottomY + 32) {
        int px = sidebarWidth_ - kSidebarPadding - 32;
        if (x >= px && x <= px + 32) {
            bottomBtn = 2;
        } else {
            for (int b = 0; b < 2; ++b) {
                int bx = kSidebarPadding + b * 38;
                if (x >= bx && x <= bx + 32) {
                    bottomBtn = b;
                    break;
                }
            }
        }
    }
    if (bottomBtn != hoveredBottomBtn_) {
        hoveredBottomBtn_ = bottomBtn;
        SetTimer(hwnd_, kHoverTimerId, 16, nullptr);
    }

    int popItem = -1;
    if (bookmarksPanelOpen_) {
        D2D1_RECT_F pop = GetBookmarkPopupRect(rc);
        if (x >= pop.left && x <= pop.right && y >= pop.top && y <= pop.bottom) {
            const auto& list = Storage::GetBookmarks();
            size_t count = std::min<size_t>(list.size(), 6);
            float curY = pop.top + 8.0f;
            if (count > 0) {
                for (size_t i = 0; i < count; ++i) {
                    if (y >= curY && y < curY + 30.0f) { popItem = static_cast<int>(i); break; }
                    curY += 30.0f;
                }
                curY += 8.0f;
            } else {
                curY += 36.0f;
            }
            curY += 6.0f;
            if (popItem == -1) {
                if (y >= curY && y < curY + 34.0f) popItem = 100;
                else if (y >= curY + 34.0f && y < curY + 68.0f) popItem = 101;
            }
        }
        if (popItem != hoveredPopupItem_) {
            hoveredPopupItem_ = popItem;
            RECT pr = {
                DipToPx(static_cast<int>(pop.left)),
                DipToPx(static_cast<int>(pop.top)),
                DipToPx(static_cast<int>(pop.right)),
                DipToPx(static_cast<int>(pop.bottom))
            };
            InvalidateRect(hwnd_, &pr, FALSE);
        }
        return;
    }

    int idx = TabIndexAt(x, y);

    if (navBtn != hoveredNavBtn_) {
        hoveredNavBtn_ = navBtn;
        SetTimer(hwnd_, kHoverTimerId, 16, nullptr);
    }
    if (idx != hoveredTabIndex_) {
        hoveredTabIndex_ = idx;
        SetTimer(hwnd_, kHoverTimerId, 16, nullptr);
    }
}

void BrowserWindow::OnCommand(WORD) {}

void BrowserWindow::SaveSession(bool cleanExit) {
    Session::State state;
    state.activeIndex = activeTabIndex_;
    state.cleanExit = cleanExit;
    for (const auto& tab : tabs_) {
        state.tabs.push_back({tab->Url(), tab->Title(), tab->IsPinned(), Storage::IsReadLater(tab->Url()), tab->ScrollY(), tab->GroupName(), tab->GroupColor()});
    }
    Session::Save(state);
}

void BrowserWindow::ToggleBookmarkPopup() {
    if (bookmarkPopup_.IsOpen()) {
        bookmarkPopup_.Close();
    } else {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        int bottomY = PxToDip(rc.bottom) - 42;
        POINT anchor = {DipToPx(kSidebarPadding), DipToPx(bottomY - 6)};
        ClientToScreen(hwnd_, &anchor);
        std::wstring curUrl = tabs_.empty() ? L"" : tabs_[activeTabIndex_]->Url();
        bookmarksPanelOpen_ = true;
        bookmarkPopup_.Show(
            hwnd_, anchor.x, anchor.y, curUrl,
            [this](const std::wstring& u) {
                if (!tabs_.empty()) tabs_[activeTabIndex_]->Navigate(u);
            },
            [this]() {
                if (!tabs_.empty()) {
                    const auto& u = tabs_[activeTabIndex_]->Url();
                    if (Storage::IsBookmarkableUrl(u)) {
                        Storage::ToggleBookmark(u, tabs_[activeTabIndex_]->Title());
                        toastText_ = Storage::IsBookmarked(u) ? L"Bookmark Added" : L"Bookmark Removed";
                        SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                }
            },
            [this]() { CreateTab(L"search://bookmarks", true); },
            [this]() {
                bookmarksPanelOpen_ = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        );
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void BrowserWindow::ToggleFindOverlay() {
    if (findOverlay_.IsVisible()) {
        findOverlay_.Hide();
        return;
    }
    float scale = GetDpiForWindow(hwnd_) / 96.0f;
    if (scale <= 0.0f) scale = 1.0f;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    POINT pt = { rc.right - static_cast<int>(360 * scale), static_cast<int>(52 * scale) };
    ClientToScreen(hwnd_, &pt);
    findOverlay_.Show(
        hwnd_, pt.x, pt.y, scale,
        [this](const std::wstring& query, bool forward) {
            if (activeTabIndex_ < tabs_.size()) {
                tabs_[activeTabIndex_]->FindWithCount(query, forward, [this](int cur, int tot) {
                    findOverlay_.SetMatchCount(cur, tot);
                });
            }
        },
        [this]() {
            if (activeTabIndex_ < tabs_.size()) {
                tabs_[activeTabIndex_]->StopFind();
                tabs_[activeTabIndex_]->FocusWebView();
            }
        }
    );
}

bool BrowserWindow::HandleAccelerator(MSG* msg) {
    if (msg->message != WM_KEYDOWN && msg->message != WM_SYSKEYDOWN) return false;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    return HandleShortcut(static_cast<UINT>(msg->wParam), ctrl, alt);
}

bool BrowserWindow::HandleShortcut(UINT vk, bool ctrl, bool alt) {
    if (cmdPaletteOpen_) {
        if (vk == VK_ESCAPE) {
            cmdPaletteOpen_ = false;
            ShowWindow(cmdBox_, SW_HIDE);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        if (vk == VK_DOWN && !cmdFiltered_.empty()) {
            cmdSelectedIndex_ = std::min(cmdSelectedIndex_ + 1, static_cast<int>(cmdFiltered_.size()) - 1);
            UpdateCommandPalette();
            const int maxRows = 12;
            if (cmdSelectedIndex_ >= cmdScrollOffset_ + maxRows) cmdScrollOffset_ = cmdSelectedIndex_ - maxRows + 1;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        if (vk == VK_UP && !cmdFiltered_.empty()) {
            cmdSelectedIndex_ = std::max(cmdSelectedIndex_ - 1, 0);
            UpdateCommandPalette();
            if (cmdSelectedIndex_ < cmdScrollOffset_) cmdScrollOffset_ = cmdSelectedIndex_;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
        if (vk == VK_RETURN && cmdSelectedIndex_ >= 0 && static_cast<size_t>(cmdSelectedIndex_) < cmdFiltered_.size()) {
            ExecuteCommand(cmdFiltered_[cmdSelectedIndex_].first);
            return true;
        }
    }
    if (vk == VK_ESCAPE) {
        if (findOverlay_.IsVisible()) {
            findOverlay_.Hide();
            return true;
        }
        if (bookmarksPanelOpen_) {
            bookmarksPanelOpen_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return true;
        }
    }
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (ctrl && !alt && vk == 'K') {
        cmdPaletteOpen_ = true;
        SetWindowTextW(cmdBox_, L"");
        UpdateCommandPalette();
        cmdSelectedIndex_ = 0;
        cmdScrollOffset_ = 0;
        ShowWindow(cmdBox_, SW_SHOW);
        SetFocus(cmdBox_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (ctrl && shift && !alt && vk == 'R') {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ToggleReaderMode();
        return true;
    }
    if (ctrl && shift && !alt && vk == 'S') {
        if (!tabs_.empty()) {
            const auto& url = tabs_[activeTabIndex_]->Url();
            if (Storage::IsReadLater(url)) {
                Storage::RemoveReadLater(url);
                toastText_ = L"Removed from Read Later";
            } else {
                Storage::AddReadLater(url, tabs_[activeTabIndex_]->Title());
                toastText_ = L"Saved to Read Later";
            }
            SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return true;
    }
    if (ctrl && !alt && vk == VK_TAB) {
        if (!tabs_.empty()) {
            size_t next = shift
                ? ((activeTabIndex_ == 0) ? (tabs_.size() - 1) : (activeTabIndex_ - 1))
                : ((activeTabIndex_ + 1) % tabs_.size());
            SwitchToTab(next);
        }
        return true;
    }
    if (ctrl && shift && !alt && vk == 'T') {
        if (!closedTabs_.empty()) {
            std::wstring url = std::move(closedTabs_.back());
            closedTabs_.pop_back();
            Session::SaveClosedTabs(closedTabs_);
            CreateTab(url, true);
        }
        return true;
    }
    if (Settings::MatchesShortcut(L"focus_omnibox", vk, ctrl, shift, alt)) {
        FocusOmnibox();
        return true;
    }
    if (Settings::MatchesShortcut(L"new_tab", vk, ctrl, shift, alt)) {
        CreateTab(L"about:blank", true);
        FocusOmnibox();
        return true;
    }
    if (Settings::MatchesShortcut(L"close_tab", vk, ctrl, shift, alt)) {
        CloseTab(activeTabIndex_);
        return true;
    }
    if (Settings::MatchesShortcut(L"reload", vk, ctrl, shift, alt)) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->Reload();
        return true;
    }
    if (Settings::MatchesShortcut(L"toggle_sidebar", vk, ctrl, shift, alt)) {
        ToggleSidebar();
        return true;
    }
    if (Settings::MatchesShortcut(L"cmd_palette", vk, ctrl, shift, alt)) {
        cmdPaletteOpen_ = !cmdPaletteOpen_;
        ShowWindow(cmdBox_, cmdPaletteOpen_ ? SW_SHOW : SW_HIDE);
        if (cmdPaletteOpen_) {
            SetWindowTextW(cmdBox_, L"");
            UpdateCommandPalette();
            SetFocus(cmdBox_);
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
        return true;
    }
    if (Settings::MatchesShortcut(L"find", vk, ctrl, shift, alt)) {
        ToggleFindOverlay();
        return true;
    }
    if (Settings::MatchesShortcut(L"toggle_mute", vk, ctrl, shift, alt)) {
        if (!tabs_.empty()) tabs_[activeTabIndex_]->ToggleMute();
        return true;
    }
    if (Settings::MatchesShortcut(L"bookmark", vk, ctrl, shift, alt)) {
        if (!tabs_.empty()) {
            const auto& url = tabs_[activeTabIndex_]->Url();
            if (Storage::IsBookmarkableUrl(url)) {
                Storage::ToggleBookmark(url, tabs_[activeTabIndex_]->Title());
                toastText_ = Storage::IsBookmarked(url) ? L"Bookmark Added" : L"Bookmark Removed";
                SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        }
        return true;
    }
    if (Settings::MatchesShortcut(L"history", vk, ctrl, shift, alt)) {
        CreateTab(L"search://history", true);
        return true;
    }
    if (Settings::MatchesShortcut(L"settings", vk, ctrl, shift, alt)) {
        CreateTab(L"search://settings", true);
        return true;
    }
    if (Settings::MatchesShortcut(L"toggle_bookmarks", vk, ctrl, shift, alt)) {
        ToggleBookmarkPopup();
        return true;
    }
    if (ctrl && !alt) {
        switch (vk) {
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

void BrowserWindow::OnRButtonUp(int pxX, int pxY) {
    int x = PxToDip(pxX);
    int y = PxToDip(pxY);

    if (sidebarVisible_ && Settings::IsWorkspacesEnabled() && y >= GetWorkspaceTop() && y <= GetWorkspaceTop() + 24 && x >= kSidebarPadding && x <= sidebarWidth_ - kSidebarPadding) {
        ShowWorkspaceMenu();
        return;
    }
    if (sidebarVisible_) {
        for (const auto& h : groupHeaderHits_) {
            if (x >= h.rect.left && x <= h.rect.right && y >= h.rect.top && y <= h.rect.bottom) {
                POINT gpt = {pxX, pxY};
                ClientToScreen(hwnd_, &gpt);
                float scale = GetDpiForWindow(hwnd_) / 96.0f;
                static const std::vector<COLORREF> kGroupPalette = {
                    RGB(248, 113, 113), // Red
                    RGB(251, 146, 60),  // Orange
                    RGB(251, 191, 36),  // Yellow
                    RGB(52, 211, 153),  // Green
                    RGB(96, 165, 250),  // Blue
                    RGB(167, 139, 250), // Purple
                    RGB(156, 163, 175)  // Grey
                };
                std::vector<ContextMenuItem> gitems = {
                    {1, L"Rename Group", false, false, {}, 0},
                    {0, L"", false, true, {}, 0},
                    {2, L"", false, false, kGroupPalette, h.color}
                };
                contextMenu_.Show(hwnd_, gpt.x, gpt.y, scale, Design::IsSystemDarkMode(), std::move(gitems),
                    [this, h](int gcmd) {
                        if (gcmd == 1 && groupRenameBox_) {
                            renamingGroupOld_ = h.name;
                            SetWindowTextW(groupRenameBox_, h.name.c_str());
                            MoveWindow(groupRenameBox_, DipToPx(h.rect.left + 24), DipToPx(h.rect.top + 3), DipToPx(h.rect.right - h.rect.left - 32), DipToPx(18), TRUE);
                            ShowWindow(groupRenameBox_, SW_SHOW);
                            SetFocus(groupRenameBox_);
                            SendMessageW(groupRenameBox_, EM_SETSEL, 0, -1);
                            InvalidateRect(hwnd_, nullptr, FALSE);
                        }
                    },
                    [this, h](COLORREF col) {
                        for (auto& t : tabs_) {
                            if (t->GroupName() == h.name) t->SetGroup(h.name, col);
                        }
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                );
                return;
            }
        }
    }

    int idx = TabIndexAt(x, y);
    if (idx < 0) return;

    std::vector<ContextMenuItem> items;
    items.push_back({1, L"Reload", false, false});
    items.push_back({2, L"Duplicate", false, false});
    items.push_back({8, Storage::IsBookmarked(tabs_[idx]->Url()) ? L"Remove Bookmark" : L"Bookmark Tab", false, false});
    bool inSplit = splitViewActive_ && (tabs_[idx]->Id() == splitLeftId_ || tabs_[idx]->Id() == splitRightId_);
    items.push_back({7, inSplit ? L"Close Split View" : L"Open in Split View", false, false});
    items.push_back({4, tabs_[idx]->IsPinned() ? L"Unpin Tab" : L"Pin Tab", false, false});
    items.push_back({9, tabs_[idx]->IsMuted() ? L"Unmute Tab" : L"Mute Tab", false, false});
    items.push_back({10, Storage::IsReadLater(tabs_[idx]->Url()) ? L"Remove from Read Later" : L"Save to Read Later", false, false});
    if (tabs_[idx]->GroupName().empty()) {
        items.push_back({5, L"New Group", false, false});
    } else {
        items.push_back({6, L"Remove from Group", false, false});
    }
    items.push_back({0, L"", false, true});
    items.push_back({3, L"Close Tab", false, false});

    POINT pt = {pxX, pxY};
    ClientToScreen(hwnd_, &pt);
    float scale = GetDpiForWindow(hwnd_) / 96.0f;
    contextMenu_.Show(hwnd_, pt.x, pt.y, scale, Design::IsSystemDarkMode(), std::move(items), [this, idx, inSplit](int cmd) {
        if (static_cast<size_t>(idx) >= tabs_.size()) return;
        if (cmd == 1) {
            tabs_[idx]->Reload();
        } else if (cmd == 2) {
            CreateTab(tabs_[idx]->Url(), true);
        } else if (cmd == 3) {
            CloseTab(static_cast<size_t>(idx));
        } else if (cmd == 4) {
            bool pin = !tabs_[idx]->IsPinned();
            tabs_[idx]->SetPinned(pin);
            if (pin && idx > 0) {
                auto t = std::move(tabs_[idx]);
                tabs_.erase(tabs_.begin() + idx);
                tabs_.insert(tabs_.begin(), std::move(t));
                if (activeTabIndex_ == static_cast<size_t>(idx)) activeTabIndex_ = 0;
                else if (activeTabIndex_ < static_cast<size_t>(idx)) ++activeTabIndex_;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (cmd == 5) {
            static const COLORREF kPalette[] = {
                RGB(96, 165, 250), RGB(167, 139, 250), RGB(52, 211, 153), RGB(251, 191, 36), RGB(244, 114, 182)
            };
            COLORREF col = kPalette[(nextGroupId_ - 1) % 5];
            std::wstring gName = L"Group " + std::to_wstring(nextGroupId_++);
            tabs_[idx]->SetGroup(gName, col);
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (cmd == 6) {
            std::wstring oldGrp = tabs_[idx]->GroupName();
            tabs_[idx]->SetGroup(L"", RGB(96, 165, 250));
            if (!oldGrp.empty()) {
                size_t lastInGrp = static_cast<size_t>(idx);
                for (size_t k = static_cast<size_t>(idx) + 1; k < tabs_.size(); ++k) {
                    if (tabs_[k]->GroupName() == oldGrp) lastInGrp = k;
                }
                if (lastInGrp > static_cast<size_t>(idx)) {
                    uint64_t activeId = tabs_[activeTabIndex_]->Id();
                    auto moved = std::move(tabs_[idx]);
                    tabs_.erase(tabs_.begin() + idx);
                    tabs_.insert(tabs_.begin() + lastInGrp, std::move(moved));
                    for (size_t k = 0; k < tabs_.size(); ++k) {
                        if (tabs_[k]->Id() == activeId) { activeTabIndex_ = k; break; }
                    }
                }
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (cmd == 7) {
            if (inSplit) CloseSplitView();
            else OpenSplitView(static_cast<size_t>(idx));
        } else if (cmd == 8) {
            const auto& u = tabs_[idx]->Url();
            if (Storage::IsBookmarkableUrl(u)) {
                Storage::ToggleBookmark(u, tabs_[idx]->Title());
                toastText_ = Storage::IsBookmarked(u) ? L"Bookmark Added" : L"Bookmark Removed";
                SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        } else if (cmd == 9) {
            tabs_[idx]->ToggleMute();
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (cmd == 10) {
            const auto& url = tabs_[idx]->Url();
            if (Storage::IsReadLater(url)) {
                Storage::RemoveReadLater(url);
                toastText_ = L"Removed from Read Later";
            } else {
                Storage::AddReadLater(url, tabs_[idx]->Title());
                toastText_ = L"Saved to Read Later";
            }
            SetTimer(hwnd_, kToastTimerId, 2000, nullptr);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    });
}
