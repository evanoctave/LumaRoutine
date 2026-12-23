# Template: baremetal-arm

A Cortex-M4 project with no vendor code, emulated on QEMU's `mps2-an386`: linker script, startup
file and vector table, CMSDK UART output, semihosting exit status, one tested portable function,
a check of the emulated serial output, a GDB command file, CI and release workflows.

```sh
python3 scripts/render_template.py baremetal-arm "My Firmware" --dir ~/code/my-firmware
```

Variables: `project_name`, `description`, `author`. The generated `README.md` explains building,
testing, debugging and moving to real hardware. For an STM32 board use `stm32-firmware` instead.

## Verification

Date: 2026-12-23, Ubuntu 24.04 x86-64. Tools: arm-none-eabi-gcc 13.2.1, gcc 13.3.0, QEMU 8.2.2,
GNU Make 4.3, gdb-multiarch 15.1, clang-format and clang-tidy 18.1.3, Cppcheck 2.13.0,
ShellCheck 0.9.0.

| Command | Result |
|---|---|
| `python3 scripts/render_template.py --verify baremetal-arm` | PASS |
| In a project generated as "Other Name": `make`, `make CONFIG=release` | built, no warnings |
| `make test`, `make CONFIG=release test` | host test ok; emulated output matched, exit 0 |
| `make SAN=1 test-host` | ok |
| `make run` | printed the two expected lines |
| `make CONFIG=release SEMIHOSTING=0 bin` | `.elf`, `.bin`, `.hex` produced (not executed) |
| `make format-check analyze` | no findings |
| `clang-tidy` on `format.c` and `test_format.c` | no findings |
| `make gdb-server` plus `gdb-multiarch -batch` with `debug/session.gdb` | stopped at `main` |
| Mutation: `.data` copy removed from `startup.c`, then `make test-qemu` | failed as it should (`data=0`) |
| `shellcheck tests/check_output.sh` | clean |
| Workflow YAML and `launch.json` parse | ok |

## Not verified

- The GitHub Actions workflows have never run.
- `Dockerfile.dev` was not built (no Docker daemon).
- macOS: the Homebrew commands, `gtimeout` fallback and Apple clang host build were not tried.
- `.vscode/launch.json` was not opened in VS Code.
- Nothing was run on physical hardware; the no-semihosting image was never executed.
- The `.bss` line of the output check is weak under QEMU, whose RAM starts zeroed.
