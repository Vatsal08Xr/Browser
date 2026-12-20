#pragma once

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include <string>
#include <functional>
#include <chrono>
#include <cstdint>
#include <vector>
#include "ContextMenuPopup.h"

class Tab {
public:
    Tab(uint64_t id, const std::wstring& url = L"about:blank");
    ~Tab();

    uint64_t Id() const { return id_; }
    const std::wstring& Title() const { return title_; }
    const std::wstring& Url() const { return url_; }
    bool IsLoaded() const { return controller_ != nullptr; }
    bool IsLoading() const { return isLoading_; }
    bool IsPinned() const { return isPinned_; }
    bool IsPlayingAudio() const { return isPlayingAudio_; }
    bool IsMuted() const { return isMuted_; }
    bool IsHibernated() const { return isHibernated_; }
    void Hibernate();
    void TouchActive();
    std::chrono::steady_clock::time_point LastActiveTime() const { return lastActiveTime_; }
    std::chrono::steady_clock::time_point CreatedTime() const { return createdTime_; }
    void ToggleMute();

    int ScrollY() const { return scrollY_; }
    void SetPendingScrollY(int y) { pendingScrollY_ = y; scrollY_ = y; }
    void UpdateNewTabUserName(const std::wstring& name);
    void UpdateAccentColor(const std::wstring& hex);
    void ClearBrowsingData();

    void SetTitle(const std::wstring& title) { title_ = title; }
    void SetUrl(const std::wstring& url) { url_ = url; }
    void SetPinned(bool pinned) { isPinned_ = pinned; }
    const std::wstring& GroupName() const { return groupName_; }
    COLORREF GroupColor() const { return groupColor_; }
    void SetGroup(const std::wstring& name, COLORREF color) { groupName_ = name; groupColor_ = color; }

    // Lazily initializes WebView2 controller for this tab when first activated.
    void EnsureWebView(
        HWND parentHwnd,
        ICoreWebView2Environment* env,
        const RECT& bounds,
        std::function<void(Tab*)> onStateChanged,
        std::function<bool(UINT vk, bool ctrl, bool alt)> onAccelerator = nullptr,
        std::function<void(const std::wstring&, const std::wstring&, INT64, INT64, bool)> onDownload = nullptr
    );

    void SetBounds(const RECT& bounds);
    void Show(bool visible);
    void Navigate(const std::wstring& url);
    void Reload();
    void GoBack();
    void GoForward();
    bool CanGoBack() const;
    bool CanGoForward() const;
    void ZoomIn();
    void ZoomOut();
    void ResetZoom();
    void FocusWebView();
    void Find(const std::wstring& query, bool forward);
    void ToggleReaderMode();
    void FindWithCount(const std::wstring& query, bool forward, std::function<void(int current, int total)> callback);
    void StopFind();
    void SetRasterizationScale(double scale);
    void UpdateBackgroundColor(bool dark);

    bool HasFavicon() const { return !faviconPixels_.empty(); }
    UINT FaviconWidth() const { return faviconW_; }
    UINT FaviconHeight() const { return faviconH_; }
    const std::vector<BYTE>& FaviconPixels() const { return faviconPixels_; }
    bool IsFaviconDirty() const { return faviconDirty_; }
    void ClearFaviconDirty() { faviconDirty_ = false; }

private:
    uint64_t id_;
    std::wstring title_ = L"New Tab";
    std::wstring url_;
    std::wstring groupName_;
    COLORREF groupColor_ = RGB(96, 165, 250);
    bool isLoading_ = false;
    bool isInitializing_ = false;
    bool isVisible_ = false;
    bool isPinned_ = false;
    bool isPlayingAudio_ = false;
    bool isMuted_ = false;
    bool isHibernated_ = false;
    int pendingScrollY_ = -1;
    int scrollY_ = 0;
    std::chrono::steady_clock::time_point lastActiveTime_ = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point createdTime_ = std::chrono::steady_clock::now();
    ContextMenuPopup pageContextMenu_;

    std::vector<BYTE> faviconPixels_;
    UINT faviconW_ = 0;
    UINT faviconH_ = 0;
    bool faviconDirty_ = false;

    bool EnsureFind();

    Microsoft::WRL::ComPtr<ICoreWebView2Environment> env_;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webview_;
    Microsoft::WRL::ComPtr<ICoreWebView2Find> find_;
    std::wstring lastFindQuery_;
    std::function<void(int, int)> findCallback_;
};
