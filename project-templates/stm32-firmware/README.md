# Template: stm32-firmware

A starting point for the NUCLEO-F446RE: `app` / `bsp` / `drivers` layering, CMSIS register
headers fetched by a pinned script, own startup and linker script, OpenOCD and GDB files, a host
test and a QEMU `netduinoplus2` smoke run. The drivers layer holds one small example (PA5 and
USART2); it is not a driver library.

```sh
python3 scripts/render_template.py stm32-firmware "My Board App" --dir ~/code/my-board-app
```

Variables: `project_name`, `description`, `author`.

The generated project needs the CMSIS headers: `scripts/fetch_cmsis.sh` downloads them, or set
`CMSIS_DIR` to a directory with `core/` and `device-stm32f4/`. To verify this template offline,
from the repository root:

```sh
CMSIS_DIR="$PWD/third_party/cmsis" python3 scripts/render_template.py --verify stm32-firmware
```

Without `CMSIS_DIR` the verify step downloads from GitHub.

## Verification

Date: 2026-12-23, Ubuntu 24.04 x86-64. Tools: arm-none-eabi-gcc 13.2.1, gcc 13.3.0, QEMU 8.2.2,
GNU Make 4.3, gdb-multiarch 15.1, clang-format and clang-tidy 18.1.3, Cppcheck 2.13.0,
ShellCheck 0.9.0.

| Command | Result |
|---|---|
| `python3 scripts/render_template.py --verify stm32-firmware`, with and without `CMSIS_DIR` | PASS both |
| `bash scripts/fetch_cmsis.sh` into an empty project | 10 files downloaded, checksums matched |
| `CMSIS_DIR=<repo>/third_party/cmsis bash scripts/fetch_cmsis.sh` | checksums matched, nothing downloaded |
| `make` without headers | stopped with the "run scripts/fetch_cmsis.sh" message |
| In a project generated as "Other Name": `make`, `make CONFIG=release` | built, no warnings |
| `make test`, `make CONFIG=release test` | host test ok; QEMU output matched, exit 0 |
| `make SAN=1 test-host`, `make qemu`, `make CONFIG=release bin` | ok |
| `make format-check analyze`; `clang-tidy` on `heartbeat.c` and `test_heartbeat.c` | no findings |
| `make SMOKE=1 qemu-gdb-server` plus `gdb-multiarch -batch` with `debug/qemu.gdb` | breakpoints in `main` and `SysTick_Handler` hit |
| `make SMOKE=1 flash` | refused, as intended |
| `shellcheck` on both scripts | clean |
| Workflow YAML and `launch.json` parse | ok |

Register and interrupt names are checked by compiling against `stm32f446xx.h`; the vector table
is indexed by its `IRQn_Type` values.

## Not verified

- Nothing was flashed or run on a board: LED, console on the ST-LINK port, baud rate, timing and
  the linker script on real silicon are untested.
- OpenOCD is not installed here: `debug/openocd.cfg`, `debug/board.gdb`, `make flash`,
  `make openocd` and `make gdb` were never run.
- The GitHub Actions workflows have never run.
- `Dockerfile.dev` was not built (no Docker daemon).
- macOS: the Homebrew commands, `shasum` and `gtimeout` fallbacks were not tried.
- `.vscode/launch.json` was not opened in VS Code.
- The pin, reference-manual and board-manual statements (PA5, PA2, RM0390, UM1724) were written
  from knowledge; the documents were not consulted here. Confirm them before wiring anything.
