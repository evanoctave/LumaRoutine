# {{project_name}}

{{description}}

Firmware for a NUCLEO-F446RE using CMSIS register definitions, with its own startup file and
linker script. The example blinks LD2 (PA5) and prints on USART2 (the ST-LINK virtual COM port,
115200 8N1). This project has not yet been run on a physical board.

## Prerequisites

Linux (Debian or Ubuntu):

```sh
sudo apt-get install make gcc gcc-arm-none-eabi libnewlib-arm-none-eabi curl \
    qemu-system-arm gdb-multiarch openocd clang-format cppcheck
```

macOS (Homebrew; confirm the package names with `brew info`):

```sh
brew install --cask gcc-arm-embedded
brew install qemu openocd coreutils clang-format cppcheck
```

On macOS add `GDB=arm-none-eabi-gdb` to the debug commands.

A container for building and emulation (no flashing):
`docker build -f Dockerfile.dev -t arm-dev . && docker run --rm -it -v "$PWD:/work" arm-dev`.

## First step: CMSIS headers

```sh
./scripts/fetch_cmsis.sh      # once, needs network; fills third_party/cmsis
```

The headers come from `STMicroelectronics/cmsis-device-f4` (tag v2.6.10) and
`ARM-software/CMSIS_5` (tag 5.9.0), checked by SHA-256, and are not committed (Apache-2.0; their
licence files are fetched with them). If you keep a copy elsewhere with the same `core/` and
`device-stm32f4/` layout, pass `make CMSIS_DIR=/path/to/cmsis`.

## Build and test

```sh
make                      # debug image for the board: build/debug/{{project_slug}}.elf
make CONFIG=release       # optimised: build/release/
make test                 # host unit tests, then a smoke run under QEMU
make SAN=1 test-host      # host tests with AddressSanitizer and UBSan
make qemu                 # watch the smoke build run in QEMU
make size bin             # section sizes; .bin and .hex images
make format-check analyze # clang-format and cppcheck
```

## Flash and debug on the board

Connect the board's ST-LINK USB port.

```sh
make flash                # program, verify, reset (OpenOCD)
make openocd              # terminal 1: GDB server on port 3333
make gdb                  # terminal 2: load, stop at main
```

See the console with a serial terminal on the ST-LINK port, for example
`python3 -m serial.tools.miniterm /dev/ttyACM0 115200` (needs pyserial; the port name differs
between systems). If OpenOCD reports a permissions error on Linux, install its udev rules.

Under the emulator: `make SMOKE=1 qemu-gdb-server`, then `make SMOKE=1 qemu-gdb`.

## What the emulator does and does not show

`netduinoplus2` is an STM32F405. It runs the core, SysTick and USART2, but ignores RCC and
GPIO, so it says nothing about clock enables, pin modes, the LED, baud rate or real timing.

## Layout and why

| Path | Contents |
|---|---|
| `src/app/` | Application and portable logic (host tested) |
| `src/bsp/` | Board wiring: the only layer that knows this is a Nucleo |
| `src/drivers/` | Register access. Holds one small example; your drivers go here |
| `src/startup/` | Vector table and reset handler |
| `linker/`, `debug/`, `scripts/` | Memory map, debugger files, CMSIS fetch |
| `tests/` | Host tests and the emulation output check |

Board-independent logic stays testable on a PC, and moving to another board changes `bsp`.

## Licence

MIT, see `LICENSE`.
