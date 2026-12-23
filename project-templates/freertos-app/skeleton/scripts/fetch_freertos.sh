#!/usr/bin/env bash
# Clone the official FreeRTOS kernel at a pinned release into third_party/.
# To upgrade: change TAG and COMMIT together. The commit for a tag is printed by
#   git ls-remote https://github.com/FreeRTOS/FreeRTOS-Kernel.git 'refs/tags/<tag>^{}'
set -euo pipefail

REPO="https://github.com/FreeRTOS/FreeRTOS-Kernel.git"
TAG="V11.3.3"
COMMIT="89592801dd8b73329a7583719b7e3567b50910e5"

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
dest="$root/third_party/FreeRTOS-Kernel"

if [ ! -d "$dest" ]; then
    mkdir -p "$root/third_party"
    git -c advice.detachedHead=false clone --depth 1 --branch "$TAG" "$REPO" "$dest"
fi

# A tag can be moved; the commit hash cannot. This also catches a stale or edited checkout.
actual="$(git -C "$dest" rev-parse HEAD)"
if [ "$actual" != "$COMMIT" ]; then
    echo "error: $dest is at $actual, expected $TAG ($COMMIT). Delete it and run again." >&2
    exit 1
fi
echo "FreeRTOS-Kernel $TAG ready in third_party/"
