#include "core/alert_engine.h"

#include <cmath>
#include <sstream>

namespace tm_linux {

bool AlertEngine::CanFire(const std::string& rule_id, int64_t now_epoch_sec, int cooldown_sec) {
    auto it = last_fired_.find(rule_id);
    if (it != last_fired_.end() && (now_epoch_sec - it->second) < cooldown_sec) {
        return false;
    }
    last_fired_[rule_id] = now_epoch_sec;
    return true;
}

void AlertEngine::ResetCooldowns() {
    last_fired_.clear();
}

std::vector<AlertEvent> AlertEngine::Evaluate(const AppConfig& config,
                                              const AlertMetrics& metrics,
                                              int64_t now_epoch_sec) {
    std::vector<AlertEvent> events;
    const int cooldown = std::max(10, config.alert_cooldown_seconds);

    // 1. Daily traffic limit
    if (config.alert_daily_traffic_enabled) {
        const uint64_t limit_kib = config.alert_daily_traffic_mib * 1024ULL;
        if (metrics.today_total_kib >= limit_kib &&
            CanFire("daily_traffic", now_epoch_sec, cooldown)) {
            std::ostringstream oss;
            oss << "Today's network traffic reached " << (metrics.today_total_kib / 1024ULL)
                << " MiB (limit: " << config.alert_daily_traffic_mib << " MiB).";
            events.push_back({"daily_traffic", "TrafficMonitor: Daily Traffic Limit", oss.str()});
        }
    }

    // 2. CPU temperature
    if (config.alert_cpu_temp_enabled && metrics.cpu_temp_c.has_value() &&
        *metrics.cpu_temp_c >= static_cast<double>(config.alert_cpu_temp_c) &&
        CanFire("cpu_temp", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "CPU temperature is " << static_cast<int>(std::round(*metrics.cpu_temp_c))
            << "°C (threshold: " << config.alert_cpu_temp_c << "°C).";
        events.push_back({"cpu_temp", "TrafficMonitor: High CPU Temperature", oss.str()});
    }

    // 3. GPU temperature
    if (config.alert_gpu_temp_enabled && metrics.gpu_temp_c.has_value() &&
        *metrics.gpu_temp_c >= static_cast<double>(config.alert_gpu_temp_c) &&
        CanFire("gpu_temp", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "GPU temperature is " << static_cast<int>(std::round(*metrics.gpu_temp_c))
            << "°C (threshold: " << config.alert_gpu_temp_c << "°C).";
        events.push_back({"gpu_temp", "TrafficMonitor: High GPU Temperature", oss.str()});
    }

    // 4. HDD temperature
    if (config.alert_hdd_temp_enabled && metrics.hdd_temp_c.has_value() &&
        *metrics.hdd_temp_c >= static_cast<double>(config.alert_hdd_temp_c) &&
        CanFire("hdd_temp", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "Drive temperature is " << static_cast<int>(std::round(*metrics.hdd_temp_c))
            << "°C (threshold: " << config.alert_hdd_temp_c << "°C).";
        events.push_back({"hdd_temp", "TrafficMonitor: High Drive Temperature", oss.str()});
    }

    // 5. Mainboard temperature
    if (config.alert_mainboard_temp_enabled && metrics.mainboard_temp_c.has_value() &&
        *metrics.mainboard_temp_c >= static_cast<double>(config.alert_mainboard_temp_c) &&
        CanFire("mainboard_temp", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "Mainboard temperature is "
            << static_cast<int>(std::round(*metrics.mainboard_temp_c))
            << "°C (threshold: " << config.alert_mainboard_temp_c << "°C).";
        events.push_back(
            {"mainboard_temp", "TrafficMonitor: High Mainboard Temperature", oss.str()});
    }

    // 6. CPU usage
    if (config.alert_cpu_usage_enabled &&
        metrics.cpu_usage_percent >= static_cast<double>(config.alert_cpu_usage_pct) &&
        CanFire("cpu_usage", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "CPU usage is " << static_cast<int>(std::round(metrics.cpu_usage_percent))
            << "% (threshold: " << config.alert_cpu_usage_pct << "%).";
        events.push_back({"cpu_usage", "TrafficMonitor: High CPU Usage", oss.str()});
    }

    // 7. Memory usage
    if (config.alert_mem_usage_enabled &&
        metrics.mem_usage_percent >= static_cast<double>(config.alert_mem_usage_pct) &&
        CanFire("mem_usage", now_epoch_sec, cooldown)) {
        std::ostringstream oss;
        oss << "Memory usage is " << static_cast<int>(std::round(metrics.mem_usage_percent))
            << "% (threshold: " << config.alert_mem_usage_pct << "%).";
        events.push_back({"mem_usage", "TrafficMonitor: High Memory Usage", oss.str()});
    }

    return events;
}

}  // namespace tm_linux
