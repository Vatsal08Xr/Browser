#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <functional>
#include <string>
#include <vector>

struct ContextMenuItem {
    int id = 0;
    std::wstring label;
    bool checked = false;
    bool separator = false;
    std::vector<COLORREF> colorDots;
    COLORREF selectedColor = 0;
    bool hasDelete = false;
    bool disabled = false;
};

class ContextMenuPopup {
public:
    ContextMenuPopup() = default;
    ~ContextMenuPopup();

    void Show(HWND parent, int screenX, int screenY, float dpiScale, bool dark,
              std::vector<ContextMenuItem> items,
              std::function<void(int id)> onSelect,
              std::function<void(COLORREF col)> onSelectColor = nullptr,
              std::function<void(int id)> onDelete = nullptr,
              std::function<void(int id, int sx, int sy)> onRightClick = nullptr);
    void Close();
    bool IsOpen() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_); }
    bool WasJustClosed() const { return GetTickCount() - lastCloseTick_ < 250; }
    void SetKeepOpenOnBlur(bool keep) { keepOpenOnBlur_ = keep; }
    void SetOnClose(std::function<void()> cb) { onClose_ = std::move(cb); }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void EnsureD2D();
    void Render();
    int ItemAtY(int py) const;

    HWND hwnd_ = nullptr;
    HWND parent_ = nullptr;
    float dpiScale_ = 1.0f;
    bool dark_ = true;
    int hoveredIndex_ = -1;
    std::vector<ContextMenuItem> items_;
    std::function<void(int)> onSelect_;
    std::function<void(COLORREF)> onSelectColor_;
    std::function<void(int)> onDelete_;
    std::function<void(int, int, int)> onRightClick_;
    std::function<void()> onClose_;
    DWORD lastCloseTick_ = 0;
    bool keepOpenOnBlur_ = false;

    Microsoft::WRL::ComPtr<ID2D1Factory> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> renderTarget_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> textFormat_;
};
