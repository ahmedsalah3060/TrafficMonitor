#include "core/lang_loader.h"

#include <cctype>
#include <fstream>
#include <sstream>

namespace tm_linux {
namespace {

std::string Trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string DecodeIniValue(const std::string& raw) {
    std::string s = Trim(raw);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        s = s.substr(1, s.size() - 2);
    }

    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '"' && i + 1 < s.size() && s[i + 1] == '"') {
            out.push_back('"');
            ++i;
        } else if (s[i] == '\\' && i + 1 < s.size()) {
            if (s[i + 1] == 'n') {
                out.push_back('\n');
                ++i;
            } else if (s[i + 1] == 'r') {
                if (i + 3 < s.size() && s[i + 2] == '\\' && s[i + 3] == 'n') {
                    out.push_back('\n');
                    i += 3;
                } else {
                    out.push_back('\r');
                    ++i;
                }
            } else {
                out.push_back(s[i]);
            }
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

}  // namespace

bool LanguagePack::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseContent(oss.str());
}

bool LanguagePack::ParseContent(const std::string& content) {
    meta_ = LanguageMeta{};
    strings_.clear();

    std::istringstream iss(content);
    std::string line;
    std::string section;
    bool first_line = true;

    while (std::getline(iss, line)) {
        if (first_line) {
            first_line = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == ';') {
            continue;
        }

        if (trimmed.front() == '[' && trimmed.back() == ']') {
            section = Trim(trimmed.substr(1, trimmed.size() - 2));
            continue;
        }

        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }

        const std::string key = Trim(trimmed.substr(0, eq));
        const std::string val = DecodeIniValue(trimmed.substr(eq + 1));

        if (section == "general") {
            if (key == "BCP_47") {
                meta_.bcp_47 = val;
            } else if (key == "DISPLAY_NAME") {
                meta_.display_name = val;
            } else if (key == "TRANSLATOR") {
                meta_.translator = val;
            } else if (key == "TRANSLATOR_URL") {
                meta_.translator_url = val;
            } else if (key == "DEFAULT_FONT") {
                meta_.default_font = val;
            }
        } else if (section == "text" || section == "menu") {
            strings_[key] = val;
        }
    }

    return !strings_.empty() || !meta_.bcp_47.empty();
}

std::string LanguagePack::Get(const std::string& key, const std::string& fallback) const {
    auto it = strings_.find(key);
    if (it != strings_.end()) {
        return it->second;
    }
    return fallback.empty() ? key : fallback;
}

std::string LanguagePack::GetClean(const std::string& key, const std::string& fallback) const {
    const std::string raw = Get(key, fallback);
    std::string out;
    out.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '&') {
            if (i + 1 < raw.size() && raw[i + 1] == '&') {
                out.push_back('&');
                ++i;
            }
            continue;
        }
        out.push_back(raw[i]);
    }
    return out;
}

bool LanguagePack::HasKey(const std::string& key) const {
    return strings_.find(key) != strings_.end();
}

}  // namespace tm_linux
