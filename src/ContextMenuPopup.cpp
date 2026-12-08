#include "ContextMenuPopup.h"
#include <windowsx.h>

namespace {
const wchar_t* kCtxMenuClass = L"WinterContextMenuClass";
constexpr int kMenuWidth = 204;
constexpr int kItemH = 30;
constexpr int kSepH = 9;
constexpr int kPadY = 6;
}

ContextMenuPopup::~ContextMenuPopup() {
    Close();
}

void ContextMenuPopup::Show(HWND parent, int screenX, int screenY, float dpiScale, bool dark,
                            std::vector<ContextMenuItem> items,
                            std::function<void(int id)> onSelect,
                            std::function<void(COLORREF col)> onSelectColor,
                            std::function<void(int id)> onDelete,
                            std::function<void(int id, int sx, int sy)> onRightClick) {
    Close();
    parent_ = parent;
    dpiScale_ = dpiScale > 0.0f ? dpiScale : 1.0f;
    dark_ = dark;
    items_ = std::move(items);
    onSelect_ = std::move(onSelect);
    onSelectColor_ = std::move(onSelectColor);
    onDelete_ = std::move(onDelete);
    onRightClick_ = std::move(onRightClick);
    hoveredIndex_ = -1;

    int totalH = kPadY * 2;
    for (const auto& it : items_) totalH += it.separator ? kSepH : kItemH;

    int w = static_cast<int>(kMenuWidth * dpiScale_);
    int h = static_cast<int>(totalH * dpiScale_);

    HMONITOR mon = MonitorFromPoint({screenX, screenY}, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    if (GetMonitorInfoW(mon, &mi)) {
        if (screenX + w > mi.rcWork.right) screenX = mi.rcWork.right - w - 4;
        if (screenY + h > mi.rcWork.bottom) screenY = screenY - h;
        if (screenX < mi.rcWork.left) screenX = mi.rcWork.left + 4;
        if (screenY < mi.rcWork.top) screenY = mi.rcWork.top + 4;
    }

    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kCtxMenuClass;
        RegisterClassExW(&wc);
        reg = true;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kCtxMenuClass, L"",
        WS_POPUP,
        screenX, screenY, w, h,
        parent_, nullptr, GetModuleHandleW(nullptr), this
    );
    int r = static_cast<int>(16 * dpiScale_);
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, r, r);
    SetWindowRgn(hwnd_, rgn, TRUE);

    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void ContextMenuPopup::Close() {
    if (hwnd_) {
        lastCloseTick_ = GetTickCount();
        HWND h = hwnd_;
        hwnd_ = nullptr;
        renderTarget_.Reset();
        DestroyWindow(h);
        if (onClose_) {
            auto cb = std::move(onClose_);
            cb();
        }
    }
}

int ContextMenuPopup::ItemAtY(int py) const {
    float dipY = py / dpiScale_;
    float cur = static_cast<float>(kPadY);
    for (size_t i = 0; i < items_.size(); ++i) {
        float h = static_cast<float>(items_[i].separator ? kSepH : kItemH);
        if (!items_[i].separator && !items_[i].disabled && dipY >= cur && dipY < cur + h) {
            return static_cast<int>(i);
        }
        cur += h;
    }
    return -1;
}

