#pragma once

#include <optional>
#include <string>
#include <vector>

namespace tm_linux {

struct HwmonSensorReading {
    std::string chip_name;
    std::string label;
    double temp_celsius = 0.0;
};

struct HardwareSample {
    std::optional<double> cpu_temp_c;
    std::optional<double> gpu_temp_c;
    std::optional<double> gpu_usage_percent;
    std::optional<double> hdd_temp_c;
    std::optional<double> mainboard_temp_c;
    std::vector<HwmonSensorReading> all_temps;
};

class HwmonMonitor {
public:
    explicit HwmonMonitor(std::string hwmon_root = "/sys/class/hwmon",
                          bool enable_nvml = true);
    ~HwmonMonitor();

    HwmonMonitor(const HwmonMonitor&) = delete;
    HwmonMonitor& operator=(const HwmonMonitor&) = delete;

    HardwareSample Sample() const;

    // Reads all valid temp*_input sensors under hwmon_root (unprivileged).
    static std::vector<HwmonSensorReading> ReadHwmonTemperatures(const std::string& hwmon_root);

private:
    struct NvmlState;

    std::string hwmon_root_;
    NvmlState* nvml_ = nullptr;
};

}  // namespace tm_linux
