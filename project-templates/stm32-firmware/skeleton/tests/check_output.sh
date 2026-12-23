#!/usr/bin/env bash
# Usage: check_output.sh EXPECTED_FILE COMMAND [ARGS...]
# Passes when COMMAND exits 0 within the time limit and every line of EXPECTED_FILE appears,
# in full, in its output.
set -euo pipefail

expected=$1
shift
limit=$(command -v timeout || command -v gtimeout) || {
    echo "check_output: no timeout(1); on macOS install coreutils" >&2
    exit 2
}
out=$(mktemp)
trap 'rm -f "$out" "$out.lf"' EXIT

status=0
"$limit" "${QEMU_TIMEOUT:-20}" "$@" </dev/null >"$out" 2>&1 || status=$?
tr -d '\r' <"$out" >"$out.lf"
cat "$out.lf"

if [ "$status" -ne 0 ]; then
    echo "check_output: FAIL, exit status $status (124 means it timed out)" >&2
    exit 1
fi
while IFS= read -r line; do
    if ! grep -qxF -- "$line" "$out.lf"; then
        echo "check_output: FAIL, missing line: $line" >&2
        exit 1
    fi
done <"$expected"
echo "check_output: ok"
