#include "telemetry/hwmon_monitor.h"
#include "telemetry/net_details.h"
#include "telemetry/net_monitor.h"
#include "telemetry/process_net_monitor.h"
#include "telemetry/sys_monitor.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void AssertTrue(bool cond, const std::string& msg) {
    if (!cond) {
        throw std::runtime_error("ASSERT FAILED: " + msg);
    }
}

void AssertNear(double actual, double expected, double eps, const std::string& msg) {
    if (std::fabs(actual - expected) > eps) {
        throw std::runtime_error("ASSERT NEAR FAILED: " + msg + " (actual=" +
                                 std::to_string(actual) + ", expected=" +
                                 std::to_string(expected) + ")");
    }
}

#ifndef __APPLE__
void WriteFile(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream ofs(path);
    ofs << content;
}
#endif

void TestNetMonitorParsingAndSpeed() {
    const std::string sample1 =
        "Inter-|   Receive                                                |  Transmit\n"
        " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
        "    lo: 100000     100    0    0    0     0          0         0   100000     100    0    0    0     0       0          0\n"
        "  eth0: 500000     500    0    0    0     0          0         0   200000     200    0    0    0     0       0          0\n"
        " wlan0: 100000     100    0    0    0     0          0         0    50000      50    0    0    0     0       0          0\n";

    const std::string sample2 =
        "Inter-|   Receive                                                |  Transmit\n"
        " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
        "    lo: 999999     999    0    0    0     0          0         0   999999     999    0    0    0     0       0          0\n"
        "  eth0: 520480     520    0    0    0     0          0         0   210240     210    0    0    0     0       0          0\n"
        " wlan0: 110240     110    0    0    0     0          0         0    55120      55    0    0    0     0       0          0\n";

    const auto c1 = tm_linux::NetMonitor::ParseProcNetDev(sample1);
    AssertTrue(c1.size() == 3, "expected 3 interfaces");
    AssertTrue(c1[0].name == "lo" && c1[0].is_loopback, "lo must be flagged loopback");
    AssertTrue(c1[1].name == "eth0" && c1[1].rx_bytes == 500000 && c1[1].tx_bytes == 200000,
               "eth0 counters mismatch");

    tm_linux::NetMonitor mon;
    const auto s1 = mon.UpdateFromCounters(c1, 1.0, "auto");
    AssertNear(s1.rx_bytes_per_sec, 0.0, 1e-6, "first sample rx speed must be 0");
    AssertNear(s1.tx_bytes_per_sec, 0.0, 1e-6, "first sample tx speed must be 0");

    const auto c2 = tm_linux::NetMonitor::ParseProcNetDev(sample2);
    const auto s2 = mon.UpdateFromCounters(c2, 2.0, "auto");
    // eth0 delta: rx=20480, tx=10240; wlan0 delta: rx=10240, tx=5120; lo excluded.
    AssertTrue(s2.delta_rx_bytes == 30720, "aggregate delta_rx mismatch");
    AssertTrue(s2.delta_tx_bytes == 15360, "aggregate delta_tx mismatch");
    AssertNear(s2.rx_bytes_per_sec, 15360.0, 1e-6, "aggregate rx/s mismatch");
    AssertNear(s2.tx_bytes_per_sec, 7680.0, 1e-6, "aggregate tx/s mismatch");

    // Specific interface mode
    tm_linux::NetMonitor mon_eth0;
    mon_eth0.UpdateFromCounters(c1, 1.0, "eth0");
    const auto s_eth = mon_eth0.UpdateFromCounters(c2, 1.0, "eth0");
    AssertNear(s_eth.rx_bytes_per_sec, 20480.0, 1e-6, "eth0 rx/s mismatch");
    AssertNear(s_eth.tx_bytes_per_sec, 10240.0, 1e-6, "eth0 tx/s mismatch");
}

