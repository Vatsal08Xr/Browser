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

} // namespace Session
