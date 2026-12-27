# SPDX-License-Identifier: GPL-3.0-or-later
#
# Shared by the scripts in this folder. Not meant to be run on its own.
#
# Sets PORT to the serial port of the M9:
#   - the value of the PORT environment variable, when given
#   - otherwise the only serial port of a CH34x USB chip that is connected

if [ -z "${PORT:-}" ]; then
    candidates=()
    for candidate in /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM*; do
        if [ -e "$candidate" ]; then
            candidates+=("$candidate")
        fi
    done

    if [ "${#candidates[@]}" -eq 0 ]; then
        echo "No serial port found. Connect the M9, or set PORT, for example:" >&2
        echo "  PORT=/dev/cu.wchusbserial110 bash $0" >&2
        exit 1
    fi
    if [ "${#candidates[@]}" -gt 1 ]; then
        echo "More than one serial port found: ${candidates[*]}" >&2
        echo "Choose one with PORT, for example: PORT=${candidates[0]} bash $0" >&2
        exit 1
    fi
    PORT="${candidates[0]}"
fi

echo "Using serial port $PORT"
