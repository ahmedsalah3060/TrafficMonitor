#include "telemetry/sys_monitor.h"

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#include <sys/sysctl.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstddef>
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

#ifdef __APPLE__

class ScopedMachHostPort {
public:
    ScopedMachHostPort() : port_(mach_host_self()) {}
    ~ScopedMachHostPort() {
        if (port_ != MACH_PORT_NULL) {
            mach_port_deallocate(mach_task_self(), port_);
        }
    }
    ScopedMachHostPort(const ScopedMachHostPort&) = delete;
    ScopedMachHostPort& operator=(const ScopedMachHostPort&) = delete;

    mach_port_t get() const { return port_; }
    bool valid() const { return port_ != MACH_PORT_NULL; }

private:
    mach_port_t port_ = MACH_PORT_NULL;
};

CpuTickSnapshot ReadMacCpuTicks() {
    CpuTickSnapshot snap;
    ScopedMachHostPort host;
    if (!host.valid()) {
        return snap;
    }

    natural_t num_cpus = 0;
    processor_info_array_t cpu_info = nullptr;
    mach_msg_type_number_t num_cpu_info = 0;

    const kern_return_t kr = host_processor_info(
        host.get(),
        PROCESSOR_CPU_LOAD_INFO,
        &num_cpus,
        &cpu_info,
        &num_cpu_info);
    if (kr != KERN_SUCCESS || cpu_info == nullptr) {
        return snap;
    }

    uint64_t idle = 0;
    uint64_t total = 0;
    for (natural_t i = 0; i < num_cpus; ++i) {
        const auto base = static_cast<std::size_t>(i) * CPU_STATE_MAX;
        if (base + CPU_STATE_MAX > static_cast<std::size_t>(num_cpu_info)) {
            break;
        }
        const uint64_t user = static_cast<uint64_t>(
            static_cast<uint32_t>(cpu_info[base + CPU_STATE_USER]));
        const uint64_t sys = static_cast<uint64_t>(
            static_cast<uint32_t>(cpu_info[base + CPU_STATE_SYSTEM]));
        const uint64_t nice = static_cast<uint64_t>(
            static_cast<uint32_t>(cpu_info[base + CPU_STATE_NICE]));
        const uint64_t idle_ticks = static_cast<uint64_t>(
            static_cast<uint32_t>(cpu_info[base + CPU_STATE_IDLE]));
        idle += idle_ticks;
        total += user + sys + nice + idle_ticks;
    }

    vm_deallocate(mach_task_self(),
                  reinterpret_cast<vm_address_t>(cpu_info),
                  static_cast<vm_size_t>(num_cpu_info) * sizeof(integer_t));

    snap.idle_ticks = idle;
    snap.total_ticks = total;
    snap.valid = (total > 0);
    return snap;
}

MemorySnapshot ReadMacMemory() {
    MemorySnapshot snap;
    uint64_t total_bytes = 0;
    std::size_t size = sizeof(total_bytes);
    if (sysctlbyname("hw.memsize", &total_bytes, &size, nullptr, 0) != 0 || total_bytes == 0) {
        return snap;
    }

    ScopedMachHostPort host;
    if (!host.valid()) {
        return snap;
    }

    vm_size_t page_size = 0;
    if (host_page_size(host.get(), &page_size) != KERN_SUCCESS || page_size == 0) {
        page_size = static_cast<vm_size_t>(vm_page_size);
    }

    vm_statistics64_data_t vm_stat{};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(host.get(),
                          HOST_VM_INFO64,
                          reinterpret_cast<host_info64_t>(&vm_stat),
                          &count) != KERN_SUCCESS) {
        return snap;
    }

    const uint64_t used_pages =
        static_cast<uint64_t>(vm_stat.active_count) +
        static_cast<uint64_t>(vm_stat.wire_count) +
        static_cast<uint64_t>(vm_stat.compressor_page_count);
    const uint64_t used_bytes =
        std::min(total_bytes, used_pages * static_cast<uint64_t>(page_size));
    const uint64_t avail_bytes = total_bytes - used_bytes;

    snap.total_kib = total_bytes / 1024ULL;
    snap.used_kib = used_bytes / 1024ULL;
    snap.available_kib = avail_bytes / 1024ULL;
    if (snap.total_kib > 0) {
        snap.usage_percent = std::clamp(
            (static_cast<double>(snap.used_kib) * 100.0) / static_cast<double>(snap.total_kib),
            0.0, 100.0);
        snap.valid = true;
    }
    return snap;
}

double ReadMacCpuFreqMhz() {
    uint64_t freq_hz = 0;
    std::size_t size = sizeof(freq_hz);
    if (sysctlbyname("hw.cpufrequency", &freq_hz, &size, nullptr, 0) == 0 && freq_hz > 0) {
        return static_cast<double>(freq_hz) / 1e6;
    }
    return 0.0;
}

struct MacDiskStats {
    uint64_t total_bytes = 0;
    uint64_t total_time_ns = 0;
    bool valid = false;
};

bool ReadCFUint64(CFDictionaryRef dict, CFStringRef key, uint64_t& out) {
    const void* raw = CFDictionaryGetValue(dict, key);
    if (raw == nullptr || CFGetTypeID(raw) != CFNumberGetTypeID()) {
        return false;
    }
    int64_t value = 0;
    if (!CFNumberGetValue(static_cast<CFNumberRef>(raw), kCFNumberSInt64Type, &value) ||
        value < 0) {
        return false;
    }
    out = static_cast<uint64_t>(value);
    return true;
}

