#include "BookmarkPopup.h"
#include "Design.h"
#include "Storage.h"
#include <dwmapi.h>
#include <algorithm>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

namespace {
constexpr wchar_t kPopupClass[] = L"SearchBookmarkPopup";
bool g_popupRegistered = false;

D2D1_COLOR_F ToD2D(COLORREF c, float a = 1.0f) {
    return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, a);
}
} // namespace

BookmarkPopup::~BookmarkPopup() {
    Close();
}

int BookmarkPopup::DipToPx(int dip) const {
    UINT dpi = owner_ ? GetDpiForWindow(owner_) : 96;
    return MulDiv(dip, dpi ? dpi : 96, 96);
}

int BookmarkPopup::PxToDip(int px) const {
    UINT dpi = owner_ ? GetDpiForWindow(owner_) : 96;
    return MulDiv(px, 96, dpi ? dpi : 96);
}

void BookmarkPopup::Show(
    HWND owner,
    int anchorScreenX,
    int anchorScreenBottomY,
    const std::wstring& currentUrl,
    std::function<void(const std::wstring&)> onNavigate,
    std::function<void()> onToggleBookmark,
    std::function<void()> onManageBookmarks,
    std::function<void()> onClosed
) {
    Close();
    owner_ = owner;
    currentUrl_ = currentUrl;
    onNavigate_ = std::move(onNavigate);
    onToggleBookmark_ = std::move(onToggleBookmark);
    onManageBookmarks_ = std::move(onManageBookmarks);
    onClosed_ = std::move(onClosed);
    hoveredItem_ = -1;

    if (!g_popupRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = kPopupClass;
        RegisterClassExW(&wc);
        g_popupRegistered = true;
    }

    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory_.GetAddressOf());
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf()));
    if (dwriteFactory_) {
        dwriteFactory_->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f, L"en-us", textFormat_.GetAddressOf());
        if (textFormat_) {
            textFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            textFormat_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            textFormat_->SetTrimming(&trim, nullptr);
        }
        dwriteFactory_->CreateTextFormat(L"Segoe Fluent Icons", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 15.0f, L"en-us", iconFormat_.GetAddressOf());
        if (iconFormat_) {
            iconFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            iconFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }

    const auto& list = Storage::GetBookmarks();
    size_t count = std::min<size_t>(list.size(), 6);
    int topH = (count == 0) ? 44 : static_cast<int>(16 + count * 30);
    int actionsH = 76;
    widthDip_ = 236;
    heightDip_ = topH + 1 + actionsH;

    int pxW = DipToPx(widthDip_);
    int pxH = DipToPx(heightDip_);

    hwnd_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        kPopupClass,
        L"",
        WS_POPUP | WS_VISIBLE,
        anchorScreenX,
        anchorScreenBottomY - pxH,
        pxW,
        pxH,
        owner_,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (hwnd_) {
        DWORD pref = DWMWCP_ROUND;
        DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
        SetForegroundWindow(hwnd_);
    }
}

void BookmarkPopup::Close() {
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;
        renderTarget_.Reset();
        DestroyWindow(h);
        if (onClosed_) {
            auto cb = std::move(onClosed_);
            onClosed_ = nullptr;
            cb();
        }
    }
}

