#!/usr/bin/env bash
# TrafficMonitor XFCE Panel Generic Monitor (genmon) script
# Reads live metrics from org.trafficmonitor.Daemon over session D-Bus.
set -euo pipefail

if ! command -v gdbus >/dev/null 2>&1; then
    echo "<txt>TrafficMonitor (gdbus missing)</txt>"
    exit 0
fi

RAW="$(gdbus call --session \
    --dest org.trafficmonitor.Daemon \
    --object-path /org/trafficmonitor/Daemon \
    --method org.trafficmonitor.Daemon.GetSummary 2>/dev/null || true)"

if [ -z "$RAW" ]; then
    echo "<txt>TM: offline</txt>"
    echo "<tool>TrafficMonitor is not running</tool>"
    exit 0
fi

# Strip GVariant tuple wrapper ('...',)
TEXT="${RAW#(\'}"
TEXT="${TEXT%\',)}"
echo "<txt>${TEXT}</txt>"
echo "<tool>TrafficMonitor Live Telemetry</tool>"