MacDiskStats ReadMacDiskStats() {
    MacDiskStats stats;
    CFMutableDictionaryRef matching = IOServiceMatching("IOBlockStorageDriver");
    if (matching == nullptr) {
        return stats;
    }

    io_iterator_t iterator = 0;
    // IOServiceGetMatchingServices consumes one reference to `matching`.
    if (IOServiceGetMatchingServices(MACH_PORT_NULL, matching, &iterator) != KERN_SUCCESS) {
        return stats;
    }

    io_object_t service = 0;
    while ((service = IOIteratorNext(iterator)) != 0) {
        CFMutableDictionaryRef props = nullptr;
        if (IORegistryEntryCreateCFProperties(service, &props, kCFAllocatorDefault, 0) ==
                KERN_SUCCESS &&
            props != nullptr) {
            const void* stats_val = CFDictionaryGetValue(props, CFSTR("Statistics"));
            if (stats_val != nullptr && CFGetTypeID(stats_val) == CFDictionaryGetTypeID()) {
                const auto stats_dict = static_cast<CFDictionaryRef>(stats_val);
                uint64_t read_bytes = 0;
                uint64_t write_bytes = 0;
                const bool has_r = ReadCFUint64(stats_dict, CFSTR("Bytes (Read)"), read_bytes);
                const bool has_w = ReadCFUint64(stats_dict, CFSTR("Bytes (Write)"), write_bytes);
                if (has_r || has_w) {
                    stats.total_bytes += read_bytes + write_bytes;
                    stats.valid = true;
                }
                uint64_t read_time_ns = 0;
                uint64_t write_time_ns = 0;
                if (ReadCFUint64(stats_dict, CFSTR("Total Time (Read)"), read_time_ns)) {
                    stats.total_time_ns += read_time_ns;
                }
                if (ReadCFUint64(stats_dict, CFSTR("Total Time (Write)"), write_time_ns)) {
                    stats.total_time_ns += write_time_ns;
                }
            }
            CFRelease(props);
        }
        IOObjectRelease(service);
    }

    IOObjectRelease(iterator);
    return stats;
}

#endif  // __APPLE__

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

#ifdef __APPLE__
    const CpuTickSnapshot curr_cpu = (proc_stat_path_ != "/proc/stat")
                                         ? ParseProcStat(ReadWholeFile(proc_stat_path_))
                                         : ReadMacCpuTicks();
    if (prev_cpu_.valid && curr_cpu.valid) {
        sample.cpu_usage_percent = ComputeCpuPercent(prev_cpu_, curr_cpu);
    }
    if (curr_cpu.valid) {
        prev_cpu_ = curr_cpu;
    }

    sample.memory = (proc_meminfo_path_ != "/proc/meminfo")
                        ? ParseProcMeminfo(ReadWholeFile(proc_meminfo_path_))
                        : ReadMacMemory();
    sample.cpu_freq_mhz = (proc_cpuinfo_path_ != "/proc/cpuinfo")
                              ? ParseProcCpuinfoMhz(ReadWholeFile(proc_cpuinfo_path_))
                              : ReadMacCpuFreqMhz();

    if (proc_diskstats_path_ != "/proc/diskstats") {
        const DiskSnapshot curr_disk = ParseProcDiskstats(ReadWholeFile(proc_diskstats_path_));
        if (prev_disk_.valid && curr_disk.valid) {
            sample.disk_usage_percent = ComputeDiskPercent(prev_disk_, curr_disk, elapsed_sec);
        }
        if (curr_disk.valid) {
            prev_disk_ = curr_disk;
        }
    } else {
        const MacDiskStats curr_mac_disk = ReadMacDiskStats();
        if (curr_mac_disk.valid) {
            if (has_prev_mac_disk_ && elapsed_sec > 0.0) {
                if (curr_mac_disk.total_time_ns > prev_mac_disk_time_ns_) {
                    const double delta_ms =
                        static_cast<double>(curr_mac_disk.total_time_ns - prev_mac_disk_time_ns_) /
                        1e6;
                    const double pct = (delta_ms / (elapsed_sec * 1000.0)) * 100.0;
                    sample.disk_usage_percent = std::clamp(pct, 0.0, 100.0);
                } else if (curr_mac_disk.total_bytes > prev_mac_disk_bytes_) {
                    const double bytes_per_sec =
                        static_cast<double>(curr_mac_disk.total_bytes - prev_mac_disk_bytes_) /
                        elapsed_sec;
                    constexpr double kRefBandwidthBytesPerSec = 100.0 * 1024.0 * 1024.0;
                    sample.disk_usage_percent =
                        std::clamp((bytes_per_sec / kRefBandwidthBytesPerSec) * 100.0, 0.0, 100.0);
                }
            }
            prev_mac_disk_bytes_ = curr_mac_disk.total_bytes;
            prev_mac_disk_time_ns_ = curr_mac_disk.total_time_ns;
            has_prev_mac_disk_ = true;
        }
    }
#else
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
#endif

    return sample;
}

}  // namespace tm_linux
