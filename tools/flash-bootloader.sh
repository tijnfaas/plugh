#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Replaces the second-stage bootloader with the dual-boot bootloader.
# Partition table, both firmware slots and MeshCore's data stay untouched.
#
# To undo: write the saved original back to offset 0x0, for example
#   python -m esptool --chip esp32s3 --port PORT --baud 115200 \
#       write_flash 0x0 your-saved-bootloader-and-partition-table.bin
#
# Usage: bash tools/flash-bootloader.sh        (run from the project folder)
#        PORT=/dev/cu.xxx bash tools/flash-bootloader.sh

set -euo pipefail

source "$(dirname "$0")/common.sh"
IMAGE="build/bootloader/bootloader.bin"
BOOTLOADER_OFFSET=0x0
# The partition table starts at 0x8000; the bootloader must end before it.
BOOTLOADER_MAX_SIZE=$((0x8000))

if [ ! -f "$IMAGE" ]; then
    echo "Not found: $IMAGE. Run 'idf.py build' in the project folder first." >&2
    exit 1
fi

image_size=$(wc -c < "$IMAGE")
if [ "$image_size" -gt "$BOOTLOADER_MAX_SIZE" ]; then
    echo "Bootloader is $image_size bytes; at most $BOOTLOADER_MAX_SIZE bytes fit." >&2
    exit 1
fi

python -m esptool --chip esp32s3 --port "$PORT" --baud 115200 \
    write_flash "$BOOTLOADER_OFFSET" "$IMAGE"
