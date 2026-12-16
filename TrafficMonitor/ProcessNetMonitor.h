#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct WinAppNetworkUsage
{
    std::string app_name;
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

struct WinProcessTrafficSnapshot
{
    std::vector<WinAppNetworkUsage> apps;
    bool has_active_app = false;
    WinAppNetworkUsage top_app;
};

class CProcessNetMonitor
{
public:
    explicit CProcessNetMonitor(bool include_loopback = false);
    ~CProcessNetMonitor() = default;

    // Polls active TCPv4/TCPv6 connections via IP Helper EStats and returns per-app deltas and speeds.
    WinProcessTrafficSnapshot Sample(double elapsed_sec);

    void ResetTotals();
    void SetIncludeLoopback(bool include_loopback) { m_include_loopback = include_loopback; }
    bool IncludeLoopback() const { return m_include_loopback; }

private:
    struct ConnCounters
    {
        uint64_t bytes_rx = 0;
        uint64_t bytes_tx = 0;
        bool estats_enabled = false;
    };

    struct AppTotals
    {
        uint64_t total_rx_bytes = 0;
        uint64_t total_tx_bytes = 0;
    };

    std::string ResolveProcessName(uint32_t pid);

    bool m_include_loopback = false;
    bool m_has_previous = false;
    std::unordered_map<std::string, ConnCounters> m_prev_conns;
    std::unordered_map<uint32_t, std::string> m_pid_name_cache;
    std::unordered_map<std::string, AppTotals> m_app_totals;
};
