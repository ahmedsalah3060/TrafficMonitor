#pragma once

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>
#include <vector>

namespace tm_linux {

struct DailyTrafficRecord {
    int year = 0;
    int month = 0;
    int day = 0;
    uint64_t up_kib = 0;
    uint64_t down_kib = 0;
    bool mixed = false;

    uint64_t TotalKib() const { return up_kib + down_kib; }
};

class HistoryStore {
public:
    bool LoadFromFile(const std::filesystem::path& path);
    bool ParseContent(const std::string& content);

    // Saves records in TrafficMonitor history_traffic.dat format atomically.
    bool SaveToFile(const std::filesystem::path& path) const;
    std::string Serialize() const;

    // Adds traffic (in KiB) for the given date, keeping records sorted newest-first.
    void AddTraffic(int year, int month, int day, uint64_t up_kib, uint64_t down_kib);

    // Returns today's record if present, otherwise a zeroed record for the given date.
    DailyTrafficRecord GetForDate(int year, int month, int day) const;

    const std::vector<DailyTrafficRecord>& Records() const { return records_; }
    void Clear() { records_.clear(); }

private:
    std::vector<DailyTrafficRecord> records_;
};

}  // namespace tm_linux
