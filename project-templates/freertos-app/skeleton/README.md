# {{project_name}}

{{description}}

A FreeRTOS application for a Cortex-M3, run under QEMU (machine `mps2-an385`), so no board is
needed. It contains a producer task, a consumer task, a queue between them, stack-overflow,
malloc-failed and assert hooks, one host-tested function and an emulator test. It has not been
run on physical hardware.

## Prerequisites

Git, GNU make, the Arm bare-metal GCC toolchain with newlib, QEMU for Arm, Python 3.10 or
newer, and a host C compiler. The first fetch needs network access to github.com.

Debian or Ubuntu:

```sh
sudo apt-get install git make build-essential python3 gcc-arm-none-eabi libnewlib-arm-none-eabi \
    qemu-system-arm gdb-multiarch cppcheck clang-format clang-tidy
```

macOS with Homebrew (not tried; confirm the package names with `brew search`):

```sh
brew install qemu cppcheck clang-format llvm
brew install --cask gcc-arm-embedded    # includes newlib and arm-none-eabi-gdb
```

On macOS use `make gdb GDB=arm-none-eabi-gdb` and put LLVM's `bin` on `PATH` for `clang-tidy`.

A container with the Linux tools: see the comment at the top of `Dockerfile.dev`.

## Commands

| Command | What it does |
|---|---|
| `bash scripts/fetch_freertos.sh` | Clone the pinned kernel into `third_party/` (once) |
| `make` | Debug build: `build/{{project_slug}}.elf` and `.bin` |
| `make release` | Optimised build in `build/release/` |
| `make run` | Run under QEMU; the program exits by itself after about one second |
| `make test` | Host unit test, then the demo and two fault-injection images under QEMU |
| `make test SAN=1` | Same, with AddressSanitizer and UBSan on the host test |
| `make debug-server` | Start QEMU halted, waiting for a debugger on port 1234 |
| `make gdb` | In a second terminal: attach, with breakpoints from `debug.gdb` |
| `make lint` | cppcheck and clang-tidy (clang-tidy findings are advisory) |
| `make format` / `make format-check` | Apply or check `.clang-format` |
| `make clean` | Remove `build/` |

QEMU runs with `-icount`, which derives virtual time from the number of instructions executed,
so tick counts are the same on every run and say nothing about real speed.

Expected output of `make run`:

```text
{{project_slug}}: starting
received 0 at tick 0
received 1 at tick 100
...
done: 10 messages, 0 missed
```

If QEMU hangs, leave it with Ctrl-C.

A release: update `CHANGELOG.md`, then `git tag v0.1.0 && git push origin v0.1.0`; the workflow
in `.github/workflows/release.yml` tests the commit and publishes the firmware images.

## Layout, and why

```text
include/FreeRTOSConfig.h   kernel options, each with its reason
include/, src/main.c       the application: tasks and queue
src/sequence.c             logic with no kernel or hardware dependency, tested on the host
src/hooks.c                what happens when the kernel detects a fault
src/board_mps2.c           everything board specific: console and exit
src/startup.c              vector table, .data and .bss setup
linker/mps2_an385.ld       memory map
tests/                     host unit test and QEMU test
scripts/fetch_freertos.sh  pinned kernel download
docs/                      architecture, decisions, porting to STM32
```

The split is the point: code that can be tested without the target goes in files like
`sequence.c`; code that must change with the board goes in `board_*.c`, `startup.c` and the
linker script. The kernel is fetched, not committed, so the repository holds only your code and
an upgrade is a two-line change.

## Licence

MIT, see `LICENSE`. The FreeRTOS kernel is fetched separately and has its own MIT licence
(`third_party/FreeRTOS-Kernel/LICENSE.md`).
