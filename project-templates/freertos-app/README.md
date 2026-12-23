# Template: freertos-app

A FreeRTOS starter that runs under QEMU (`mps2-an385`, Cortex-M3), so it needs no board. The
kernel is not vendored: the generated `scripts/fetch_freertos.sh` clones the official
FreeRTOS-Kernel repository at release `V11.3.3` and checks the commit hash.

```sh
python3 scripts/render_template.py freertos-app "My Firmware" --dir <directory>
cd <directory>
bash scripts/fetch_freertos.sh && make test
```

Variables: `project_name`, `description`.

The generated project holds a producer task, a consumer task and a queue; stack-overflow,
malloc-failed and assert hooks; startup code and linker script; one host-tested function; a QEMU
test that also provokes both fault hooks; debug configuration, CI and release workflows; and
notes on porting to an STM32. It is a starting point, not a driver or application framework.

## Verification

Date: 2026-12-23. Ubuntu 24.04 x86-64.

Tools: arm-none-eabi-gcc 13.2.1 with newlib, QEMU 8.2.2, FreeRTOS-Kernel V11.3.3 (fetched from
github.com), GNU Make 4.3, Python 3.13.18, gdb-multiarch 15.1, clang-format and clang-tidy
18.1.3, Cppcheck 2.13.0.

| Command | Where | Result |
|---|---|---|
| `python3 scripts/render_template.py --verify freertos-app` | repository root | `PASS  freertos-app: generated project builds and its tests pass` |
| `python3 scripts/render_template.py freertos-app "Other Name" --dir <tmp>` | repository root | generated; no leftover placeholders or `demo-project` (grep) |
| `bash scripts/fetch_freertos.sh` | generated project | `FreeRTOS-Kernel V11.3.3 ready` |
| `make`, `make run` | generated project | built; messages 0 to 9 at ticks 0 to 900, `0 missed`, exit 0 |
| `make test SAN=1` (three times) | generated project | host test OK; demo, malloc-failed and stack-overflow cases `ok` |
| `make test BUILD=build/ci BUILD_TYPE=release` | generated project | all cases `ok` |
| `make release` | generated project | built without warnings |
| `make` before fetching | generated project | stops with "FreeRTOS kernel is missing" |
| `make format-check`, `make lint` | generated project | clean |
| `make debug-server`, then `gdb-multiarch -batch -x debug.gdb` | generated project | stopped at `main`, continued to normal exit |

`shellcheck` reports nothing for `fetch_freertos.sh`. The workflow files parse as YAML and
`launch.json` as JSON once its comments are removed.

## Not verified

- GitHub Actions: neither workflow has run.
- The Docker image has not been built (no Docker daemon).
- `.vscode/launch.json` has not been opened in VS Code.
- macOS: package names and commands have not been tried.
- No physical hardware: nothing was flashed, and the STM32 porting notes are untested.
- The assert hook and the unexpected-exception handler are not exercised by the tests.
