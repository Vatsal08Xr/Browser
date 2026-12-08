#include "FindOverlay.h"
#include <commctrl.h>
#include <windowsx.h>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace {
constexpr int kFindEditId = 2001;
constexpr UINT_PTR kDebounceTimerId = 2002;
const wchar_t* kFindOverlayClass = L"SearchFindOverlayClass";
}

FindOverlay::~FindOverlay() {
    Hide();
    if (editFont_) DeleteObject(editFont_);
    if (editBgBrush_) DeleteObject(editBgBrush_);
}

void FindOverlay::Show(HWND parent, int screenX, int screenY, float dpiScale,
                       std::function<void(const std::wstring& query, bool forward)> onFind,
                       std::function<void()> onClose) {
    parent_ = parent;
    dpiScale_ = dpiScale > 0.0f ? dpiScale : 1.0f;
    onFind_ = std::move(onFind);
    onClose_ = std::move(onClose);

    int w = static_cast<int>(width_ * dpiScale_);
    int h = static_cast<int>(height_ * dpiScale_);

    if (!hwnd_) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kFindOverlayClass;
        RegisterClassExW(&wc);

        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            kFindOverlayClass, L"",
            WS_POPUP,
            screenX, screenY, w, h,
            parent_, nullptr, GetModuleHandleW(nullptr), this
        );

        HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, h, h);
        SetWindowRgn(hwnd_, rgn, TRUE);

        int editH = static_cast<int>(22 * dpiScale_);
        int editY = (h - editH) / 2;
        int editX = static_cast<int>(18 * dpiScale_);
        int editW = static_cast<int>(160 * dpiScale_);

        edit_ = CreateWindowExW(
            0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            editX, editY, editW, editH,
            hwnd_, reinterpret_cast<HMENU>(kFindEditId), GetModuleHandleW(nullptr), nullptr
        );

        editFont_ = CreateFontW(
            -static_cast<int>(13 * dpiScale_), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
        );
        SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
        SendMessageW(edit_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Find on page"));

        SetWindowLongPtrW(edit_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        origEditProc_ = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(edit_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(EditProc))
        );
        editBgBrush_ = CreateSolidBrush(RGB(26, 26, 26));
    } else {
        SetWindowPos(hwnd_, HWND_TOPMOST, screenX, screenY, w, h, SWP_NOACTIVATE);
    }

    ShowWindow(hwnd_, SW_SHOW);
    FocusInput();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void FindOverlay::Hide() {
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        ShowWindow(hwnd_, SW_HIDE);
        if (onClose_) onClose_();
    }
}

