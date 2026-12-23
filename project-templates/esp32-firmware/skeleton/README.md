# {{project_name}}

{{description}}

ESP-IDF firmware. It prints a greeting and a heartbeat on the serial console. The heartbeat
timing is ordinary C in a component that also builds on your computer, so it can be unit-tested
without a board.

This starting point has not been run on hardware.

## Prerequisites

| For | Linux (Debian/Ubuntu) | macOS |
|---|---|---|
| Host tests | `sudo apt install build-essential cmake` | Xcode command line tools, `brew install cmake` |
| Firmware | ESP-IDF v5.x | ESP-IDF v5.x |

Install ESP-IDF by following "Get Started" in Espressif's ESP-IDF Programming Guide for your
version, then load its environment in each new shell (`. $HOME/esp/esp-idf/export.sh` if you
cloned it there). On Linux your user usually needs access to the serial port
(`sudo usermod -aG dialout "$USER"`, then log in again).

## Build and test

Host (no board, no ESP-IDF):

```sh
cmake -S host_test -B build-host -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

With sanitizers, add at configure time (use a fresh build directory):

```sh
-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all" \
-DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
```

Firmware:

```sh
idf.py set-target esp32     # once, or your chip: esp32s3, esp32c3, ...
idf.py build
idf.py -p PORT flash monitor   # leave the monitor with Ctrl+]
```

`PORT` is typically `/dev/ttyUSB0` or `/dev/ttyACM0` on Linux and `/dev/cu.*` on macOS. If you
change the target, also change `CONFIG_IDF_TARGET` in `sdkconfig.defaults`.

Without a local ESP-IDF, the official image can build (not flash):

```sh
docker run --rm -v "$PWD:/project" -w /project espressif/idf:release-v5.3 idf.py build
```

## Debug

- Logic bugs: reproduce in a host test, then debug it with `gdb build-host/test_app_logic` or the
  "Host tests" configuration in VS Code.
- On the chip: read the panic backtrace in `idf.py monitor`, which decodes addresses. For
  breakpoints you need a JTAG probe or a chip with built-in USB JTAG; see `debug/esp32.gdb`.

## Format and analyse

```sh
clang-format --dry-run --Werror main/*.c components/*/*.c components/*/include/*.h host_test/*.c
clang-tidy -p build-host components/app_logic/app_logic.c
```

## Release

Update `CHANGELOG.md`, then `git tag v0.1.0 && git push origin v0.1.0`. The release workflow runs
the host tests, builds the firmware in the ESP-IDF image and attaches the images. Flash offsets
for them are printed at the end of `idf.py build`.

## Layout

| Path | Contents | Why |
|---|---|---|
| `main/` | `app_main`: logging, delays, hardware | Thin, because it can only be tested on a board |
| `components/app_logic/` | Portable logic and its public header | Compiled by both ESP-IDF and the host |
| `host_test/` | Plain CMake project with unit tests | Fast feedback without flashing |
| `sdkconfig.defaults` | Configuration changes worth keeping | `sdkconfig` is generated and ignored |
| `partitions.csv` | Flash layout | Explicit, so that adding OTA is a visible change |
| `debug/`, `.vscode/` | Debugger settings | |
| `docs/` | Architecture and decision records | |

Use `Dockerfile.dev` for a container with the host toolchain.
