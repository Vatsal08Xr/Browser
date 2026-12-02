#pragma once

#include <string>
#include <vector>

namespace Storage {

struct Entry {
    std::wstring url;
    std::wstring title;
    long long timestamp = 0;
};

void LoadBookmarks();
bool SaveBookmarks();
bool IsBookmarked(const std::wstring& url);
void ToggleBookmark(const std::wstring& url, const std::wstring& title);
const std::vector<Entry>& GetBookmarks();

void LoadHistory();
bool SaveHistory();
void AddHistory(const std::wstring& url, const std::wstring& title);
const std::vector<Entry>& GetHistory();

} // namespace Storage
