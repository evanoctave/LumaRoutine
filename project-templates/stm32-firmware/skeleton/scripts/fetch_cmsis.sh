#!/usr/bin/env bash
# Put the CMSIS headers this project needs into $CMSIS_DIR (default: third_party/cmsis).
# Sources are the official repositories, at fixed tags; every file is also pinned by SHA-256.
# A file that is already present with the right checksum is not downloaded again.
# To update: change the tags and checksums together and review the upstream diff.
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
dest=${CMSIS_DIR:-$root/third_party/cmsis}
DEVICE=https://raw.githubusercontent.com/STMicroelectronics/cmsis-device-f4/v2.6.10
CORE=https://raw.githubusercontent.com/ARM-software/CMSIS_5/5.9.0
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT

sha() {
    if command -v sha256sum >/dev/null; then
        sha256sum "$1"
    else
        shasum -a 256 "$1"
    fi | cut -d' ' -f1
}

fetch() { # checksum url relative-path
    local file="$dest/$3"
    if [ -f "$file" ]; then
        [ "$(sha "$file")" = "$1" ] && return 0
        echo "fetch_cmsis: $file exists but is not the pinned version; not overwriting" >&2
        return 1
    fi
    curl --fail --silent --show-error --location --output "$tmp" "$2"
    if [ "$(sha "$tmp")" != "$1" ]; then
        echo "fetch_cmsis: checksum mismatch for $2" >&2
        return 1
    fi
    mkdir -p "$(dirname "$file")"
    cp "$tmp" "$file"
    echo "fetched $3"
}

fetch 13a76b267fceb37400f14d42a4c4ed3189e34b9cfb059c1c70b0419fda4dfb35 \
    "$DEVICE/Include/stm32f4xx.h" device-stm32f4/stm32f4xx.h
fetch 9512b625abc0ee334184dd6fe6426eee039577d9a42c74b3c6d6d02913982bf0 \
    "$DEVICE/Include/stm32f446xx.h" device-stm32f4/stm32f446xx.h
fetch 02c067d5a135f540c03215dc834b1e60a97bbd4e55bfd3994b0c82a15ea3012a \
    "$DEVICE/Include/system_stm32f4xx.h" device-stm32f4/system_stm32f4xx.h
fetch dadb755f51d36614173b28c5790cb4a991e8f4cc822e5b634fd66a4f4145824d \
    "$DEVICE/LICENSE.md" device-stm32f4/LICENSE.md
fetch f5b63d52dd1557b15ca414cb59c264f595a7b5669db2a5878dffe22f4caedc8c \
    "$CORE/CMSIS/Core/Include/core_cm4.h" core/core_cm4.h
fetch b51963d271c1571ca3463654c76aa7ea50c4eac5d0a2710df10414ac64d9e0f8 \
    "$CORE/CMSIS/Core/Include/cmsis_compiler.h" core/cmsis_compiler.h
fetch 43bfd1fe69fbbc2ca70aaf7d43cc3e20f16e0c7f66e1bdef9b51af6dc14b2617 \
    "$CORE/CMSIS/Core/Include/cmsis_gcc.h" core/cmsis_gcc.h
fetch 184c19fd3ee73632edf35a0b4d49cd48be75fbf49e6ccb19d9db05fa83bea4b3 \
    "$CORE/CMSIS/Core/Include/cmsis_version.h" core/cmsis_version.h
fetch 29206b52ee02290ed6f5a5415ebd4187de802cf176d9b3cb844390d8e5571372 \
    "$CORE/CMSIS/Core/Include/mpu_armv7.h" core/mpu_armv7.h
fetch b40930bbcf80744c86c46a12bc9da056641d722716c378f5659b9e555ef833e1 \
    "$CORE/LICENSE.txt" core/LICENSE.txt

echo "CMSIS headers ready in $dest"
