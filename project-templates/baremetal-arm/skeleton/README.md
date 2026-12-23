# {{project_name}}

{{description}}

Bare-metal C11 for a Cortex-M4 with no vendor code: the linker script, startup file, vector
table and UART output are all in this repository. It runs on QEMU's `mps2-an386` machine.
It has not been run on a physical board.

## Prerequisites

Linux (Debian or Ubuntu):

```sh
sudo apt-get install make gcc gcc-arm-none-eabi libnewlib-arm-none-eabi \
    qemu-system-arm gdb-multiarch clang-format cppcheck
```

macOS (Homebrew; confirm the package names with `brew info`):

```sh
brew install --cask gcc-arm-embedded
brew install qemu coreutils clang-format cppcheck
```

On macOS use the toolchain's debugger: `make gdb GDB=arm-none-eabi-gdb`.

Or use the container: `docker build -f Dockerfile.dev -t arm-dev .` then
`docker run --rm -it -v "$PWD:/work" arm-dev` (it has no clang-format or cppcheck).

## Build, run, test

```sh
make                      # debug image: build/debug/{{project_slug}}.elf
make CONFIG=release       # optimised: build/release/
make run                  # run under QEMU; serial output on the terminal
make test                 # host unit tests, then the emulation output test
make SAN=1 test-host      # host tests with AddressSanitizer and UBSan
make size bin             # section sizes; .bin and .hex images
make format-check analyze # clang-format and cppcheck
```

`clang-tidy src/format.c tests/test_format.c -- -std=c11 -Isrc` runs the checks in `.clang-tidy`
on the portable code.

`tests/expected_output.txt` lists the lines the emulated firmware must print. Change it together
with the output.

## Debug

```sh
make gdb-server           # terminal 1: QEMU halted at reset, GDB port 1234 on localhost
make gdb                  # terminal 2: connects, runs debug/session.gdb
```

VS Code: start `make gdb-server`, then run "Remote target (gdb)" (needs the C/C++ extension).

## Layout and why

| Path | Contents |
|---|---|
| `linker/` | Memory map. The first thing to change for a new chip |
| `src/startup.c` | Everything between reset and `main` |
| `src/uart.c` | The only peripheral code, kept apart so it can be swapped |
| `src/format.c` | Logic with no hardware dependency, so the host can test it |
| `tests/` | Host unit tests and the emulation output check |
| `debug/` | GDB command file |
| `docs/` | Architecture notes and decision records |

## Moving to real hardware

Change `linker/cortex-m4.ld` to the chip's memory map (some chips do not put flash at 0; follow
the reference manual), replace `src/uart.c`, set up clocks if needed, and extend the vector
table before enabling interrupts. Build with `make SEMIHOSTING=0`: without a debugger attached a
semihosting `BKPT` faults. Flashing is chip-specific and is not included.

## Licence

MIT, see `LICENSE`.
