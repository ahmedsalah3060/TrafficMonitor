#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

struct DailyAppTrafficEntry
{
    std::string app_name;
    uint64_t up_bytes = 0;
    uint64_t down_bytes = 0;

    uint64_t TotalBytes() const { return up_bytes + down_bytes; }
};

struct AppHistoryDate
{
    int year = 0;
    int month = 0;
    int day = 0;
};

class CAppHistoryTrafficFile
{
public:
    explicit CAppHistoryTrafficFile(const std::wstring& file_path = L"");
    ~CAppHistoryTrafficFile() = default;

    void SetFilePath(const std::wstring& file_path) { m_file_path = file_path; }
    const std::wstring& GetFilePath() const { return m_file_path; }

    bool Load();
    bool Save() const;
    bool ParseJson(const std::string& content);
    std::string SerializeJson() const;

    void AddAppTraffic(int year, int month, int day, const std::string& app_name,
                       uint64_t up_bytes, uint64_t down_bytes);

    std::vector<DailyAppTrafficEntry> GetAppsForDate(int year, int month, int day) const;
    std::pair<uint64_t, uint64_t> GetTrackedTotalsForDate(int year, int month, int day) const;
    std::vector<AppHistoryDate> GetDates() const;
    bool HasDate(int year, int month, int day) const;

    bool ExportDetailedCsv(const std::wstring& csv_path) const;

    void ClearDate(int year, int month, int day);
    void Clear();

    static std::string FormatDateKey(int year, int month, int day);
    static bool ParseDateKey(const std::string& key, int& year, int& month, int& day);

private:
    struct AppCounters
    {
        uint64_t up_bytes = 0;
        uint64_t down_bytes = 0;
    };

    std::wstring m_file_path;
    std::map<std::string, std::map<std::string, AppCounters>> m_days;
};
