#pragma once

#include <string>

namespace Omnibox {

// Resolves user input into either a direct URL or a search engine query URL.
std::wstring ResolveInput(const std::wstring& rawInput);

} // namespace Omnibox
