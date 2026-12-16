#include "core/app_history_store.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace tm_linux {
namespace {

bool IsValidDate(int year, int month, int day) {
    return year >= 1900 && year <= 3000 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

std::string EscapeJsonString(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

class JsonCursor {
public:
    explicit JsonCursor(const std::string& src) : src_(src) {}

    void SkipWs() {
        while (pos_ < src_.size() &&
               std::isspace(static_cast<unsigned char>(src_[pos_])) != 0) {
            ++pos_;
        }
    }

    bool Consume(char ch) {
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == ch) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool Peek(char ch) {
        SkipWs();
        return pos_ < src_.size() && src_[pos_] == ch;
    }

    bool ParseString(std::string& out) {
        SkipWs();
        if (pos_ >= src_.size() || src_[pos_] != '"') {
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    return false;
                }
                char esc = src_[pos_++];
                switch (esc) {
                    case '"':
                        out.push_back('"');
                        break;
                    case '\\':
                        out.push_back('\\');
                        break;
                    case '/':
                        out.push_back('/');
                        break;
                    case 'b':
                        out.push_back('\b');
                        break;
                    case 'f':
                        out.push_back('\f');
                        break;
                    case 'n':
                        out.push_back('\n');
                        break;
                    case 'r':
                        out.push_back('\r');
                        break;
                    case 't':
                        out.push_back('\t');
                        break;
                    case 'u': {
                        if (pos_ + 4 > src_.size()) {
                            return false;
                        }
                        unsigned int code = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = src_[pos_++];
                            code <<= 4;
                            if (h >= '0' && h <= '9') {
                                code |= static_cast<unsigned int>(h - '0');
                            } else if (h >= 'a' && h <= 'f') {
                                code |= static_cast<unsigned int>(h - 'a' + 10);
                            } else if (h >= 'A' && h <= 'F') {
                                code |= static_cast<unsigned int>(h - 'A' + 10);
                            } else {
                                return false;
                            }
                        }
                        if (code <= 0x7F) {
                            out.push_back(static_cast<char>(code));
                        } else if (code <= 0x7FF) {
                            out.push_back(static_cast<char>(0xC0 | ((code >> 6) & 0x1F)));
                            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | ((code >> 12) & 0x0F)));
                            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                        }
                        break;
                    }
                    default:
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseUint64(uint64_t& out) {
        SkipWs();
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            return false;
        }
        uint64_t val = 0;
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            const uint64_t digit = static_cast<uint64_t>(src_[pos_++] - '0');
            if (val > (UINT64_MAX - digit) / 10) {
                return false;
            }
            val = val * 10 + digit;
        }
        out = val;
        return true;
    }

    bool SkipValue() {
        SkipWs();
        if (pos_ >= src_.size()) {
            return false;
        }
        const char c = src_[pos_];
        if (c == '"') {
            std::string dummy;
            return ParseString(dummy);
        }
        if (c == '{') {
            ++pos_;
            if (Consume('}')) {
                return true;
            }
            while (true) {
                std::string k;
                if (!ParseString(k) || !Consume(':') || !SkipValue()) {
                    return false;
                }
                if (Consume(',')) {
                    continue;
                }
                return Consume('}');
            }
        }
        if (c == '[') {
            ++pos_;
            if (Consume(']')) {
                return true;
            }
            while (true) {
                if (!SkipValue()) {
                    return false;
                }
                if (Consume(',')) {
                    continue;
                }
                return Consume(']');
            }
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            ++pos_;
            while (pos_ < src_.size() &&
                   (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.' ||
                    src_[pos_] == 'e' || src_[pos_] == 'E' || src_[pos_] == '+' ||
                    src_[pos_] == '-')) {
                ++pos_;
            }
            return true;
        }
        if (src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            return true;
        }
        if (src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            return true;
        }
        if (src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            return true;
        }
        return false;
    }

private:
    const std::string& src_;
    std::size_t pos_ = 0;
};

}  // namespace