void TestSysMonitorParsing() {
    const auto cpu1 = tm_linux::SysMonitor::ParseProcStat(
        "cpu  1000 0 500 8500 0 0 0 0 0 0\ncpu0 500 0 250 4250 0 0 0 0 0 0\n");
    const auto cpu2 = tm_linux::SysMonitor::ParseProcStat(
        "cpu  1200 0 600 9200 0 0 0 0 0 0\n");
    // total delta = 1000, busy delta = 300 => 30%
    AssertNear(tm_linux::SysMonitor::ComputeCpuPercent(cpu1, cpu2), 30.0, 1e-6,
               "CPU usage percent mismatch");

    const auto mem = tm_linux::SysMonitor::ParseProcMeminfo(
        "MemTotal:       16000000 kB\n"
        "MemFree:         2000000 kB\n"
        "MemAvailable:    4000000 kB\n");
    AssertTrue(mem.valid, "meminfo must be valid");
    AssertTrue(mem.used_kib == 12000000, "used_kib mismatch");
    AssertNear(mem.usage_percent, 75.0, 1e-6, "memory usage percent mismatch");

    const double mhz = tm_linux::SysMonitor::ParseProcCpuinfoMhz(
        "processor\t: 0\ncpu MHz\t\t: 2400.000\n\nprocessor\t: 1\ncpu MHz\t\t: 3600.000\n");
    AssertNear(mhz, 3000.0, 1e-6, "average CPU MHz mismatch");

    const auto d1 = tm_linux::SysMonitor::ParseProcDiskstats(
        "   8       0 sda 10 0 100 50 20 0 200 80 0 1000 130\n"
        "   8       1 sda1 10 0 100 50 20 0 200 80 0 9999 130\n"
        " 259       0 nvme0n1 10 0 100 50 20 0 200 80 0 500 130\n"
        " 259       1 nvme0n1p1 10 0 100 50 20 0 200 80 0 8888 130\n");
    const auto d2 = tm_linux::SysMonitor::ParseProcDiskstats(
        "   8       0 sda 10 0 100 50 20 0 200 80 0 1250 130\n"
        " 259       0 nvme0n1 10 0 100 50 20 0 200 80 0 750 130\n");
    // delta = (1250-1000) + (750-500) = 500ms over 1.0s => 50%
    AssertTrue(d1.io_time_ms == 1500, "diskstats must exclude partitions");
    AssertNear(tm_linux::SysMonitor::ComputeDiskPercent(d1, d2, 1.0), 50.0, 1e-6,
               "disk usage percent mismatch");
}

void TestHwmonSyntheticFixtures() {
#ifdef __APPLE__
    tm_linux::HwmonMonitor hwmon("", /*enable_nvml=*/false);
    (void)hwmon.Sample();
#else
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "tm_test_hwmon_fixture";
    std::error_code ec;
    fs::remove_all(root, ec);

    WriteFile(root / "hwmon0" / "name", "coretemp\n");
    WriteFile(root / "hwmon0" / "temp1_label", "Package id 0\n");
    WriteFile(root / "hwmon0" / "temp1_input", "52500\n");

    WriteFile(root / "hwmon1" / "name", "amdgpu\n");
    WriteFile(root / "hwmon1" / "temp1_label", "edge\n");
    WriteFile(root / "hwmon1" / "temp1_input", "61000\n");

    WriteFile(root / "hwmon2" / "name", "nvme\n");
    WriteFile(root / "hwmon2" / "temp1_label", "Composite\n");
    WriteFile(root / "hwmon2" / "temp1_input", "43200\n");

    WriteFile(root / "hwmon3" / "name", "acpitz\n");
    WriteFile(root / "hwmon3" / "temp1_input", "38000\n");

    tm_linux::HwmonMonitor hwmon(root.string(), /*enable_nvml=*/false);
    const auto sample = hwmon.Sample();

    AssertTrue(sample.all_temps.size() == 4, "expected 4 synthetic hwmon readings");
    AssertTrue(sample.cpu_temp_c.has_value(), "expected cpu_temp_c");
    AssertNear(*sample.cpu_temp_c, 52.5, 1e-6, "cpu temp mismatch");
    AssertTrue(sample.gpu_temp_c.has_value(), "expected gpu_temp_c");
    AssertNear(*sample.gpu_temp_c, 61.0, 1e-6, "gpu temp mismatch");
    AssertTrue(sample.hdd_temp_c.has_value(), "expected hdd_temp_c");
    AssertNear(*sample.hdd_temp_c, 43.2, 1e-6, "hdd temp mismatch");
    AssertTrue(sample.mainboard_temp_c.has_value(), "expected mainboard_temp_c");
    AssertNear(*sample.mainboard_temp_c, 38.0, 1e-6, "mainboard temp mismatch");

    fs::remove_all(root, ec);
#endif
}

void TestLiveProcReadSmoke() {
    tm_linux::NetMonitor net;
    (void)net.Sample(1.0, "auto");
    tm_linux::SysMonitor sys;
    const auto s = sys.Sample(1.0);
    AssertTrue(s.memory.valid && s.memory.total_kib > 0, "live memory telemetry read failed");
}

void TestNetDetailsParsing() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "tm_test_sys_net";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "eth0" / "statistics");

    auto write_txt = [](const fs::path& p, const std::string& v) {
        std::ofstream ofs(p);
        ofs << v << "\n";
    };
    write_txt(root / "eth0" / "operstate", "up");
    write_txt(root / "eth0" / "address", "aa:bb:cc:dd:ee:ff");
    write_txt(root / "eth0" / "mtu", "1500");
    write_txt(root / "eth0" / "speed", "1000");
    write_txt(root / "eth0" / "statistics" / "rx_bytes", "123456");
    write_txt(root / "eth0" / "statistics" / "tx_bytes", "654321");
    write_txt(root / "eth0" / "statistics" / "rx_packets", "100");
    write_txt(root / "eth0" / "statistics" / "tx_packets", "200");

    tm_linux::InterfaceDetails d;
    AssertTrue(tm_linux::ReadInterfaceSysfsDetails(root, "eth0", d),
               "ReadInterfaceSysfsDetails failed");
    AssertTrue(d.operstate == "up", "operstate mismatch");
    AssertTrue(d.mac_address == "aa:bb:cc:dd:ee:ff", "mac mismatch");
    AssertTrue(d.mtu == 1500, "mtu mismatch");
    AssertTrue(d.link_speed_mbps == 1000, "link speed mismatch");
    AssertTrue(d.rx_bytes == 123456 && d.tx_bytes == 654321, "byte counters mismatch");
    AssertTrue(d.rx_packets == 100 && d.tx_packets == 200, "packet counters mismatch");

    fs::remove_all(root, ec);
}

