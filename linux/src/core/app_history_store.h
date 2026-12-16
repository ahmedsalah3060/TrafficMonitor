#pragma once

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

struct DailyAppTrafficEntry {
    std::string app_name;
    uint64_t up_bytes = 0;
    uint64_t down_bytes = 0;

    uint64_t TotalBytes() const { return up_bytes + down_bytes; }
};

struct AppHistoryDate {
    int year = 0;
    int month = 0;
    int day = 0;

    bool operator==(const AppHistoryDate& other) const {
        return year == other.year && month == other.month && day == other.day;
    }
};

class AppHistoryStore {
public:
    bool LoadFromFile(const std::filesystem::path& path);
    bool ParseJson(const std::string& content);

    // Saves records as JSON atomically next to history_traffic.dat.
    bool SaveToFile(const std::filesystem::path& path) const;
    std::string SerializeJson() const;

    // Accumulates per-application traffic (in bytes) for the given date.
    void AddAppTraffic(int year, int month, int day, const std::string& app_name,
                       uint64_t up_bytes, uint64_t down_bytes);

    // Returns all apps recorded for the given date, sorted by TotalBytes() descending.
    std::vector<DailyAppTrafficEntry> GetAppsForDate(int year, int month, int day) const;

    // Returns total tracked (up_bytes, down_bytes) across all apps for the given date.
    std::pair<uint64_t, uint64_t> GetTrackedTotalsForDate(int year, int month, int day) const;

    // Returns all recorded dates sorted newest-first.
    std::vector<AppHistoryDate> GetDates() const;

    // Returns true if any per-app records exist for the given date.
    bool HasDate(int year, int month, int day) const;

    void ClearDate(int year, int month, int day);
    void Clear();

    bool Empty() const { return days_.empty(); }

    static std::string FormatDateKey(int year, int month, int day);
    static bool ParseDateKey(const std::string& key, int& year, int& month, int& day);

private:
    struct AppCounters {
        uint64_t up_bytes = 0;
        uint64_t down_bytes = 0;
    };

    // Map: "YYYY-MM-DD" -> (app_name -> counters)
    std::map<std::string, std::map<std::string, AppCounters>> days_;
};

}  // namespace tm_linux
