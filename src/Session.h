#pragma once

#include <string>
#include <vector>

namespace Session {

struct SavedTab {
    std::wstring url;
    std::wstring title;
    bool pinned = false;
};

struct State {
    size_t activeIndex = 0;
    std::vector<SavedTab> tabs;
};

std::wstring GetSessionFilePath();
bool Save(const State& state);
bool Load(State& outState);
bool SaveWorkspace(const std::wstring& name, const State& state);
bool LoadWorkspace(const std::wstring& name, State& outState);
bool DeleteWorkspace(const std::wstring& name);
std::vector<std::wstring> ListWorkspaces();

} // namespace Session
