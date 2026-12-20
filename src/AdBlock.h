#pragma once

#include <string>
#include <array>
#include <algorithm>

namespace AdBlock {

// Simple host extraction from URL
inline std::wstring GetHostFromUrl(const std::wstring& url) {
    size_t start = 0;
    if (url.compare(0, 7, L"http://") == 0) start = 7;
    else if (url.compare(0, 8, L"https://") == 0) start = 8;

    if (start == 0) return L"";

    size_t end = url.find_first_of(L"/:?#", start);
    if (end == std::wstring::npos) return url.substr(start);
    return url.substr(start, end - start);
}

inline bool IsBlockedUrl(const std::wstring& url) {
    static constexpr std::array<const wchar_t*, 25> kBlockedDomains = {
        L"doubleclick.net",
        L"googlesyndication.com",
        L"google-analytics.com",
        L"googletagmanager.com",
        L"adservice.google.com",
        L"connect.facebook.net",
        L"ads.twitter.com",
        L"analytics.tiktok.com",
        L"scorecardresearch.com",
        L"quantserve.com",
        L"taboola.com",
        L"outbrain.com",
        L"criteo.com",
        L"amazon-adsystem.com",
        L"adnxs.com",
        L"casalemedia.com",
        L"rubiconproject.com",
        L"pubmatic.com",
        L"openx.net",
        L"indexww.com",
        L"mookie1.com",
        L"adtechus.com",
        L"serving-sys.com",
        L"advertising.com",
        L"yieldmo.com",
    };

    std::wstring host = GetHostFromUrl(url);
    if (host.empty()) return false;

    // Convert host to lowercase for comparison
    std::transform(host.begin(), host.end(), host.begin(), ::towlower);

    for (const wchar_t* domain : kBlockedDomains) {
        std::wstring d(domain);
        // Match exact domain or subdomains
        if (host == d) return true;
        if (host.size() > d.size() && host.compare(host.size() - d.size() - 1, d.size() + 1, L"." + d) == 0) {
            return true;
        }
    }

    // Also block some common patterns in path/query if needed,
    // but host-based is more efficient for network level.

    return false;
}

} // namespace AdBlock
