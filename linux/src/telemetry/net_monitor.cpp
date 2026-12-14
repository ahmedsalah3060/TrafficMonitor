#include "telemetry/net_monitor.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <algorithm>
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

}  // namespace

NetMonitor::NetMonitor(std::string proc_net_dev_path)
    : proc_net_dev_path_(std::move(proc_net_dev_path)) {}

std::vector<NetInterfaceCounters> NetMonitor::ParseProcNetDev(const std::string& content) {
    std::vector<NetInterfaceCounters> result;
    std::istringstream iss(content);
    std::string line;
    int line_idx = 0;

    while (std::getline(iss, line)) {
        ++line_idx;
        if (line_idx <= 2) {
            continue;  // Skip two-line header.
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        std::string iface = Trim(line.substr(0, colon));
        if (iface.empty()) {
            continue;
        }
        std::istringstream values(line.substr(colon + 1));
        uint64_t rx_bytes = 0;
        uint64_t dummy = 0;
        uint64_t tx_bytes = 0;

        // /proc/net/dev columns after ':':
        // rx: bytes packets errs drop fifo frame compressed multicast (8 cols)
        // tx: bytes packets errs drop fifo colls carrier compressed (8 cols)
        if (!(values >> rx_bytes)) {
            continue;
        }
        bool ok = true;
        for (int i = 0; i < 7; ++i) {
            if (!(values >> dummy)) {
                ok = false;
                break;
            }
        }
        if (!ok || !(values >> tx_bytes)) {
            continue;
        }

        NetInterfaceCounters entry;
        entry.name = std::move(iface);
        entry.rx_bytes = rx_bytes;
        entry.tx_bytes = tx_bytes;
        entry.is_loopback = (entry.name == "lo");
        result.push_back(std::move(entry));
    }
    return result;
}

std::vector<NetInterfaceCounters> NetMonitor::ReadCounters() const {
    std::ifstream ifs(proc_net_dev_path_);
    if (!ifs.is_open()) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseProcNetDev(oss.str());
}

std::map<std::string, std::string> NetMonitor::ListInterfaceAddresses() {
    std::map<std::string, std::string> addresses;
    struct ifaddrs* ifaddr = nullptr;
    if (getifaddrs(&ifaddr) != 0 || ifaddr == nullptr) {
        return addresses;
    }

    for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr || ifa->ifa_name == nullptr) {
            continue;
        }
        if ((ifa->ifa_flags & IFF_LOOPBACK) != 0) {
            continue;
        }
        const int family = ifa->ifa_addr->sa_family;
        if (family == AF_INET) {
            char buf[INET_ADDRSTRLEN] = {};
            const auto* sin = reinterpret_cast<const struct sockaddr_in*>(ifa->ifa_addr);
            if (inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)) != nullptr) {
                addresses[ifa->ifa_name] = buf;
            }
        } else if (family == AF_INET6 && addresses.find(ifa->ifa_name) == addresses.end()) {
            char buf[INET6_ADDRSTRLEN] = {};
            const auto* sin6 = reinterpret_cast<const struct sockaddr_in6*>(ifa->ifa_addr);
            if (inet_ntop(AF_INET6, &sin6->sin6_addr, buf, sizeof(buf)) != nullptr) {
                addresses[ifa->ifa_name] = buf;
            }
        }
    }

    freeifaddrs(ifaddr);
    return addresses;
}

NetSpeedSample NetMonitor::UpdateFromCounters(const std::vector<NetInterfaceCounters>& counters,
                                              double elapsed_sec,
                                              const std::string& target_interface) {
    NetSpeedSample sample;
    const bool aggregate_all = target_interface.empty() || target_interface == "auto";
    sample.interface_name = aggregate_all ? "auto" : target_interface;

    std::map<std::string, NetInterfaceCounters> current;
    for (const auto& c : counters) {
        current[c.name] = c;
    }

    uint64_t total_rx = 0;
    uint64_t total_tx = 0;
    uint64_t delta_rx = 0;
    uint64_t delta_tx = 0;

    for (const auto& [name, c] : current) {
        if (aggregate_all) {
            if (c.is_loopback) {
                continue;
            }
        } else if (name != target_interface) {
            continue;
        }

        total_rx += c.rx_bytes;
        total_tx += c.tx_bytes;

        if (has_previous_) {
            const auto it = prev_counters_.find(name);
            if (it != prev_counters_.end()) {
                if (c.rx_bytes >= it->second.rx_bytes) {
                    delta_rx += (c.rx_bytes - it->second.rx_bytes);
                }
                if (c.tx_bytes >= it->second.tx_bytes) {
                    delta_tx += (c.tx_bytes - it->second.tx_bytes);
                }
            }
        }
    }

    sample.total_rx_bytes = total_rx;
    sample.total_tx_bytes = total_tx;
    sample.delta_rx_bytes = delta_rx;
    sample.delta_tx_bytes = delta_tx;

    if (has_previous_ && elapsed_sec > 0.0) {
        sample.rx_bytes_per_sec = static_cast<double>(delta_rx) / elapsed_sec;
        sample.tx_bytes_per_sec = static_cast<double>(delta_tx) / elapsed_sec;
    }

    prev_counters_ = std::move(current);
    has_previous_ = true;
    return sample;
}

NetSpeedSample NetMonitor::Sample(double elapsed_sec, const std::string& target_interface) {
    return UpdateFromCounters(ReadCounters(), elapsed_sec, target_interface);
}

std::vector<std::string> NetMonitor::AvailableInterfaces() const {
    std::vector<std::string> names;
    for (const auto& c : ReadCounters()) {
        if (!c.is_loopback) {
            names.push_back(c.name);
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

}  // namespace tm_linux