LRESULT CALLBACK ContextMenuPopup::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ContextMenuPopup* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<ContextMenuPopup*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ContextMenuPopup*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT ContextMenuPopup::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_KILLFOCUS:
            if (!keepOpenOnBlur_) Close();
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                Close();
                return 0;
            }
            break;
        case WM_MOUSEMOVE: {
            int idx = ItemAtY(GET_Y_LPARAM(lParam));
            if (idx != hoveredIndex_) {
                hoveredIndex_ = idx;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            int idx = ItemAtY(GET_Y_LPARAM(lParam));
            if (idx >= 0 && static_cast<size_t>(idx) < items_.size() && onRightClick_) {
                int id = items_[idx].id;
                POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ClientToScreen(hwnd_, &pt);
                keepOpenOnBlur_ = true;
                onRightClick_(id, pt.x, pt.y);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            int px = GET_X_LPARAM(lParam);
            int py = GET_Y_LPARAM(lParam);
            int idx = ItemAtY(py);
            if (idx >= 0 && static_cast<size_t>(idx) < items_.size()) {
                if (!items_[idx].colorDots.empty()) {
                    float dipX = px / dpiScale_;
                    float startX = 14.0f;
                    for (size_t c = 0; c < items_[idx].colorDots.size(); ++c) {
                        float cx = startX + c * 20.0f + 6.0f;
                        if (dipX >= cx - 8.0f && dipX <= cx + 8.0f) {
                            COLORREF col = items_[idx].colorDots[c];
                            auto cbCol = onSelectColor_;
                            Close();
                            if (cbCol) cbCol(col);
                            return 0;
                        }
                    }
                    return 0;
                }
                int id = items_[idx].id;
                if (items_[idx].hasDelete && (px / dpiScale_) >= kMenuWidth - 30.0f) {
                    auto cbDel = onDelete_;
                    Close();
                    if (cbDel) cbDel(id);
                    return 0;
                }
                auto cb = onSelect_;
                Close();
                if (cb) cb(id);
            } else {
                Close();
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

void ContextMenuPopup::EnsureD2D() {
    if (!d2dFactory_) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory_.GetAddressOf());
    if (!dwriteFactory_) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf()));
    if (dwriteFactory_ && !textFormat_) {
        dwriteFactory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f, L"en-us", textFormat_.GetAddressOf());
        textFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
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

void ContextMenuPopup::Render() {
    EnsureD2D();
    if (!renderTarget_) return;

    RECT rc;
    GetClientRect(hwnd_, &rc);
    float w = (rc.right - rc.left) / dpiScale_;
    float h = (rc.bottom - rc.top) / dpiScale_;

    renderTarget_->BeginDraw();
    renderTarget_->Clear(D2D1::ColorF(dark_ ? 0x1A1A1A : 0xFFFFFF));

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
    renderTarget_->CreateSolidColorBrush(D2D1::ColorF(dark_ ? 0x333333 : 0xE5E5EA), brush.GetAddressOf());
    renderTarget_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, w - 0.5f, h - 0.5f), 8.0f, 8.0f), brush.Get(), 1.0f);

    float cur = static_cast<float>(kPadY);
    for (size_t i = 0; i < items_.size(); ++i) {
        const auto& it = items_[i];
        if (it.separator) {
            brush->SetColor(D2D1::ColorF(dark_ ? 0x2C2C2E : 0xE5E5EA));
            renderTarget_->DrawLine(D2D1::Point2F(10.0f, cur + kSepH * 0.5f), D2D1::Point2F(w - 10.0f, cur + kSepH * 0.5f), brush.Get(), 1.0f);
            cur += kSepH;
            continue;
        }
        if (!it.colorDots.empty()) {
            float startX = 14.0f;
            float cy = cur + kItemH * 0.5f;
            for (size_t c = 0; c < it.colorDots.size(); ++c) {
                COLORREF cr = it.colorDots[c];
                float cx = startX + c * 20.0f + 6.0f;
                D2D1_COLOR_F dc = D2D1::ColorF(GetRValue(cr) / 255.0f, GetGValue(cr) / 255.0f, GetBValue(cr) / 255.0f, 1.0f);
                brush->SetColor(dc);
                renderTarget_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 6.0f, 6.0f), brush.Get());
                if (cr == it.selectedColor) {
                    brush->SetColor(D2D1::ColorF(dark_ ? 0xFFFFFF : 0x000000));
                    renderTarget_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 7.5f, 7.5f), brush.Get(), 1.2f);
                }
            }
            cur += kItemH;
            continue;
        }
        if (static_cast<int>(i) == hoveredIndex_ && !it.disabled) {
            brush->SetColor(D2D1::ColorF(dark_ ? 0x2A2A2E : 0xE5E5EA));
            renderTarget_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(6.0f, cur + 1.0f, w - 6.0f, cur + kItemH - 1.0f), 6.0f, 6.0f), brush.Get());
        }
        if (textFormat_) {
            brush->SetColor(D2D1::ColorF(it.disabled ? 0x666666 : (dark_ ? 0xFFFFFF : 0x1D1D1F)));
            std::wstring lbl = (it.checked ? L"✓  " : L"") + it.label;
            renderTarget_->DrawText(lbl.c_str(), static_cast<UINT32>(lbl.size()), textFormat_.Get(),
                                    D2D1::RectF(14.0f, cur, w - (it.hasDelete ? 32.0f : 12.0f), cur + kItemH), brush.Get());
            if (it.hasDelete) {
                brush->SetColor(D2D1::ColorF(0x888888));
                renderTarget_->DrawText(L"🗑", 2, textFormat_.Get(),
                                        D2D1::RectF(w - 28.0f, cur, w - 8.0f, cur + kItemH), brush.Get());
            }
        }
        cur += kItemH;
    }

    HRESULT hr = renderTarget_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) renderTarget_.Reset();
}