std::string AppHistoryStore::FormatDateKey(int year, int month, int day) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return std::string(buf);
}

bool AppHistoryStore::ParseDateKey(const std::string& key, int& year, int& month, int& day) {
    if (key.size() != 10 || key[4] != '-' || key[7] != '-') {
        return false;
    }
    try {
        year = std::stoi(key.substr(0, 4));
        month = std::stoi(key.substr(5, 2));
        day = std::stoi(key.substr(8, 2));
    } catch (...) {
        return false;
    }
    return IsValidDate(year, month, day);
}

bool AppHistoryStore::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseJson(oss.str());
}

bool AppHistoryStore::ParseJson(const std::string& content) {
    std::map<std::string, std::map<std::string, AppCounters>> parsed;
    JsonCursor cur(content);
    if (!cur.Consume('{')) {
        return false;
    }
    if (!cur.Consume('}')) {
        while (true) {
            std::string root_key;
            if (!cur.ParseString(root_key) || !cur.Consume(':')) {
                return false;
            }
            if (root_key == "days") {
                if (!cur.Consume('{')) {
                    return false;
                }
                if (!cur.Consume('}')) {
                    while (true) {
                        std::string date_key;
                        if (!cur.ParseString(date_key) || !cur.Consume(':')) {
                            return false;
                        }
                        int y = 0;
                        int m = 0;
                        int d = 0;
                        const bool valid_date = ParseDateKey(date_key, y, m, d);
                        if (!cur.Consume('{')) {
                            return false;
                        }
                        if (!cur.Consume('}')) {
                            while (true) {
                                std::string app_name;
                                if (!cur.ParseString(app_name) || !cur.Consume(':')) {
                                    return false;
                                }
                                if (!cur.Consume('{')) {
                                    return false;
                                }
                                uint64_t up_val = 0;
                                uint64_t down_val = 0;
                                if (!cur.Consume('}')) {
                                    while (true) {
                                        std::string field;
                                        if (!cur.ParseString(field) || !cur.Consume(':')) {
                                            return false;
                                        }
                                        if (field == "up") {
                                            if (!cur.ParseUint64(up_val)) {
                                                return false;
                                            }
                                        } else if (field == "down") {
                                            if (!cur.ParseUint64(down_val)) {
                                                return false;
                                            }
                                        } else {
                                            if (!cur.SkipValue()) {
                                                return false;
                                            }
                                        }
                                        if (cur.Consume(',')) {
                                            continue;
                                        }
                                        if (!cur.Consume('}')) {
                                            return false;
                                        }
                                        break;
                                    }
                                }
                                if (valid_date && !app_name.empty() &&
                                    (up_val > 0 || down_val > 0)) {
                                    auto& c = parsed[date_key][app_name];
                                    c.up_bytes += up_val;
                                    c.down_bytes += down_val;
                                }
                                if (cur.Consume(',')) {
                                    continue;
                                }
                                if (!cur.Consume('}')) {
                                    return false;
                                }
                                break;
                            }
                        }
                        if (cur.Consume(',')) {
                            continue;
                        }
                        if (!cur.Consume('}')) {
                            return false;
                        }
                        break;
                    }
                }
            } else {
                if (!cur.SkipValue()) {
                    return false;
                }
            }
            if (cur.Consume(',')) {
                continue;
            }
            if (!cur.Consume('}')) {
                return false;
            }
            break;
        }
    }

    days_ = std::move(parsed);
    return true;
}

std::string AppHistoryStore::SerializeJson() const {
    std::ostringstream oss;
    oss << "{\n  \"version\": 1,\n  \"days\": {";
    bool first_day = true;
    // Write newest dates first for readability.
    for (auto it = days_.rbegin(); it != days_.rend(); ++it) {
        if (it->second.empty()) {
            continue;
        }
        if (!first_day) {
            oss << ",";
        }
        first_day = false;
        oss << "\n    \"" << EscapeJsonString(it->first) << "\": {";
        bool first_app = true;
        for (const auto& [app_name, counters] : it->second) {
            if (counters.up_bytes == 0 && counters.down_bytes == 0) {
                continue;
            }
            if (!first_app) {
                oss << ",";
            }
            first_app = false;
            oss << "\n      \"" << EscapeJsonString(app_name) << "\": {\"up\": "
                << counters.up_bytes << ", \"down\": " << counters.down_bytes << "}";
        }
        oss << "\n    }";
    }
    if (!first_day) {
        oss << "\n  ";
    }
    oss << "}\n}\n";
    return oss.str();
}

