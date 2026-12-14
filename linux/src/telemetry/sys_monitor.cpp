#include "telemetry/sys_monitor.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace tm_linux {

namespace {

std::string ReadWholeFile(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

bool IsWholeBlockDeviceName(const std::string& dev) {
    if (dev.empty()) {
        return false;
    }
    // Skip loop, ram, dm-, sr devices to avoid double counting.
    if (dev.rfind("loop", 0) == 0 || dev.rfind("ram", 0) == 0 ||
        dev.rfind("dm-", 0) == 0 || dev.rfind("sr", 0) == 0) {
        return false;
    }
    // NVMe whole disks look like nvme0n1 (partitions have p1, p2...).
    if (dev.rfind("nvme", 0) == 0) {
        return dev.find('p') == std::string::npos;
    }
    // mmcblk0 is whole disk; mmcblk0p1 is partition.
    if (dev.rfind("mmcblk", 0) == 0) {
        return dev.find('p') == std::string::npos;
    }
    // Traditional sdX / vdX / hdX / xvdX: whole disk ends in a letter, partition ends in a digit.
    return !std::isdigit(static_cast<unsigned char>(dev.back()));
}

}  // namespace

SysMonitor::SysMonitor(std::string proc_stat_path,
                       std::string proc_meminfo_path,
                       std::string proc_cpuinfo_path,
                       std::string proc_diskstats_path)
    : proc_stat_path_(std::move(proc_stat_path)),
      proc_meminfo_path_(std::move(proc_meminfo_path)),
      proc_cpuinfo_path_(std::move(proc_cpuinfo_path)),
      proc_diskstats_path_(std::move(proc_diskstats_path)) {}

CpuTickSnapshot SysMonitor::ParseProcStat(const std::string& content) {
    CpuTickSnapshot snap;
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.rfind("cpu ", 0) == 0) {
            std::istringstream ls(line);
            std::string tag;
            uint64_t user = 0, nice = 0, system = 0, idle = 0;
            uint64_t iowait = 0, irq = 0, softirq = 0, steal = 0;
            if (ls >> tag >> user >> nice >> system >> idle) {
                ls >> iowait >> irq >> softirq >> steal;
                snap.idle_ticks = idle + iowait;
                snap.total_ticks = user + nice + system + idle + iowait + irq + softirq + steal;
                snap.valid = (snap.total_ticks > 0);
            }
            break;
        }
    }
    return snap;
}

MemorySnapshot SysMonitor::ParseProcMeminfo(const std::string& content) {
    MemorySnapshot snap;
    uint64_t mem_total = 0;
    uint64_t mem_available = 0;
    uint64_t mem_free = 0;
    uint64_t buffers = 0;
    uint64_t cached = 0;
    bool has_available = false;

    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        std::istringstream ls(line);
        std::string key;
        uint64_t val = 0;
        if (!(ls >> key >> val)) {
            continue;
        }
        if (key == "MemTotal:") {
            mem_total = val;
        } else if (key == "MemAvailable:") {
            mem_available = val;
            has_available = true;
        } else if (key == "MemFree:") {
            mem_free = val;
        } else if (key == "Buffers:") {
            buffers = val;
        } else if (key == "Cached:") {
            cached = val;
        }
    }

    if (mem_total > 0) {
        if (!has_available) {
            mem_available = std::min(mem_total, mem_free + buffers + cached);
        }
        snap.total_kib = mem_total;
        snap.available_kib = std::min(mem_total, mem_available);
        snap.used_kib = mem_total - snap.available_kib;
        snap.usage_percent =
            (static_cast<double>(snap.used_kib) * 100.0) / static_cast<double>(mem_total);
        snap.valid = true;
    }
    return snap;
}

