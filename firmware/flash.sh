#!/usr/bin/env bash
# Build the firmware and flash it to the NUCLEO-F401RE.
#
#   ./flash.sh        build + flash
#   ./flash.sh -m     build + flash, then open the serial monitor (Ctrl+C to exit)
#
# Flashes over ST-Link. If that fails, copies firmware.bin onto the
# NODE_F401RE USB drive instead (the way Mbed Studio does it).
set -euo pipefail
cd "$(dirname "$0")"

# Use PlatformIO's own pio, not the broken /usr/bin/pio.
PIO="$HOME/.platformio/penv/bin/pio"
[ -x "$PIO" ] || PIO=pio

monitor=0
case "${1:-}" in
    -m|--monitor) monitor=1 ;;
    "") ;;
    *) echo "usage: $0 [-m|--monitor]" >&2; exit 2 ;;
esac

# Build first, so a compile error stops here instead of flashing an old binary.
"$PIO" run

if ! "$PIO" run -t upload; then
    echo
    echo ">>> ST-Link upload failed, trying the NODE_F401RE drive..."
    shopt -s nullglob
    drives=(/media/"$USER"/NODE_F401RE* /run/media/"$USER"/NODE_F401RE*)
    if [ ${#drives[@]} -eq 0 ]; then
        echo ">>> No NODE_F401RE drive found. Is the board plugged in with a data USB cable?" >&2
        exit 1
    fi
    cp .pio/build/nucleo_f401re/firmware.bin "${drives[0]}/"
    sync
    echo ">>> Copied firmware.bin to ${drives[0]}"
fi

echo ">>> Done: LD2 (green) should be blinking."

if [ "$monitor" -eq 1 ]; then
    exec "$PIO" device monitor
fi
