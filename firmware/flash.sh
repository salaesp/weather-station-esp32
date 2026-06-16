#!/usr/bin/env bash
# flash.sh — build, autodetect the serial port, upload, and open the monitor.
#
# Usage:
#   ./flash.sh            # build + upload + monitor
#   ./flash.sh build      # build only
#   ./flash.sh monitor    # monitor only
#   ./flash.sh fs         # build + upload the LittleFS image (none needed by
#                         #   default — the web page is embedded in flash)
set -euo pipefail

cd "$(dirname "$0")"

detect_port() {
    # Linux: /dev/ttyACM*, macOS: /dev/cu.usbmodem*
    for p in /dev/ttyACM* /dev/cu.usbmodem*; do
        [ -e "$p" ] && { echo "$p"; return 0; }
    done
    return 1
}

PORT="${PORT:-$(detect_port || true)}"
if [ -z "${PORT:-}" ]; then
    echo "No serial port found (set PORT=/dev/... to override)." >&2
fi

case "${1:-all}" in
    build)   pio run ;;
    monitor) pio device monitor -p "$PORT" -b 115200 ;;
    fs)      pio run -t uploadfs --upload-port "$PORT" ;;
    *)
        pio run
        pio run -t upload --upload-port "$PORT"
        pio device monitor -p "$PORT" -b 115200
        ;;
esac
