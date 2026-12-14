#pragma once

#include <string>

namespace tm_linux {

// Strict allowlist check for external URLs before passing to QDesktopServices/xdg-open.
// Allows only "https://", "http://", and "mailto:" schemes, rejects control characters,
// whitespace, and empty hosts/targets.
bool IsSafeExternalUrl(const std::string& url);

}  // namespace tm_linux
