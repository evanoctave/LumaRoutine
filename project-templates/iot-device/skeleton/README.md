# {{project_name}}

{{description}}

An ESP-IDF skeleton that joins a Wi-Fi network and publishes a small JSON message to
`devices/<device id>/telemetry` on an MQTT broker. The reading is the free heap size; replace it
with your sensor. When to sample, when to retry and what to send are decided in portable C that
also runs on your computer, in unit tests and in a simulator.

This starting point has not been run on hardware.

## Prerequisites

| For | Linux (Debian/Ubuntu) | macOS |
|---|---|---|
| Host tests | `sudo apt install build-essential cmake` | Xcode command line tools, `brew install cmake` |
| Simulator and integration test (optional) | `sudo apt install mosquitto mosquitto-clients` | `brew install mosquitto` |
| Firmware | ESP-IDF v5.x | ESP-IDF v5.x |

Install ESP-IDF by following "Get Started" in Espressif's ESP-IDF Programming Guide, then load
its environment in each new shell. The code in `main/` uses the v5.x names of the Wi-Fi, event
and MQTT APIs; for another major version read its migration guide first.

## Build and test on the host

```sh
cmake -S host_test -B build-host -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

For AddressSanitizer and UBSan, configure a fresh build directory with
`-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all"` and
`-DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"`.

The `mqtt_integration` test starts its own broker on 127.0.0.1 and is reported as skipped if
mosquitto is not installed. To watch the simulator by hand, start a broker (`mosquitto -v`
listens on localhost, port 1883; skip this if your package already runs one as a service), then:

```sh
mosquitto_sub -h 127.0.0.1 -t 'devices/#' -v      # terminal 1
./build-host/device_sim --count 5                 # terminal 2
./build-host/device_sim --dry-run                 # no broker: print the payloads
```

## Configure, build and flash the firmware

```sh
idf.py set-target esp32
idf.py menuconfig          # "Device configuration": SSID, password, broker URI, device id
idf.py build
idf.py -p PORT flash monitor   # leave the monitor with Ctrl+]
```

Credentials go into `sdkconfig`, which Git ignores. They are also in the built image as plain
text, so do not share binaries. The broker must be reachable from the device: `127.0.0.1` there
means the device itself, so use your computer's LAN address and a broker configured to listen on
it with a password.

Without a local ESP-IDF, the official image can build (not flash):

```sh
docker run --rm -v "$PWD:/project" -w /project espressif/idf:release-v5.3 idf.py build
```

## Debug

- Logic bugs: write a host test that replays the events, then use `gdb
  build-host/test_device_logic` or the "Host tests" configuration in VS Code.
- On the chip: `idf.py monitor` shows logs and decodes panic backtraces. For JTAG see
  `debug/esp32.gdb`.
- Network: watch the broker log and `mosquitto_sub -t 'devices/#' -v`.

## Format and analyse

```sh
clang-format --dry-run --Werror main/*.c components/*/*.c components/*/include/*.h \
    host_test/*.c host_sim/*.c
clang-tidy -p build-host components/device_logic/device_logic.c host_sim/sim_main.c
```

## Release

Update `CHANGELOG.md`, then `git tag v0.1.0 && git push origin v0.1.0`. The workflow tests and
publishes the source only, because configured images contain credentials.

## Layout

| Path | Contents | Why |
|---|---|---|
| `main/main.c` | Wi-Fi, MQTT, FreeRTOS queue and loop | The only part that needs ESP-IDF |
| `main/Kconfig.projbuild` | Settings shown by `menuconfig` | Configuration without editing code |
| `components/device_logic/` | Schedule, backoff, link state, message format | Testable without a radio |
| `host_test/` | Plain CMake project: tests and simulator | Fast feedback without flashing |
| `host_sim/` | Simulator and broker integration test | Checks the message on a real broker |
| `sdkconfig.defaults`, `partitions.csv` | Configuration and flash layout | Committed; `sdkconfig` is not |
| `docs/` | Architecture and decision records | |

`Dockerfile.dev` gives a container with the host toolchain and mosquitto.

## Not in this skeleton

TLS, over-the-air updates, offline buffering, time synchronisation, remote commands and
per-device credential provisioning. A device you leave deployed needs at least TLS and a way to
update it.