void TestProcessNetMonitorAggregationAndDeltas() {
    uint64_t parsed_inode = 0;
    AssertTrue(tm_linux::ProcessNetMonitor::ParseSocketInodeLink("socket:[98765]", parsed_inode) &&
                   parsed_inode == 98765,
               "ParseSocketInodeLink valid socket failed");
    AssertTrue(!tm_linux::ProcessNetMonitor::ParseSocketInodeLink("pipe:[123]", parsed_inode),
               "ParseSocketInodeLink should reject pipe");
    AssertTrue(!tm_linux::ProcessNetMonitor::ParseSocketInodeLink("socket:[abc]", parsed_inode),
               "ParseSocketInodeLink should reject non-digits");

    tm_linux::ProcessNetMonitor mon(/*include_loopback=*/false);
    std::unordered_map<uint64_t, tm_linux::SocketOwner> owners = {
        {101, {1001, "chrome"}},
        {102, {1002, "chrome"}},
        {201, {2001, "slack"}},
        {301, {3001, "local-ipc"}},
    };

    // Baseline tick: speeds must be 0, totals 0, loopback excluded.
    std::vector<tm_linux::SocketTrafficRecord> tick1 = {
        {101, 1000, 10000, 2000, false},
        {102, 1000, 5000, 1000, false},
        {201, 1000, 8000, 4000, false},
        {301, 1000, 999999, 999999, true},
    };
    const auto s1 = mon.UpdateFromSockets(tick1, owners, 1.0);
    AssertTrue(!s1.has_active_app, "first sample must not report active app");
    AssertTrue(s1.apps.size() == 2, "loopback app must be filtered out");

    // Second tick (2 seconds elapsed):
    // chrome: socket 101 +4000 rx / +1000 tx, socket 102 +2000 rx / +1000 tx => 6000 rx, 2000 tx => 3000 B/s rx, 1000 B/s tx
    // slack:  socket 201 +1000 rx / +500 tx => 500 B/s rx, 250 B/s tx
    // brand new socket 401 owned by curl: 2000 rx / 400 tx => counted as delta!
    owners[401] = {4001, "curl"};
    std::vector<tm_linux::SocketTrafficRecord> tick2 = {
        {101, 1000, 14000, 3000, false},
        {102, 1000, 7000, 2000, false},
        {201, 1000, 9000, 4500, false},
        {401, 1000, 2000, 400, false},
        {301, 1000, 1999999, 1999999, true},
    };
    const auto s2 = mon.UpdateFromSockets(tick2, owners, 2.0);
    AssertTrue(s2.has_active_app, "second sample should have active top app");
    AssertTrue(s2.top_app.app_name == "chrome", "chrome should be top active app");
    AssertNear(s2.top_app.rx_bytes_per_sec, 3000.0, 1e-6, "chrome rx/s mismatch");
    AssertNear(s2.top_app.tx_bytes_per_sec, 1000.0, 1e-6, "chrome tx/s mismatch");
    AssertTrue(s2.top_app.total_rx_bytes == 6000 && s2.top_app.total_tx_bytes == 2000,
               "chrome cumulative totals mismatch");
    AssertTrue(s2.top_app.active_connections == 2, "chrome active connections mismatch");
    AssertTrue(s2.top_app.pids.size() == 2, "chrome pid aggregation mismatch");

    // Verify ResetTotals clears cumulative bytes while keeping baselines.
    mon.ResetTotals();
    const auto s3 = mon.UpdateFromSockets(tick2, owners, 1.0);
    AssertTrue(!s3.has_active_app, "unchanged counters should report no active app");
    for (const auto& a : s3.apps) {
        AssertTrue(a.total_rx_bytes == 0 && a.total_tx_bytes == 0,
                   "ResetTotals must zero cumulative totals");
    }

    // Smoke test live NETLINK_SOCK_DIAG sampling (must not crash without root).
    tm_linux::ProcessNetMonitor live_mon;
    (void)live_mon.Sample(1.0);
}

}  // namespace

int main() {
    try {
        TestNetMonitorParsingAndSpeed();
        TestSysMonitorParsing();
        TestHwmonSyntheticFixtures();
        TestLiveProcReadSmoke();
        TestNetDetailsParsing();
        TestProcessNetMonitorAggregationAndDeltas();
        std::cout << "All telemetry tests passed!\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << "\n";
        return 1;
    }
}
