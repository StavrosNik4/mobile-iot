#!/usr/bin/env bash
# Build one of the programs in src/ and flash it to the NUCLEO-F401RE.
#
#   ./flash.sh                  build + flash the default program (custom_program in platformio.ini)
#   ./flash.sh ultrasonic       build + flash src/ultrasonic/
#   ./flash.sh ultrasonic -m    ... then open the serial monitor (Ctrl+C to exit)
#   ./flash.sh blink --sim      build and run it in the Renode simulator instead of the board
#   ./flash.sh -l               list the programs
#
# Flashes over ST-Link. If that fails, copies firmware.bin onto the
# NODE_F401RE USB drive instead (the way Mbed Studio does it).
set -euo pipefail
cd "$(dirname "$0")"

# Use PlatformIO's own pio, not the broken /usr/bin/pio.
PIO="$HOME/.platformio/penv/bin/pio"
[ -x "$PIO" ] || PIO=pio

list_programs() {
    for d in src/*/; do
        d=${d%/}; d=${d#src/}
        [ "$d" != common ] && [ -f "src/$d/main.cpp" ] && echo "$d"
    done
}

usage() {
    echo "usage: $0 [PROGRAM] [-m|--monitor] [-s|--sim] [-l|--list]" >&2
    echo "programs: $(list_programs | tr '\n' ' ')" >&2
    exit 2
}

monitor=0
sim=0
program=""
for arg in "$@"; do
    case "$arg" in
        -m|--monitor) monitor=1 ;;
        -s|--sim)     sim=1 ;;
        -l|--list)    list_programs; exit 0 ;;
        -h|--help)    usage ;;
        -*)           usage ;;
        *)            [ -z "$program" ] || usage; program="$arg" ;;
    esac
done

if [ -n "$program" ]; then
    if [ ! -f "src/$program/main.cpp" ]; then
        echo ">>> No program '$program' (expected src/$program/main.cpp)." >&2
        usage
    fi
    export PROGRAM="$program"   # read by scripts/select_program.py
else
    program=$(sed -n 's/^custom_program *= *//p' platformio.ini)   # just for the messages
fi

# Build first, so a compile error stops here instead of flashing an old binary.
"$PIO" run

if [ "$sim" -eq 1 ]; then
    echo ">>> Starting the simulator (close the window to stop)."
    exec python3 sim/board_view.py
fi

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

echo ">>> Done: flashed '$program'."

if [ "$monitor" -eq 1 ]; then
    exec "$PIO" device monitor
fi
