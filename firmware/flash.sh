#!/usr/bin/env bash
# Build one of the programs and flash it to the NUCLEO-F401RE.
#
#   ./flash.sh                  build + flash the default program (custom_program in platformio.ini)
#   ./flash.sh ultrasonic       build + flash src/ultrasonic/
#   ./flash.sh ultrasonic -m    ... then open the serial monitor (Ctrl+C to exit)
#   ./flash.sh blink --sim      build and run it in the Renode simulator instead of the board
#   ./flash.sh ble -m           build + flash the BLE test (its own Mbed OS 6 project in ble/)
#   ./flash.sh -l               list the programs
#
# Two kinds of program:
#   src/<name>/main.cpp     programs of this project (Mbed OS 5), selected by scripts/select_program.py
#   <name>/platformio.ini   a separate PlatformIO project in its own folder (ble/ uses Mbed OS 6)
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
        if [ "$d" != common ] && [ -f "src/$d/main.cpp" ]; then echo "$d"; fi
    done
    for d in */; do
        d=${d%/}
        if [ -f "$d/platformio.ini" ]; then echo "$d"; fi
    done
}

describe_programs() {
    for d in $(list_programs); do
        if [ -f "$d/platformio.ini" ]; then
            os="Mbed OS 5"
            grep -q 'framework-mbed *@ *6\.6' "$d/platformio.ini" && os="Mbed OS 6"
            echo "$d  ($os, separate project in $d/)"
        else
            echo "$d  (Mbed OS 5, src/$d/)"
        fi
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
        -l|--list)    describe_programs; exit 0 ;;
        -h|--help)    usage ;;
        -*)           usage ;;
        *)            [ -z "$program" ] || usage; program="$arg" ;;
    esac
done

project=()                      # extra pio arguments: -d <dir> for a separate project
build_dir=.pio/build/nucleo_f401re
if [ -n "$program" ]; then
    in_src=0; own_project=0
    [ -f "src/$program/main.cpp" ] && in_src=1
    [ -f "$program/platformio.ini" ] && own_project=1
    if [ $in_src -eq 1 ] && [ $own_project -eq 1 ]; then
        echo ">>> '$program' exists twice (src/$program/ and $program/). Rename one." >&2
        exit 2
    elif [ $own_project -eq 1 ]; then
        project=(-d "$program")
        build_dir="$program/.pio/build/nucleo_f401re"
    elif [ $in_src -eq 1 ]; then
        export PROGRAM="$program"   # read by scripts/select_program.py
    else
        echo ">>> No program '$program' (expected src/$program/main.cpp or $program/platformio.ini)." >&2
        usage
    fi
else
    program=$(sed -n 's/^custom_program *= *//p' platformio.ini)   # just for the messages
fi

if [ "$sim" -eq 1 ] && [ ${#project[@]} -gt 0 ]; then
    echo ">>> '$program' can't run in the simulator (Renode has no model of the BLE shield or external sensors)." >&2
    echo ">>> Flash it to the board instead: $0 $program -m" >&2
    exit 2
fi

# Build first, so a compile error stops here instead of flashing an old binary.
"$PIO" run "${project[@]}"

if [ "$sim" -eq 1 ]; then
    echo ">>> Starting the simulator (close the window to stop)."
    exec python3 sim/board_view.py
fi

if ! "$PIO" run "${project[@]}" -t upload; then
    echo
    echo ">>> ST-Link upload failed, trying the NODE_F401RE drive..."
    shopt -s nullglob
    drives=(/media/"$USER"/NODE_F401RE* /run/media/"$USER"/NODE_F401RE*)
    if [ ${#drives[@]} -eq 0 ]; then
        echo ">>> No NODE_F401RE drive found. Is the board plugged in with a data USB cable?" >&2
        exit 1
    fi
    cp "$build_dir/firmware.bin" "${drives[0]}/"
    sync
    echo ">>> Copied firmware.bin to ${drives[0]}"
fi

echo ">>> Done: flashed '$program'."

if [ "$monitor" -eq 1 ]; then
    exec "$PIO" device monitor "${project[@]}"
fi
