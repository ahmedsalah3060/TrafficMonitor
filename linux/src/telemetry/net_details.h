#pragma once

#include <cstdint>
#ifndef Q_MOC_RUN
#include <filesystem>
#endif
#include <string>
#include <vector>

namespace tm_linux {

struct InterfaceDetails {
    std::string name;
    std::string operstate;
    std::string mac_address;
    std::vector<std::string> ipv4_addresses;
    std::vector<std::string> ipv6_addresses;
    int mtu = 0;
    int link_speed_mbps = -1;  // -1 if unavailable
    uint64_t rx_bytes = 0;
    uint64_t tx_bytes = 0;
    uint64_t rx_packets = 0;
    uint64_t tx_packets = 0;
    uint64_t rx_errors = 0;
    uint64_t tx_errors = 0;
};

// Reads details for a single interface from sys_net_root/<iface>/ (without getifaddrs).
bool ReadInterfaceSysfsDetails(const std::filesystem::path& sys_net_root,
                               const std::string& iface_name,
                               InterfaceDetails& out);

// Queries all live network interfaces combining getifaddrs() and /sys/class/net/.
std::vector<InterfaceDetails> QueryAllInterfaceDetails(
    const std::filesystem::path& sys_net_root = "/sys/class/net");

}  // namespace tm_linux
