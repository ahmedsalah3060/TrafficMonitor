#include "telemetry/hwmon_monitor.h"

#ifndef __APPLE__
#include <dlfcn.h>
#endif

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace tm_linux {

namespace {

std::string Trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string ReadFirstLine(const std::filesystem::path& p) {
    std::ifstream ifs(p);
    if (!ifs.is_open()) {
        return {};
    }
    std::string line;
    std::getline(ifs, line);
    return Trim(line);
}

bool ContainsAny(const std::string& haystack, const std::vector<std::string>& needles) {
    for (const auto& n : needles) {
        if (haystack.find(n) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

#ifdef __APPLE__
struct HwmonMonitor::NvmlState {};
#else
struct HwmonMonitor::NvmlState {
    struct Utilization {
        unsigned int gpu;
        unsigned int memory;
    };

    using InitFn = int (*)();
    using ShutdownFn = int (*)();
    using GetHandleFn = int (*)(unsigned int, void**);
    using GetTempFn = int (*)(void*, unsigned int, unsigned int*);
    using GetUtilFn = int (*)(void*, Utilization*);

    void* lib = nullptr;
    InitFn init_fn = nullptr;
    ShutdownFn shutdown_fn = nullptr;
    GetHandleFn get_handle_fn = nullptr;
    GetTempFn get_temp_fn = nullptr;
    GetUtilFn get_util_fn = nullptr;
    bool initialized = false;

    NvmlState() {
        lib = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (!lib) {
            return;
        }
        init_fn = reinterpret_cast<InitFn>(dlsym(lib, "nvmlInit_v2"));
        if (!init_fn) {
            init_fn = reinterpret_cast<InitFn>(dlsym(lib, "nvmlInit"));
        }
        shutdown_fn = reinterpret_cast<ShutdownFn>(dlsym(lib, "nvmlShutdown"));
        get_handle_fn =
            reinterpret_cast<GetHandleFn>(dlsym(lib, "nvmlDeviceGetHandleByIndex_v2"));
        if (!get_handle_fn) {
            get_handle_fn =
                reinterpret_cast<GetHandleFn>(dlsym(lib, "nvmlDeviceGetHandleByIndex"));
        }
        get_temp_fn = reinterpret_cast<GetTempFn>(dlsym(lib, "nvmlDeviceGetTemperature"));
        get_util_fn = reinterpret_cast<GetUtilFn>(dlsym(lib, "nvmlDeviceGetUtilizationRates"));

        if (init_fn && shutdown_fn && get_handle_fn && get_temp_fn && get_util_fn) {
            if (init_fn() == 0) {
                initialized = true;
            }
        }
    }

    ~NvmlState() {
        if (initialized && shutdown_fn) {
            shutdown_fn();
        }
        if (lib) {
            dlclose(lib);
        }
    }

    void Query(std::optional<double>& gpu_temp_c, std::optional<double>& gpu_usage_pct) const {
        if (!initialized) {
            return;
        }
        void* device = nullptr;
        if (get_handle_fn(0, &device) != 0 || device == nullptr) {
            return;
        }
        unsigned int temp = 0;
        // NVML_TEMPERATURE_GPU == 0
        if (get_temp_fn(device, 0, &temp) == 0) {
            gpu_temp_c = static_cast<double>(temp);
        }
        Utilization util{};
        if (get_util_fn(device, &util) == 0) {
            gpu_usage_pct = static_cast<double>(util.gpu);
        }
    }
};
#endif

HwmonMonitor::HwmonMonitor(std::string hwmon_root, bool enable_nvml)
    : hwmon_root_(std::move(hwmon_root)) {
#ifdef __APPLE__
    (void)enable_nvml;
#else
    if (enable_nvml) {
        nvml_ = new NvmlState();
        if (!nvml_->initialized) {
            delete nvml_;
            nvml_ = nullptr;
        }
    }
#endif
}

HwmonMonitor::~HwmonMonitor() {
    delete nvml_;
}

std::vector<HwmonSensorReading> HwmonMonitor::ReadHwmonTemperatures(
    const std::string& hwmon_root) {
#ifdef __APPLE__
    if (hwmon_root == "/sys/class/hwmon") {
        return {};
    }
#endif
    namespace fs = std::filesystem;
    std::vector<HwmonSensorReading> readings;

    std::error_code ec;
    if (!fs::exists(hwmon_root, ec) || !fs::is_directory(hwmon_root, ec)) {
        return readings;
    }

    std::vector<fs::path> hwmon_dirs;
    for (const auto& entry : fs::directory_iterator(hwmon_root, ec)) {
        if (entry.is_directory(ec) || entry.is_symlink(ec)) {
            hwmon_dirs.push_back(entry.path());
        }
    }
    std::sort(hwmon_dirs.begin(), hwmon_dirs.end());

    for (const auto& dir : hwmon_dirs) {
        const std::string chip_name = ReadFirstLine(dir / "name");
        std::vector<fs::path> temp_files;
        for (const auto& file_entry : fs::directory_iterator(dir, ec)) {
            const std::string fname = file_entry.path().filename().string();
            if (fname.rfind("temp", 0) == 0 && fname.size() > 10 &&
                fname.substr(fname.size() - 6) == "_input") {
                temp_files.push_back(file_entry.path());
            }
        }
        std::sort(temp_files.begin(), temp_files.end());

        for (const auto& temp_file : temp_files) {
            const std::string raw = ReadFirstLine(temp_file);
            if (raw.empty()) {
                continue;
            }
            long long millideg = 0;
            try {
                millideg = std::stoll(raw);
            } catch (...) {
                continue;
            }
            const double celsius = static_cast<double>(millideg) / 1000.0;
            // Filter implausible disconnected sensor readings.
            if (celsius < -40.0 || celsius > 150.0) {
                continue;
            }
            std::string label_file = temp_file.filename().string();
            label_file.replace(label_file.size() - 6, 6, "_label");
            std::string label = ReadFirstLine(dir / label_file);
            if (label.empty()) {
                label = temp_file.filename().string();
            }

            HwmonSensorReading reading;
            reading.chip_name = chip_name;
            reading.label = std::move(label);
            reading.temp_celsius = celsius;
            readings.push_back(std::move(reading));
        }
    }

    return readings;
}

HardwareSample HwmonMonitor::Sample() const {
    HardwareSample sample;
    sample.all_temps = ReadHwmonTemperatures(hwmon_root_);

    for (const auto& r : sample.all_temps) {
        const std::string chip = ToLower(r.chip_name);
        const std::string label = ToLower(r.label);

        if (!sample.cpu_temp_c &&
            (ContainsAny(chip, {"coretemp", "k10temp", "zenpower", "cpu_thermal"}) ||
             ContainsAny(label, {"package", "tctl", "tdie", "cpu"}))) {
            sample.cpu_temp_c = r.temp_celsius;
        } else if (!sample.gpu_temp_c &&
                   (ContainsAny(chip, {"amdgpu", "nouveau", "radeon", "i915", "xe"}) ||
                    ContainsAny(label, {"gpu", "edge", "junction"}))) {
            sample.gpu_temp_c = r.temp_celsius;
        } else if (!sample.hdd_temp_c &&
                   (ContainsAny(chip, {"nvme", "drivetemp", "sata"}) ||
                    ContainsAny(label, {"composite", "nvme", "hdd", "ssd"}))) {
            sample.hdd_temp_c = r.temp_celsius;
        } else if (!sample.mainboard_temp_c &&
                   (ContainsAny(chip, {"acpitz", "nct", "it87", "asus", "gigabyte", "dell_smm",
                                       "thinkpad"}) ||
                    ContainsAny(label, {"systin", "motherboard", "board", "ambient"}))) {
            sample.mainboard_temp_c = r.temp_celsius;
        }
    }

#ifndef __APPLE__
    if (nvml_) {
        nvml_->Query(sample.gpu_temp_c, sample.gpu_usage_percent);
    }
#endif

    return sample;
}

}  // namespace tm_linux
