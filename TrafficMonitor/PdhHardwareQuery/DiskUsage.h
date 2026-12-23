#pragma once
#include "PdhQuery.h"

class CPdhDiskUsage : public CPdhQuery
{
public:
    CPdhDiskUsage();
    ~CPdhDiskUsage();

    bool GetDiskUsage(int diskIndex, /*out*/ int& usage);

    const std::vector<CString>& GetDiskNames() const { return m_diskNames; }

    int FindDiskIndex(const std::wstring diskName);

    bool IsAvailable() const { return m_isAvailable; }

private:
    void ExtractDiskNames();

    int CalculateUtilization(double idleTime) const;

private:
    bool m_isAvailable{ false };
    std::vector<CString> m_diskNames;
};