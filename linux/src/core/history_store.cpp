#include "core/history_store.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace tm_linux {
namespace {

bool IsValidDate(int year, int month, int day) {
    return year >= 1900 && year <= 3000 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

bool DateGreater(const DailyTrafficRecord& a, const DailyTrafficRecord& b) {
    if (a.year != b.year) {
        return a.year > b.year;
    }
    if (a.month != b.month) {
        return a.month > b.month;
    }
    return a.day > b.day;
}

}  // namespace

bool HistoryStore::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseContent(oss.str());
}

bool HistoryStore::ParseContent(const std::string& content) {
    records_.clear();
    std::istringstream iss(content);
    std::string line;

    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.size() < 12) {
            continue;
        }
        // Skip header line like: lines: "42"
        if (line.rfind("lines:", 0) == 0) {
            continue;
        }

        // Expect YYYY/MM/DD ...
        if (line[4] != '/' || line[7] != '/' || line[10] != ' ') {
            continue;
        }

        int year = 0;
        int month = 0;
        int day = 0;
        try {
            year = std::stoi(line.substr(0, 4));
            month = std::stoi(line.substr(5, 2));
            day = std::stoi(line.substr(8, 2));
        } catch (...) {
            continue;
        }

        if (!IsValidDate(year, month, day)) {
            continue;
        }

        const std::string rest = line.substr(11);
        const std::size_t slash = rest.find('/');
        DailyTrafficRecord rec;
        rec.year = year;
        rec.month = month;
        rec.day = day;

        try {
            if (slash == std::string::npos) {
                rec.mixed = true;
                rec.up_kib = 0;
                rec.down_kib = std::stoull(rest);
            } else {
                rec.mixed = false;
                rec.up_kib = std::stoull(rest.substr(0, slash));
                rec.down_kib = std::stoull(rest.substr(slash + 1));
            }
        } catch (...) {
            continue;
        }

        if (rec.TotalKib() == 0) {
            continue;
        }

        records_.push_back(rec);
    }

    std::sort(records_.begin(), records_.end(), DateGreater);
    return true;
}

std::string HistoryStore::Serialize() const {
    std::ostringstream oss;
    oss << "lines: \"" << records_.size() << "\"\n";
    for (const auto& rec : records_) {
        if (!IsValidDate(rec.year, rec.month, rec.day) || rec.TotalKib() == 0) {
            continue;
        }
        oss << std::setfill('0') << std::setw(4) << rec.year << '/'
            << std::setw(2) << rec.month << '/'
            << std::setw(2) << rec.day << ' ';
        if (rec.mixed) {
            oss << rec.down_kib << '\n';
        } else {
            oss << rec.up_kib << '/' << rec.down_kib << '\n';
        }
    }
    return oss.str();
}

bool HistoryStore::SaveToFile(const std::filesystem::path& path) const {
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
        const std::string data = Serialize();
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!ofs.good()) {
            return false;
        }
    }

    std::filesystem::rename(tmp_path, path, ec);
    return !ec;
}

void HistoryStore::AddTraffic(int year, int month, int day, uint64_t up_kib, uint64_t down_kib) {
    if (!IsValidDate(year, month, day) || (up_kib == 0 && down_kib == 0)) {
        return;
    }

    for (auto& rec : records_) {
        if (rec.year == year && rec.month == month && rec.day == day) {
            if (rec.mixed) {
                rec.down_kib += up_kib + down_kib;
            } else {
                rec.up_kib += up_kib;
                rec.down_kib += down_kib;
            }
            return;
        }
    }

    DailyTrafficRecord rec;
    rec.year = year;
    rec.month = month;
    rec.day = day;
    rec.up_kib = up_kib;
    rec.down_kib = down_kib;
    rec.mixed = false;
    records_.push_back(rec);
    std::sort(records_.begin(), records_.end(), DateGreater);
}

DailyTrafficRecord HistoryStore::GetForDate(int year, int month, int day) const {
    for (const auto& rec : records_) {
        if (rec.year == year && rec.month == month && rec.day == day) {
            return rec;
        }
    }
    return DailyTrafficRecord{year, month, day, 0, 0, false};
}

}  // namespace tm_linux
