#pragma once

#include <windows.h>
#include <wrl.h>
#include <d2d1.h>
#include <dwrite.h>
#include <functional>
#include <string>

class BookmarkPopup {
public:
    BookmarkPopup() = default;
    ~BookmarkPopup();

    void Show(
        HWND owner,
        int anchorScreenX,
        int anchorScreenBottomY,
        const std::wstring& currentUrl,
        std::function<void(const std::wstring&)> onNavigate,
        std::function<void()> onToggleBookmark,
        std::function<void()> onManageBookmarks,
        std::function<void()> onClosed
    );
    void Close();
    bool IsOpen() const { return hwnd_ != nullptr; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void OnPaint();
    void OnLButtonDown(int pxX, int pxY);
    void OnMouseMove(int pxX, int pxY);

    int DipToPx(int dip) const;
    int PxToDip(int px) const;

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    std::wstring currentUrl_;
    int hoveredItem_ = -1;
    int widthDip_ = 236;
    int heightDip_ = 130;

    std::function<void(const std::wstring&)> onNavigate_;
    std::function<void()> onToggleBookmark_;
    std::function<void()> onManageBookmarks_;
    std::function<void()> onClosed_;

    Microsoft::WRL::ComPtr<ID2D1Factory> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> renderTarget_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> textFormat_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> iconFormat_;
};
