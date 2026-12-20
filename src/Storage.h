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

void LoadReadLater();
bool IsReadLater(const std::wstring& url);
const std::vector<Entry>& GetReadLater();

void LoadHistory();
bool SaveHistory();
void AddHistory(const std::wstring& url, const std::wstring& title);
void RemoveHistory(const std::wstring& url);
void ClearHistory();
const std::vector<Entry>& GetHistory();

void AddReadLater(const std::wstring& url, const std::wstring& title);
bool IsReadLater(const std::wstring& url);
void RemoveReadLater(const std::wstring& url);
const std::vector<Entry>& GetReadLater();

struct DownloadEntry {
    std::wstring name;
    std::wstring url;
    std::wstring size;
    std::wstring status;
};

void LoadDownloads();
bool SaveDownloads();
void AddDownload(const std::wstring& name, const std::wstring& url, const std::wstring& size, const std::wstring& status);
bool UpdateDownloadStatus(const std::wstring& url, const std::wstring& status);
const std::vector<DownloadEntry>& GetDownloads();

} // namespace Storage
