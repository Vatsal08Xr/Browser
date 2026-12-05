#include <windows.h>
#include <objbase.h>
#include "BrowserWindow.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring fontPath(exePath);
    size_t sl = fontPath.find_last_of(L"\\/");
    if (sl != std::wstring::npos) fontPath.resize(sl + 1);
    fontPath += L"resources\\GreatVibes-Regular.ttf";
    AddFontResourceExW(fontPath.c_str(), FR_PRIVATE, 0);

    BrowserWindow window;
    if (!window.Create(hInstance, nCmdShow)) {
        CoUninitialize();
        return 1;
    }

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!window.HandleAccelerator(&msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
