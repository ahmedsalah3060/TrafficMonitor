#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace tm_linux {

struct SocketOwner {
    int pid = -1;
    std::string app_name;
};

struct SocketTrafficRecord {
    uint64_t inode = 0;
    uint32_t uid = 0;
    uint64_t bytes_rx = 0;
    uint64_t bytes_tx = 0;
    bool is_loopback = false;
};

struct AppNetworkUsage {
    std::string app_name;
    std::vector<int> pids;
    double rx_bytes_per_sec = 0.0;
    double tx_bytes_per_sec = 0.0;
    uint64_t delta_rx_bytes = 0;
    uint64_t delta_tx_bytes = 0;
    uint64_t total_rx_bytes = 0;
    uint64_t total_tx_bytes = 0;
    int active_connections = 0;

    double TotalBytesPerSec() const { return rx_bytes_per_sec + tx_bytes_per_sec; }
    uint64_t TotalBytes() const { return total_rx_bytes + total_tx_bytes; }
};

struct ProcessTrafficSnapshot {
    std::vector<AppNetworkUsage> apps;
    bool has_active_app = false;
    AppNetworkUsage top_app;
    double total_tracked_rx_bps = 0.0;
    double total_tracked_tx_bps = 0.0;
};

class ProcessNetMonitor {
public:
    explicit ProcessNetMonitor(bool include_loopback = false,
                               std::string proc_root = "/proc");

    // Queries live TCP sockets via NETLINK_SOCK_DIAG and maps socket inodes to processes.
    ProcessTrafficSnapshot Sample(double elapsed_sec);

    // Deterministic helper for unit tests without kernel/filesystem I/O.
    ProcessTrafficSnapshot UpdateFromSockets(
        const std::vector<SocketTrafficRecord>& sockets,
        const std::unordered_map<uint64_t, SocketOwner>& inode_owners,
        double elapsed_sec);

    // Clears accumulated session totals per application (keeps socket baselines).
    void ResetTotals();

    void SetIncludeLoopback(bool include_loopback) { include_loopback_ = include_loopback; }
    bool IncludeLoopback() const { return include_loopback_; }

    // Parses a /proc/<pid>/fd symlink target such as "socket:[12345]".
    static bool ParseSocketInodeLink(const std::string& target, uint64_t& inode_out);

private:
    struct PrevSocketCounters {
        uint64_t bytes_rx = 0;
        uint64_t bytes_tx = 0;
    };

    struct AppTotals {
        uint64_t total_rx_bytes = 0;
        uint64_t total_tx_bytes = 0;
    };

#ifdef __linux__
    std::vector<SocketTrafficRecord> QueryKernelTcpSockets() const;
    void QueryFamilySockets(int fd, int family, uint32_t seq,
                            std::vector<SocketTrafficRecord>& out) const;
    void RefreshInodeCache(const std::vector<SocketTrafficRecord>& sockets);
    std::unordered_map<uint64_t, SocketOwner> ScanProcInodes() const;
    std::string ReadProcessName(int pid) const;
#endif

    bool include_loopback_ = false;
#ifdef __linux__
    std::string proc_root_;
#endif
    bool has_previous_ = false;
    std::unordered_map<uint64_t, PrevSocketCounters> prev_sockets_;
#ifdef __linux__
    std::unordered_map<uint64_t, SocketOwner> inode_cache_;
#endif
    std::unordered_map<std::string, AppTotals> app_totals_;
};

}  // namespace tm_linux
