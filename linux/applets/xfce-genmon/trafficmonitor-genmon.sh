#!/usr/bin/env bash
# TrafficMonitor XFCE / Kali Panel Generic Monitor (genmon) bridge
# Reads live formatted 2-row or 1-row taskbar markup from org.trafficmonitor.Daemon over D-Bus.
set -euo pipefail

if command -v dbus-send >/dev/null 2>&1; then
    OUT="$(dbus-send --session --print-reply=literal --reply-timeout=500 \
        --dest=org.trafficmonitor.Daemon \
        /org/trafficmonitor/Daemon \
        org.trafficmonitor.Daemon.GetGenmonOutput 2>/dev/null || true)"
    if [ -n "$OUT" ]; then
        # dbus-send --print-reply=literal prefixes leading spaces before the string
        OUT="${OUT#"${OUT%%[![:space:]]*}"}"
        printf '%s\n' "$OUT"
        exit 0
    fi
fi

# Fallback when TrafficMonitor daemon is not running: show compact clickable indicator
BIN_CMD="trafficmonitor"
if [ ! -x "$(command -v trafficmonitor 2>/dev/null || true)" ]; then
    SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
    if [ -x "${SCRIPT_DIR}/trafficmonitor" ]; then
        BIN_CMD="${SCRIPT_DIR}/trafficmonitor"
    fi
fi

printf '<txt><span size="small" alpha="65%%">↑ --\n↓ --</span></txt>\n'
printf '<tool>TrafficMonitor is not running (click to launch)</tool>\n'
printf '<txtclick>%s</txtclick>\n' "$BIN_CMD"
