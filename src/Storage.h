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
bool IsBookmarkableUrl(const std::wstring& url);
bool IsBookmarked(const std::wstring& url);
void ToggleBookmark(const std::wstring& url, const std::wstring& title);
void AddBookmark(const std::wstring& url, const std::wstring& title);
void RemoveBookmark(const std::wstring& url);
const std::vector<Entry>& GetBookmarks();

void LoadHistory();
bool SaveHistory();
void AddHistory(const std::wstring& url, const std::wstring& title);
void RemoveHistory(const std::wstring& url);
void ClearHistory();
const std::vector<Entry>& GetHistory();

} // namespace Storage
