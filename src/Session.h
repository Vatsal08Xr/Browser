#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace Session {

struct SavedTab {
    std::wstring url;
    std::wstring title;
    bool pinned = false;
    bool readLater = false;
    int scrollY = 0;
    std::wstring groupName;
    COLORREF groupColor = RGB(96, 165, 250);
};

struct State {
    size_t activeIndex = 0;
    bool cleanExit = true;
    std::vector<SavedTab> tabs;
};

std::wstring GetSessionFilePath();
bool Save(const State& state);
bool Load(State& outState);
bool SaveWorkspace(const std::wstring& name, const State& state);
bool LoadWorkspace(const std::wstring& name, State& outState);
bool DeleteWorkspace(const std::wstring& name);
std::vector<std::wstring> ListWorkspaces();
bool SaveClosedTabs(const std::vector<std::wstring>& urls);
bool LoadClosedTabs(std::vector<std::wstring>& outUrls);

} // namespace Session
