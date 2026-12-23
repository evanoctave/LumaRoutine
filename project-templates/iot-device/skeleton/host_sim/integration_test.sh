#!/usr/bin/env bash
# Starts a private mosquitto on 127.0.0.1, runs the simulator and checks what a subscriber got.
# Usage: integration_test.sh path/to/device_sim     Exit 77: mosquitto not installed (skipped).
set -euo pipefail

sim=${1:?usage: integration_test.sh path/to/device_sim}

# The broker often lives in an sbin directory that is not on a normal user's PATH.
broker=""
for candidate in "$(command -v mosquitto || true)" /usr/sbin/mosquitto \
    /usr/local/sbin/mosquitto /opt/homebrew/sbin/mosquitto; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then
        broker=$candidate
        break
    fi
done
if [ -z "$broker" ] || ! command -v mosquitto_pub >/dev/null || ! command -v mosquitto_sub >/dev/null
then
    echo "SKIP: mosquitto broker and clients are not installed"
    exit 77
fi

dir=$(mktemp -d)
broker_pid=""
sub_pid=""
cleanup() {
    if [ -n "$sub_pid" ]; then kill "$sub_pid" 2>/dev/null || true; fi
    if [ -n "$broker_pid" ]; then kill "$broker_pid" 2>/dev/null || true; fi
    rm -rf "$dir"
}
trap cleanup EXIT

# A random high port; if it is taken the broker exits and another one is tried.
for _ in 1 2 3 4 5; do
    port=$((20000 + RANDOM % 20000))
    printf 'listener %s 127.0.0.1\nallow_anonymous true\nlog_type all\n' "$port" >"$dir/broker.conf"
    "$broker" -c "$dir/broker.conf" 2>"$dir/broker.log" &
    broker_pid=$!
    sleep 0.5
    if kill -0 "$broker_pid" 2>/dev/null; then break; fi
    broker_pid=""
done
if [ -z "$broker_pid" ]; then
    cat "$dir/broker.log" >&2
    exit 1
fi

mosquitto_sub -h 127.0.0.1 -p "$port" -q 1 -t 'devices/+/telemetry' -v -C 3 -W 20 >"$dir/received" &
sub_pid=$!
# Publishing before the subscription exists would lose messages, so wait for the SUBACK.
for _ in $(seq 100); do
    if grep -q 'Sending SUBACK' "$dir/broker.log"; then break; fi
    sleep 0.1
done

"$sim" --port "$port" --count 3 --device-id it-01
wait "$sub_pid"
sub_pid=""

for i in 0 1 2; do
    printf 'devices/it-01/telemetry {"seq":%d,"uptime_ms":%d,"free_heap_bytes":200000}\n' \
        "$i" $((i * 5000))
done >"$dir/expected"
diff -u "$dir/expected" "$dir/received"
echo "PASS: 3 messages received through the broker"
