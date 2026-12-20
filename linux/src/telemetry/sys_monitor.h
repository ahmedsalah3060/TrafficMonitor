#pragma once

#include <cstdint>
#include <string>

namespace tm_linux {

struct CpuTickSnapshot {
    uint64_t idle_ticks = 0;
    uint64_t total_ticks = 0;
    bool valid = false;
};

struct MemorySnapshot {
    uint64_t total_kib = 0;
    uint64_t available_kib = 0;
    uint64_t used_kib = 0;
    double usage_percent = 0.0;
    bool valid = false;
};

struct DiskSnapshot {
    uint64_t io_time_ms = 0;
    bool valid = false;
};

struct SystemSample {
    double cpu_usage_percent = 0.0;
    double cpu_freq_mhz = 0.0;
    MemorySnapshot memory;
    double disk_usage_percent = 0.0;
};

class SysMonitor {
public:
    SysMonitor(std::string proc_stat_path = "/proc/stat",
               std::string proc_meminfo_path = "/proc/meminfo",
               std::string proc_cpuinfo_path = "/proc/cpuinfo",
               std::string proc_diskstats_path = "/proc/diskstats");

    static CpuTickSnapshot ParseProcStat(const std::string& content);
    static MemorySnapshot ParseProcMeminfo(const std::string& content);
    static double ParseProcCpuinfoMhz(const std::string& content);
    static DiskSnapshot ParseProcDiskstats(const std::string& content);

    static double ComputeCpuPercent(const CpuTickSnapshot& prev, const CpuTickSnapshot& curr);
    static double ComputeDiskPercent(const DiskSnapshot& prev,
                                     const DiskSnapshot& curr,
                                     double elapsed_sec);

    SystemSample Sample(double elapsed_sec);

private:
    std::string proc_stat_path_;
    std::string proc_meminfo_path_;
    std::string proc_cpuinfo_path_;
    std::string proc_diskstats_path_;

    CpuTickSnapshot prev_cpu_;
    DiskSnapshot prev_disk_;
#ifdef __APPLE__
    uint64_t prev_mac_disk_bytes_ = 0;
    uint64_t prev_mac_disk_time_ns_ = 0;
    bool has_prev_mac_disk_ = false;
#endif
};

}  // namespace tm_linux