bool AppHistoryStore::SaveToFile(const std::filesystem::path& path) const {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }

    const std::filesystem::path tmp_path = path.string() + ".tmp";
    {
        std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return false;
        }
        const std::string data = SerializeJson();
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!ofs.good()) {
            return false;
        }
    }

    std::filesystem::rename(tmp_path, path, ec);
    return !ec;
}

void AppHistoryStore::AddAppTraffic(int year, int month, int day, const std::string& app_name,
                                    uint64_t up_bytes, uint64_t down_bytes) {
    if (!IsValidDate(year, month, day) || app_name.empty() ||
        (up_bytes == 0 && down_bytes == 0)) {
        return;
    }
    const std::string key = FormatDateKey(year, month, day);
    auto& c = days_[key][app_name];
    c.up_bytes += up_bytes;
    c.down_bytes += down_bytes;
}

std::vector<DailyAppTrafficEntry> AppHistoryStore::GetAppsForDate(int year, int month,
                                                                  int day) const {
    std::vector<DailyAppTrafficEntry> result;
    if (!IsValidDate(year, month, day)) {
        return result;
    }
    const auto it = days_.find(FormatDateKey(year, month, day));
    if (it == days_.end()) {
        return result;
    }
    result.reserve(it->second.size());
    for (const auto& [app_name, counters] : it->second) {
        if (counters.up_bytes == 0 && counters.down_bytes == 0) {
            continue;
        }
        result.push_back(DailyAppTrafficEntry{app_name, counters.up_bytes, counters.down_bytes});
    }
    std::sort(result.begin(), result.end(),
              [](const DailyAppTrafficEntry& a, const DailyAppTrafficEntry& b) {
                  if (a.TotalBytes() != b.TotalBytes()) {
                      return a.TotalBytes() > b.TotalBytes();
                  }
                  return a.app_name < b.app_name;
              });
    return result;
}

std::pair<uint64_t, uint64_t> AppHistoryStore::GetTrackedTotalsForDate(int year, int month,
                                                                       int day) const {
    if (!IsValidDate(year, month, day)) {
        return {0, 0};
    }
    const auto it = days_.find(FormatDateKey(year, month, day));
    if (it == days_.end()) {
        return {0, 0};
    }
    uint64_t up = 0;
    uint64_t down = 0;
    for (const auto& [_, counters] : it->second) {
        up += counters.up_bytes;
        down += counters.down_bytes;
    }
    return {up, down};
}

std::vector<AppHistoryDate> AppHistoryStore::GetDates() const {
    std::vector<AppHistoryDate> out;
    out.reserve(days_.size());
    for (auto it = days_.rbegin(); it != days_.rend(); ++it) {
        int y = 0;
        int m = 0;
        int d = 0;
        if (ParseDateKey(it->first, y, m, d)) {
            out.push_back(AppHistoryDate{y, m, d});
        }
    }
    return out;
}

bool AppHistoryStore::HasDate(int year, int month, int day) const {
    if (!IsValidDate(year, month, day)) {
        return false;
    }
    const auto it = days_.find(FormatDateKey(year, month, day));
    return it != days_.end() && !it->second.empty();
}

void AppHistoryStore::ClearDate(int year, int month, int day) {
    if (!IsValidDate(year, month, day)) {
        return;
    }
    days_.erase(FormatDateKey(year, month, day));
}

void AppHistoryStore::Clear() {
    days_.clear();
}

}  // namespace tm_linux
