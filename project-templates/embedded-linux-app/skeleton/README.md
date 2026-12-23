# {{project_name}}

{{description}}

A C program for a small 64-bit ARM Linux board. The starting point blinks an LED through the
kernel's LED class; its real purpose is the structure around that: hardware behind an interface,
tests that run on your computer, a cross build, a service and a deploy step.

## Prerequisites

Linux (Debian or Ubuntu):

```sh
sudo apt install build-essential cmake gdb gdb-multiarch clang-format clang-tidy cppcheck
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross qemu-user openssh-client
```

macOS: `xcode-select --install`, then `brew install cmake llvm cppcheck`. The native build and
tests use only POSIX calls. The cross build and `qemu-aarch64` user-mode emulation are Linux
features: on macOS use `Dockerfile.dev` or a Linux virtual machine for them.

## Build, test, run

| Task | Command |
|---|---|
| Native debug build | `make` |
| Tests (mock board and fake sysfs) | `make test` |
| Tests under AddressSanitizer and UBSan | `make asan` |
| Optimised native build and tests | `make release` |
| ARM64 build, tests under QEMU | `make cross` |
| Format / check formatting | `make format` / `make format-check` |
| Static analysis | `make tidy`, `make cppcheck` |
| Deploy to a board | `TARGET_HOST=<host> TARGET_USER=<user> make deploy` |
| Show what a deploy would do | `DRY_RUN=1 TARGET_HOST=<host> TARGET_USER=<user> make deploy` |
| Remove build output | `make clean` |

Try it without hardware, after `make test`:

```sh
build/debug/{{project_slug}} -d build/debug/fake-leds-app -l demo -n 1
```

On a board: `ls /sys/class/leds`, then `sudo {{project_slug}} -l <name>`. Pick an LED you are
free to drive; an active kernel trigger on it can override what you write.

## Debug

`gdb -x debug/native.gdb --args ...` for the host binary and `debug/remote.gdb` for gdbserver or
QEMU; each file starts with the full command. VS Code uses `.vscode/launch.json`.

## Release

Update `CHANGELOG.md` and the version in `CMakeLists.txt`, then push a tag such as `v0.1.0`.
`.github/workflows/release.yml` tests it and attaches an ARM64 binary. That binary is built
against the CI machine's C library; see `docs/target-integration.md` before putting it on a board.

## Layout

| Path | Contents | Why |
|---|---|---|
| `include/board.h` | The hardware interface | The one seam between logic and hardware |
| `src/blink.c` | Application logic | Knows nothing about Linux, so it is testable |
| `src/board_linux.c` | sysfs backend | The only file that changes for other hardware access |
| `src/main.c` | Options and wiring | |
| `tests/` | Mock board, tests, vendored `utest.h` | Offline, one command |
| `cmake/` | ARM64 toolchain file, tool targets | |
| `systemd/` | Unit file template | Install paths are filled in by CMake |
| `scripts/deploy.sh` | Copy over SSH and restart | No host or user is stored in the repository |
| `docs/` | Architecture, decisions, sysroot/Buildroot/Yocto notes | |

## Licence

MIT, see `LICENSE`. `tests/vendor/utest.h` has its own notice next to it.
