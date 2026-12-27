#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Chooses which firmware slot the M9 starts from.
#
# Usage: bash tools/select-slot.sh 1     start from app1 (this project)
#        bash tools/select-slot.sh 0     start from app0 (MeshCore)

set -euo pipefail

source "$(dirname "$0")/common.sh"
SLOT="${1:-}"

if [ "$SLOT" != "0" ] && [ "$SLOT" != "1" ]; then
    echo "Usage: bash tools/select-slot.sh 0|1" >&2
    exit 1
fi

if [ -z "${IDF_PATH:-}" ]; then
    echo "IDF_PATH is not set. Activate ESP-IDF in this terminal first." >&2
    exit 1
fi

python "$IDF_PATH/components/app_update/otatool.py" \
    --port "$PORT" --baud 115200 \
    switch_ota_partition --slot "$SLOT"
