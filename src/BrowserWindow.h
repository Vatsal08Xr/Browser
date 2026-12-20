#pragma once

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <d2d1.h>
#include <dwrite.h>
#include <memory>
#include <vector>
#include <array>
#include <chrono>
#include <unordered_map>
#include <cstdint>
#include "Tab.h"
#include "Storage.h"
#include "BookmarkPopup.h"
#include "ContextMenuPopup.h"
#include "FindOverlay.h"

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
    void OnLButtonUp(int x, int y);
    void OnLButtonDblClk(int x, int y);
    void OnMButtonDown(int x, int y);
    void OnRButtonUp(int x, int y);
    void OnMouseMove(int x, int y);
    void OnCommand(WORD id);
    LRESULT OnNcHitTest(int screenX, int screenY);

    void InitDirect2D();
    void DiscardDeviceResources();
    void EnsureRenderTarget();
    int DipToPx(int dip) const;
    int PxToDip(int px) const;
    void UpdateAutocomplete();
    void UpdateCommandPalette();
    void ExecuteCommand(int id);
    void DrawBookmarkRibbon(ID2D1SolidColorBrush* brush, float cx, float cy, bool filled, D2D1_COLOR_F color);
    D2D1_RECT_F GetBookmarkPopupRect(const RECT& rc) const;
    static D2D1_COLOR_F ToD2DColor(COLORREF c, float alpha = 1.0f);

    void InitWebViewEnvironment();
    void CreateTab(const std::wstring& url = L"https://duckduckgo.com", bool activate = true);
    void CloseTab(size_t index);
    void SwitchToTab(size_t index);
    void ToggleSidebar();
    void ToggleBookmarkPopup();
    void FocusOmnibox();
    void UpdateOmniboxText();
    void ApplyTheme();
    void UpdateTheme();
    void SaveSession(bool cleanExit = false);
    void RestoreStartupTabs();
    void OpenSplitView(size_t leftIndex);
    void CloseSplitView();
    void UpdateWebViewBounds();
    Tab* FindTabById(uint64_t id) const;
    int FindTabIndexById(uint64_t id) const;
    RECT GetSplitDividerRect() const;
    void SwitchProfile(const std::wstring& name);
    void ShowProfileMenu();
    void SwitchWorkspace(const std::wstring& name);
    void ShowWorkspaceMenu();

    RECT GetWebViewBounds() const;
    int GetBookmarksBarTop() const;
    int GetWorkspaceTop() const;
    int GetTabListTopLayout() const;
    int TabIndexAt(int x, int y) const;
    bool IsCloseButtonAt(int x, int y, size_t tabIndex) const;

    HWND hwnd_ = nullptr;
    HWND omnibox_ = nullptr;
    HWND cmdBox_ = nullptr;
    HFONT uiFont_ = nullptr;
    HBRUSH omniboxBrush_ = nullptr;

    Microsoft::WRL::ComPtr<ID2D1Factory> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> renderTarget_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> textFormat_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> iconFormat_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fluentIconFormat_;

    Microsoft::WRL::ComPtr<ICoreWebView2Environment> webViewEnv_;
    std::vector<std::unique_ptr<Tab>> tabs_;
    size_t activeTabIndex_ = 0;
    uint64_t nextTabId_ = 1;

    bool sidebarVisible_ = true;
    int sidebarWidth_ = 248;
    int hoveredTabIndex_ = -1;
    int hoveredNavBtn_ = -1; // 0=Back, 1=Forward, 2=Reload, 3=NewTab
    int pressedNavBtn_ = -1;
    int hoveredBottomBtn_ = -1; // 0=Bookmarks, 1=Settings
    bool bookmarksPanelOpen_ = false;
    std::vector<std::wstring> closedTabs_;
    int hoveredPopupItem_ = -1;
    int draggingTabIndex_ = -1;
    int dragStartY_ = 0;
    int dragCurrentY_ = 0;
    bool isDragging_ = false;
    bool isResizingSidebar_ = false;
    bool cmdPaletteOpen_ = false;
    int cmdSelectedIndex_ = 0;
    int cmdScrollOffset_ = 0;
    std::wstring cmdQuery_;
    std::vector<std::pair<int, std::wstring>> cmdFiltered_;

    struct AnimState {
        float value = 0.0f;
        float start = 0.0f;
        float target = 0.0f;
        std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
        bool active = false;
    };
    std::unordered_map<uint64_t, AnimState> tabHoverAnim_;
    std::array<AnimState, 4> navBtnAnim_{};
    std::array<AnimState, 3> bottomBtnAnim_{};
    bool trackingMouseLeave_ = false;

    bool splitViewActive_ = false;
    uint64_t splitLeftId_ = 0;
    uint64_t splitRightId_ = 0;
    float splitRatio_ = 0.5f;
    bool isDraggingSplitDivider_ = false;
    bool hoveredSplitDivider_ = false;
    std::vector<Storage::Entry> autocompleteItems_;
    int autocompleteIndex_ = -1;

    BookmarkPopup bookmarkPopup_;
    ContextMenuPopup contextMenu_;
    ContextMenuPopup subContextMenu_;
    FindOverlay findOverlay_;
    void ToggleFindOverlay();

    std::wstring activeWorkspace_ = L"Personal";
    std::unordered_map<std::wstring, bool> collapsedGroups_;
    std::unordered_map<std::wstring, float> groupAnimProgress_;
    int nextGroupId_ = 1;
    struct GroupHeaderHit { RECT rect; std::wstring name; COLORREF color; };
    std::vector<GroupHeaderHit> groupHeaderHits_;
    struct GroupBounds { std::wstring name; COLORREF color; int top; int bottom; };
    std::vector<GroupBounds> groupBounds_;
    std::wstring dragHoverGroup_;
    HWND groupRenameBox_ = nullptr;
    std::wstring renamingGroupOld_;
    std::wstring renamingProfileOld_;

    HWND tabRenameBox_ = nullptr;
    uint64_t renamingTabId_ = 0;

    int panStartX_ = 0;
    int panStartY_ = 0;
    bool panTriggered_ = false;
    ULONGLONG lastGestureTick_ = 0;
    int pullDownDelta_ = 0;
    ULONGLONG lastPullTick_ = 0;
    int tabScrollOffset_ = 0;
    int maxTabScroll_ = 0;

    std::wstring currentUrl_;
    std::wstring toastText_;
    std::wstring dlFilename_;
    std::wstring dlFilePath_;
    INT64 dlReceived_ = 0;
    INT64 dlTotal_ = 0;
    bool dlActive_ = false;
};