LRESULT CALLBACK BookmarkPopup::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    BookmarkPopup* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<BookmarkPopup*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<BookmarkPopup*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT BookmarkPopup::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                Close();
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                Close();
                return 0;
            }
            break;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_LBUTTONDOWN:
            OnLButtonDown(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_MOUSEMOVE:
            OnMouseMove(LOWORD(lParam), HIWORD(lParam));
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

void BookmarkPopup::OnPaint() {
    PAINTSTRUCT ps;
    BeginPaint(hwnd_, &ps);
    if (!renderTarget_ && d2dFactory_) {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        d2dFactory_->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(),
            D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top)),
            renderTarget_.GetAddressOf()
        );
        if (renderTarget_) {
            UINT dpi = owner_ ? GetDpiForWindow(owner_) : 96;
            if (dpi == 0) dpi = 96;
            renderTarget_->SetDpi(static_cast<float>(dpi), static_cast<float>(dpi));
        }
    }
    if (renderTarget_) {
        const auto& theme = Design::CurrentTheme();
        renderTarget_->BeginDraw();
        renderTarget_->Clear(ToD2D(theme.surfaceBg));

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        renderTarget_->CreateSolidColorBrush(ToD2D(theme.border), brush.GetAddressOf());
        renderTarget_->DrawRectangle(D2D1::RectF(0.5f, 0.5f, static_cast<float>(widthDip_) - 0.5f, static_cast<float>(heightDip_) - 0.5f), brush.Get(), 1.0f);

        const auto& list = Storage::GetBookmarks();
        size_t count = std::min<size_t>(list.size(), 6);
        float curY = 8.0f;

        if (count == 0) {
            if (textFormat_) {
                brush->SetColor(ToD2D(theme.textSecondary, 0.75f));
                renderTarget_->DrawText(L"No bookmarks yet", 16, textFormat_.Get(), D2D1::RectF(14.0f, curY, static_cast<float>(widthDip_ - 14), curY + 28.0f), brush.Get());
            }
            curY += 36.0f;
        } else {
            for (size_t i = 0; i < count; ++i) {
                D2D1_RECT_F itemRc = D2D1::RectF(6.0f, curY, static_cast<float>(widthDip_ - 6), curY + 28.0f);
                if (hoveredItem_ == static_cast<int>(i)) {
                    brush->SetColor(ToD2D(theme.hoverTabBg));
                    renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(itemRc, 6.0f, 6.0f), brush.Get());
                }
                if (textFormat_) {
                    brush->SetColor(ToD2D(theme.textPrimary));
                    const std::wstring& label = list[i].title.empty() ? list[i].url : list[i].title;
                    renderTarget_->DrawText(label.c_str(), static_cast<UINT32>(label.size()), textFormat_.Get(), D2D1::RectF(itemRc.left + 10.0f, itemRc.top, itemRc.right - 10.0f, itemRc.bottom), brush.Get());
                }
                curY += 30.0f;
            }
            curY += 8.0f;
        }

        brush->SetColor(ToD2D(theme.border));
        renderTarget_->DrawLine(D2D1::Point2F(1.0f, curY), D2D1::Point2F(static_cast<float>(widthDip_ - 1), curY), brush.Get(), 1.0f);
        curY += 5.0f;

        bool bookmarkable = Storage::IsBookmarkableUrl(currentUrl_);
        bool already = Storage::IsBookmarked(currentUrl_);
        bool enabled = bookmarkable;

        D2D1_RECT_F act1 = D2D1::RectF(6.0f, curY, static_cast<float>(widthDip_ - 6), curY + 32.0f);
        if (enabled && hoveredItem_ == 100) {
            brush->SetColor(ToD2D(theme.hoverTabBg));
            renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(act1, 6.0f, 6.0f), brush.Get());
        }
        if (iconFormat_) {
            brush->SetColor(ToD2D(already ? RGB(239, 68, 68) : theme.textPrimary, enabled ? 0.9f : 0.35f));
            const wchar_t* glyph = already ? L"\uE74D" : L"\uE8A4";
            renderTarget_->DrawText(glyph, 1, iconFormat_.Get(), D2D1::RectF(10.0f, curY, 34.0f, curY + 32.0f), brush.Get());
        }
        if (textFormat_) {
            brush->SetColor(ToD2D(already ? RGB(239, 68, 68) : theme.textPrimary, enabled ? 0.95f : 0.35f));
            const wchar_t* lbl = already ? L"Remove Bookmark" : L"Add This Page";
            renderTarget_->DrawText(lbl, static_cast<UINT32>(wcslen(lbl)), textFormat_.Get(), D2D1::RectF(38.0f, curY, static_cast<float>(widthDip_ - 12), curY + 32.0f), brush.Get());
        }
        curY += 34.0f;

        D2D1_RECT_F act2 = D2D1::RectF(6.0f, curY, static_cast<float>(widthDip_ - 6), curY + 32.0f);
        if (hoveredItem_ == 101) {
            brush->SetColor(ToD2D(theme.hoverTabBg));
            renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(act2, 6.0f, 6.0f), brush.Get());
        }
        if (textFormat_) {
            brush->SetColor(ToD2D(theme.textPrimary, 0.95f));
            renderTarget_->DrawText(L"Manage Bookmarks...", 19, textFormat_.Get(), D2D1::RectF(38.0f, curY, static_cast<float>(widthDip_ - 12), curY + 32.0f), brush.Get());
        }

        if (renderTarget_->EndDraw() == D2DERR_RECREATE_TARGET) renderTarget_.Reset();
    }
    EndPaint(hwnd_, &ps);
}

void BookmarkPopup::OnLButtonDown(int, int pxY) {
    int y = PxToDip(pxY);
    const auto& list = Storage::GetBookmarks();
    size_t count = std::min<size_t>(list.size(), 6);
    float curY = 8.0f;
    if (count > 0) {
        for (size_t i = 0; i < count; ++i) {
            if (y >= curY && y < curY + 30.0f) {
                std::wstring url = list[i].url;
                auto cb = onNavigate_;
                Close();
                if (cb) cb(url);
                return;
            }
            curY += 30.0f;
        }
        curY += 8.0f;
    } else {
        curY += 36.0f;
    }
    curY += 6.0f;

    if (y >= curY && y < curY + 34.0f) {
        if (Storage::IsBookmarkableUrl(currentUrl_)) {
            auto cb = onToggleBookmark_;
            Close();
            if (cb) cb();
        }
        return;
    }
    curY += 34.0f;

    if (y >= curY && y < curY + 34.0f) {
        auto cb = onManageBookmarks_;
        Close();
        if (cb) cb();
    }
}

void BookmarkPopup::OnMouseMove(int, int pxY) {
    int y = PxToDip(pxY);
    const auto& list = Storage::GetBookmarks();
    size_t count = std::min<size_t>(list.size(), 6);
    float curY = 8.0f;
    int item = -1;
    if (count > 0) {
        for (size_t i = 0; i < count; ++i) {
            if (y >= curY && y < curY + 30.0f) { item = static_cast<int>(i); break; }
            curY += 30.0f;
        }
        curY += 8.0f;
    } else {
        curY += 36.0f;
    }
    curY += 6.0f;
    if (item == -1) {
        if (y >= curY && y < curY + 34.0f) item = 100;
        else if (y >= curY + 34.0f && y < curY + 68.0f) item = 101;
    }
    if (item != hoveredItem_) {
        hoveredItem_ = item;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}
