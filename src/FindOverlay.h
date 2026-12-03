#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <functional>
#include <string>

using Microsoft::WRL::ComPtr;

class FindOverlay {
public:
    FindOverlay() = default;
    ~FindOverlay();

    void Show(HWND parent, int screenX, int screenY, float dpiScale,
              std::function<void(const std::wstring& query, bool forward)> onFind,
              std::function<void()> onClose);
    void Hide();
    bool IsVisible() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_); }
    void SetMatchCount(int current, int total);
    void UpdatePosition(int screenX, int screenY);
    void FocusInput();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void Render();
    void EnsureD2D();

    HWND hwnd_ = nullptr;
    HWND parent_ = nullptr;
    HWND edit_ = nullptr;
    WNDPROC origEditProc_ = nullptr;
    HFONT editFont_ = nullptr;
    HBRUSH editBgBrush_ = nullptr;

    float dpiScale_ = 1.0f;
    int width_ = 340;
    int height_ = 40;
    int currentMatch_ = 0;
    int totalMatches_ = 0;
    bool hasQuery_ = false;
    int hoveredBtn_ = -1; // 0=up, 1=down, 2=close

    std::function<void(const std::wstring&, bool)> onFind_;
    std::function<void()> onClose_;

    ComPtr<ID2D1Factory> d2dFactory_;
    ComPtr<ID2D1HwndRenderTarget> renderTarget_;
    ComPtr<IDWriteFactory> dwriteFactory_;
    ComPtr<IDWriteTextFormat> textFormat_;
    ComPtr<IDWriteTextFormat> iconFormat_;
};
