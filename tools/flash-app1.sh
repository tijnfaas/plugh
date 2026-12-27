#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Writes the built firmware into slot app1 only.
# Bootloader, partition table, MeshCore (app0) and its data stay untouched.
#
# Usage: bash tools/flash-app1.sh        (run from the project folder)
#        PORT=/dev/cu.xxx bash tools/flash-app1.sh

set -euo pipefail

source "$(dirname "$0")/common.sh"
IMAGE="build/plugh.bin"
APP1_OFFSET=0x650000
APP1_SIZE=$((0x640000))

if [ ! -f "$IMAGE" ]; then
    echo "Not found: $IMAGE. Run 'idf.py build' in the project folder first." >&2
    exit 1
fi

image_size=$(wc -c < "$IMAGE")
if [ "$image_size" -gt "$APP1_SIZE" ]; then
    echo "Image is $image_size bytes; slot app1 holds $APP1_SIZE bytes." >&2
    exit 1
fi

python -m esptool --chip esp32s3 --port "$PORT" --baud 115200 \
    write_flash "$APP1_OFFSET" "$IMAGE"
