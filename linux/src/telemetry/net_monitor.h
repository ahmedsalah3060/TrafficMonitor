#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tm_linux {

struct NetInterfaceCounters {
    std::string name;
    uint64_t rx_bytes = 0;
    uint64_t tx_bytes = 0;
    bool is_loopback = false;
};

struct NetSpeedSample {
    std::string interface_name;
    double rx_bytes_per_sec = 0.0;
    double tx_bytes_per_sec = 0.0;
    uint64_t total_rx_bytes = 0;
    uint64_t total_tx_bytes = 0;
    uint64_t delta_rx_bytes = 0;
    uint64_t delta_tx_bytes = 0;
};

class NetMonitor {
public:
    explicit NetMonitor(std::string proc_net_dev_path = "/proc/net/dev");

    // Parses /proc/net/dev content directly (used by live polling and unit tests).
    static std::vector<NetInterfaceCounters> ParseProcNetDev(const std::string& content);

    // Reads counters from configured path.
    std::vector<NetInterfaceCounters> ReadCounters() const;

    // Lists active non-loopback IPv4/IPv6 addresses per interface via getifaddrs().
    static std::map<std::string, std::string> ListInterfaceAddresses();

    // Computes per-interface speed since previous Sample() call using elapsed_sec.
    // On the first call, speeds are 0.0 and baseline counters are recorded.
    // If target_interface is empty or "auto", aggregates all non-loopback interfaces.
    NetSpeedSample Sample(double elapsed_sec, const std::string& target_interface = "");

    // Pure helper for deterministic tests without filesystem I/O.
    NetSpeedSample UpdateFromCounters(const std::vector<NetInterfaceCounters>& counters,
                                      double elapsed_sec,
                                      const std::string& target_interface = "");

    std::vector<std::string> AvailableInterfaces() const;

private:
    std::string proc_net_dev_path_;
    bool has_previous_ = false;
    std::map<std::string, NetInterfaceCounters> prev_counters_;
};

}  // namespace tm_linux
