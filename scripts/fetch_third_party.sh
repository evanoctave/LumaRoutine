#!/usr/bin/env bash
# Fetch pinned third-party sources that Engineering OS uses but does not vendor.
# Safe to re-run. Nothing here is required for the textbook, knowledge base or host-side code;
# it is needed only for RTOS labs/templates that build against the FreeRTOS kernel.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TP="$ROOT/third_party"
mkdir -p "$TP"

fetch_git() {  # name url tag
    local name="$1" url="$2" tag="$3" dest="$TP/$1"
    if [ -d "$dest/.git" ]; then
        echo "ok      $name ($(git -C "$dest" describe --tags --always 2>/dev/null || echo present))"
        return 0
    fi
    echo "cloning $name @ $tag"
    git clone --quiet --depth 1 --branch "$tag" "$url" "$dest"
}

fetch_git freertos-kernel https://github.com/FreeRTOS/FreeRTOS-Kernel V11.1.0

echo "third_party is ready: $TP"