void FindOverlay::SetMatchCount(int current, int total) {
    currentMatch_ = current;
    totalMatches_ = total;
    if (hwnd_ && IsWindowVisible(hwnd_)) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void FindOverlay::UpdatePosition(int screenX, int screenY) {
    if (hwnd_) {
        SetWindowPos(hwnd_, HWND_TOPMOST, screenX, screenY, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void FindOverlay::FocusInput() {
    if (edit_) {
        SetFocus(edit_);
        SendMessageW(edit_, EM_SETSEL, 0, -1);
    }
}

LRESULT CALLBACK FindOverlay::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    FindOverlay* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<FindOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<FindOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK FindOverlay::EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<FindOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_KEYDOWN && self) {
        if (wParam == VK_ESCAPE) {
            self->Hide();
            return 0;
        }
        if (wParam == VK_RETURN) {
            KillTimer(self->hwnd_, kDebounceTimerId);
            wchar_t buf[256] = {};
            GetWindowTextW(hwnd, buf, 256);
            self->hasQuery_ = (buf[0] != L'\0');
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (self->onFind_) self->onFind_(buf, !shift);
            return 0;
        }
    }
    return CallWindowProcW(self->origEditProc_, hwnd, msg, wParam, lParam);
}

LRESULT FindOverlay::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, RGB(240, 240, 240));
            SetBkColor(hdc, RGB(26, 26, 26));
            return reinterpret_cast<LRESULT>(editBgBrush_);
        }
        case WM_COMMAND: {
            if (LOWORD(wParam) == kFindEditId && HIWORD(wParam) == EN_CHANGE) {
                wchar_t buf[256] = {};
                GetWindowTextW(edit_, buf, 256);
                hasQuery_ = (buf[0] != L'\0');
                KillTimer(hwnd_, kDebounceTimerId);
                if (!hasQuery_) {
                    currentMatch_ = 0;
                    totalMatches_ = 0;
                    if (onFind_) onFind_(L"", true);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else {
                    SetTimer(hwnd_, kDebounceTimerId, 200, nullptr);
                }
            }
            return 0;
        }
        case WM_TIMER: {
            if (wParam == kDebounceTimerId) {
                KillTimer(hwnd_, kDebounceTimerId);
                wchar_t buf[256] = {};
                GetWindowTextW(edit_, buf, 256);
                if (buf[0] != L'\0' && onFind_) {
                    onFind_(buf, true);
                }
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lParam);
            float dipX = x / dpiScale_;
            int prev = hoveredBtn_;
            if (dipX >= 244 && dipX < 268) hoveredBtn_ = 0;
            else if (dipX >= 274 && dipX < 298) hoveredBtn_ = 1;
            else if (dipX >= 304 && dipX <= 328) hoveredBtn_ = 2;
            else hoveredBtn_ = -1;
            if (hoveredBtn_ != prev) InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam);
            float dipX = x / dpiScale_;
            wchar_t buf[256] = {};
            GetWindowTextW(edit_, buf, 256);
            if (dipX >= 244 && dipX < 268) {
                if (onFind_) onFind_(buf, false);
            } else if (dipX >= 274 && dipX < 298) {
                if (onFind_) onFind_(buf, true);
            } else if (dipX >= 304 && dipX <= 328) {
                Hide();
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd_, &ps);
            Render();
            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void FindOverlay::EnsureD2D() {
    if (!d2dFactory_) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory_.GetAddressOf());
    if (!dwriteFactory_) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf()));
    if (dwriteFactory_ && !textFormat_) {
        dwriteFactory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", textFormat_.GetAddressOf());
        textFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        textFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (dwriteFactory_ && !iconFormat_) {
        dwriteFactory_->CreateTextFormat(L"Segoe Fluent Icons", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", iconFormat_.GetAddressOf());
        iconFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        iconFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (!renderTarget_ && hwnd_ && d2dFactory_) {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
        props.dpiX = 96.0f * dpiScale_;
        props.dpiY = 96.0f * dpiScale_;
        d2dFactory_->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(hwnd_, size), renderTarget_.GetAddressOf());
    }
}

void FindOverlay::Render() {
    EnsureD2D();
    if (!renderTarget_) return;

    renderTarget_->BeginDraw();
    renderTarget_->Clear(D2D1::ColorF(0x1A1A1A));

    ComPtr<ID2D1SolidColorBrush> brush;
    renderTarget_->CreateSolidColorBrush(D2D1::ColorF(0x333333), brush.GetAddressOf());
    D2D1_ROUNDED_RECT bg = D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, width_ - 0.5f, height_ - 0.5f), 20.0f, 20.0f);
    renderTarget_->DrawRoundedRectangle(bg, brush.Get(), 1.0f);

    if (hasQuery_ && textFormat_) {
        wchar_t countBuf[32];
        swprintf_s(countBuf, L"%d/%d", currentMatch_, totalMatches_);
        brush->SetColor(D2D1::ColorF(0x888888));
        renderTarget_->DrawText(countBuf, static_cast<UINT32>(wcslen(countBuf)), textFormat_.Get(),
                                D2D1::RectF(184.0f, 0.0f, 236.0f, static_cast<float>(height_)), brush.Get());
    }

    const wchar_t* icons[3] = { L"\uE70E", L"\uE70D", L"\uE711" };
    float xs[3] = { 244.0f, 274.0f, 304.0f };
    for (int i = 0; i < 3; ++i) {
        if (hoveredBtn_ == i) {
            brush->SetColor(D2D1::ColorF(0x2A2A2A));
            renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(xs[i], 8.0f, xs[i] + 24.0f, height_ - 8.0f), 12.0f, 12.0f), brush.Get());
        }
        brush->SetColor(D2D1::ColorF(hoveredBtn_ == i ? 0xFFFFFF : 0xAAAAAA));
        if (iconFormat_) {
            renderTarget_->DrawText(icons[i], 1, iconFormat_.Get(),
                                    D2D1::RectF(xs[i], 0.0f, xs[i] + 24.0f, static_cast<float>(height_)), brush.Get());
        }
    }

    HRESULT hr = renderTarget_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) renderTarget_.Reset();
}
