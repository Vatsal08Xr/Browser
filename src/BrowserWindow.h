#pragma once

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <memory>
#include <vector>
#include <cstdint>
#include "Tab.h"

class BrowserWindow {
public:
    BrowserWindow() = default;
    ~BrowserWindow() = default;

    bool Create(HINSTANCE hInstance, int nCmdShow);
    HWND Hwnd() const { return hwnd_; }
    bool HandleAccelerator(MSG* msg);
    bool HandleShortcut(UINT vk, bool ctrl, bool alt);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK OmniboxProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void OnCreate();
    void OnSize();
    void OnPaint();
    void OnLButtonDown(int x, int y);
    void OnMouseMove(int x, int y);
    void OnCommand(WORD id);

    void InitWebViewEnvironment();
    void CreateTab(const std::wstring& url = L"https://duckduckgo.com", bool activate = true);
    void CloseTab(size_t index);
    void SwitchToTab(size_t index);
    void ToggleSidebar();
    void FocusOmnibox();
    void UpdateOmniboxText();
    void ApplyTheme();
    void SaveSession();

    RECT GetWebViewBounds() const;
    int TabIndexAt(int x, int y) const;
    bool IsCloseButtonAt(int x, int y, size_t tabIndex) const;

    HWND hwnd_ = nullptr;
    HWND omnibox_ = nullptr;
    HFONT uiFont_ = nullptr;
    HBRUSH omniboxBrush_ = nullptr;

    Microsoft::WRL::ComPtr<ICoreWebView2Environment> webViewEnv_;
    std::vector<std::unique_ptr<Tab>> tabs_;
    size_t activeTabIndex_ = 0;
    uint64_t nextTabId_ = 1;

    bool sidebarVisible_ = true;
    int sidebarWidth_ = 230;
    int hoveredTabIndex_ = -1;
};