double SysMonitor::ParseProcCpuinfoMhz(const std::string& content) {
    std::istringstream iss(content);
    std::string line;
    double sum_mhz = 0.0;
    int count = 0;

    while (std::getline(iss, line)) {
        if (line.rfind("cpu MHz", 0) == 0) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                std::istringstream vs(line.substr(colon + 1));
                double mhz = 0.0;
                if (vs >> mhz && mhz > 0.0) {
                    sum_mhz += mhz;
                    ++count;
                }
            }
        }
    }
    return (count > 0) ? (sum_mhz / static_cast<double>(count)) : 0.0;
}

DiskSnapshot SysMonitor::ParseProcDiskstats(const std::string& content) {
    DiskSnapshot snap;
    std::istringstream iss(content);
    std::string line;
    uint64_t total_io_ms = 0;
    bool found = false;

    while (std::getline(iss, line)) {
        std::istringstream ls(line);
        unsigned int major = 0, minor = 0;
        std::string dev_name;
        if (!(ls >> major >> minor >> dev_name)) {
            continue;
        }
        if (!IsWholeBlockDeviceName(dev_name)) {
            continue;
        }
        // Columns after dev_name (1-indexed):
        // 1: reads_completed, 2: reads_merged, 3: sectors_read, 4: ms_reading,
        // 5: writes_completed, 6: writes_merged, 7: sectors_written, 8: ms_writing,
        // 9: ios_in_progress, 10: ms_doing_ios
        uint64_t cols[10] = {};
        bool ok = true;
        for (int i = 0; i < 10; ++i) {
            if (!(ls >> cols[i])) {
                ok = false;
                break;
            }
        }
        if (ok) {
            total_io_ms += cols[9];
            found = true;
        }
    }

    snap.io_time_ms = total_io_ms;
    snap.valid = found;
    return snap;
}

double SysMonitor::ComputeCpuPercent(const CpuTickSnapshot& prev, const CpuTickSnapshot& curr) {
    if (!prev.valid || !curr.valid || curr.total_ticks <= prev.total_ticks) {
        return 0.0;
    }
    const uint64_t total_delta = curr.total_ticks - prev.total_ticks;
    const uint64_t idle_delta =
        (curr.idle_ticks >= prev.idle_ticks) ? (curr.idle_ticks - prev.idle_ticks) : 0;
    if (total_delta == 0 || idle_delta >= total_delta) {
        return 0.0;
    }
    const double busy = static_cast<double>(total_delta - idle_delta);
    return std::clamp((busy * 100.0) / static_cast<double>(total_delta), 0.0, 100.0);
}

double SysMonitor::ComputeDiskPercent(const DiskSnapshot& prev,
                                      const DiskSnapshot& curr,
                                      double elapsed_sec) {
    if (!prev.valid || !curr.valid || elapsed_sec <= 0.0 || curr.io_time_ms < prev.io_time_ms) {
        return 0.0;
    }
    const double delta_ms = static_cast<double>(curr.io_time_ms - prev.io_time_ms);
    const double pct = (delta_ms / (elapsed_sec * 1000.0)) * 100.0;
    return std::clamp(pct, 0.0, 100.0);
}

SystemSample SysMonitor::Sample(double elapsed_sec) {
    SystemSample sample;

    const CpuTickSnapshot curr_cpu = ParseProcStat(ReadWholeFile(proc_stat_path_));
    if (prev_cpu_.valid && curr_cpu.valid) {
        sample.cpu_usage_percent = ComputeCpuPercent(prev_cpu_, curr_cpu);
    }
    if (curr_cpu.valid) {
        prev_cpu_ = curr_cpu;
    }

    sample.memory = ParseProcMeminfo(ReadWholeFile(proc_meminfo_path_));
    sample.cpu_freq_mhz = ParseProcCpuinfoMhz(ReadWholeFile(proc_cpuinfo_path_));

    const DiskSnapshot curr_disk = ParseProcDiskstats(ReadWholeFile(proc_diskstats_path_));
    if (prev_disk_.valid && curr_disk.valid) {
        sample.disk_usage_percent = ComputeDiskPercent(prev_disk_, curr_disk, elapsed_sec);
    }
    if (curr_disk.valid) {
        prev_disk_ = curr_disk;
    }

    return sample;
}

}  // namespace tm_linux
