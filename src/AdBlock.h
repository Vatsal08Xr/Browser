#pragma once

#include <string>
#include <array>

namespace AdBlock {

inline bool IsBlockedUrl(const std::wstring& url) {
    static constexpr std::array<const wchar_t*, 15> kBlockedDomains = {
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
    };

    for (const wchar_t* domain : kBlockedDomains) {
        if (url.find(domain) != std::wstring::npos) {
            return true;
        }
    }
    return false;
}

} // namespace AdBlock
