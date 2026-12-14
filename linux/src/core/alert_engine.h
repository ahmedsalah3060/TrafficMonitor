#pragma once

#include "core/app_config.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tm_linux {

struct AlertMetrics {
    uint64_t today_total_kib = 0;
    double cpu_usage_percent = 0.0;
    double mem_usage_percent = 0.0;
    std::optional<double> cpu_temp_c;
    std::optional<double> gpu_temp_c;
    std::optional<double> hdd_temp_c;
    std::optional<double> mainboard_temp_c;
};

struct AlertEvent {
    std::string rule_id;
    std::string title;
    std::string body;
};

class AlertEngine {
public:
    // Evaluates all enabled alert rules against current metrics.
    // Enforces per-rule cooldown using now_epoch_sec so alerts do not spam.
    std::vector<AlertEvent> Evaluate(const AppConfig& config,
                                     const AlertMetrics& metrics,
                                     int64_t now_epoch_sec);

    void ResetCooldowns();

private:
    bool CanFire(const std::string& rule_id, int64_t now_epoch_sec, int cooldown_sec);

    std::map<std::string, int64_t> last_fired_;
};

}  // namespace tm_linux
