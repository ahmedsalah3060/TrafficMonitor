#include "core/url_guard.h"

#include <algorithm>
#include <cctype>

namespace tm_linux {
namespace {

std::string ToLowerAscii(const std::string& input) {
    std::string out = input;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

}  // namespace

bool IsSafeExternalUrl(const std::string& url) {
    if (url.empty() || url.size() > 2048) {
        return false;
    }

    // Reject control characters and whitespace (prevents argument/CRLF injection).
    for (unsigned char c : url) {
        if (c <= 0x20 || c == 0x7F) {
            return false;
        }
    }

    const std::size_t colon = url.find(':');
    if (colon == std::string::npos || colon == 0) {
        return false;
    }

    const std::string scheme = ToLowerAscii(url.substr(0, colon));
    if (scheme == "https" || scheme == "http") {
        if (url.size() <= colon + 3 || url.substr(colon, 3) != "://") {
            return false;
        }
        const std::string rest = url.substr(colon + 3);
        if (rest.empty() || rest[0] == '/' || rest[0] == '?' || rest[0] == '#') {
            return false;
        }
        return true;
    }

    if (scheme == "mailto") {
        const std::string addr = url.substr(colon + 1);
        const std::size_t at = addr.find('@');
        return at != std::string::npos && at > 0 && at + 1 < addr.size();
    }

    return false;
}

}  // namespace tm_linux
