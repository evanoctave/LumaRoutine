# {{project_name}}

{{description}}

An out-of-tree Linux kernel module: a misc character device `/dev/{{project_slug}}` with
`open`, `read`, `write` and `unlocked_ioctl`, one module parameter (`buffer_size`), a userspace
test program and host unit tests. It is a starting point, not a finished driver.

**Load it only inside a disposable virtual machine.** See `docs/testing-in-a-vm.md`.

## Prerequisites

- Linux (Debian or Ubuntu): `sudo apt-get install build-essential "linux-headers-$(uname -r)"`;
  optional: `clang-format cppcheck gdb dkms`.
- macOS: the module cannot be built or loaded on macOS. Work inside a Linux VM (on Apple
  Silicon that is an arm64 guest). `make test` alone runs on macOS.

## Build, test, debug, release

```sh
make                                   # module + test program for the running kernel
make KDIR=/usr/src/linux-headers-X     # compile against another kernel's headers
make test                              # host unit tests (loads nothing)
make test SAN=1                        # with AddressSanitizer and UBSan
make checkpatch lint format-check      # style and static analysis
make clean
sudo ./scripts/vm-test.sh --i-am-in-a-disposable-vm   # inside the VM only
```

- Debug the module with `pr_debug` and dynamic debug
  (`echo 'module <name_with_underscores> +p' > /sys/kernel/debug/dynamic_debug/control`), or attach
  gdb to a QEMU guest with `kernel-vm.gdb`. Debug the test program with `debug.gdb` or VS Code.
- Cross-compile (needs a configured kernel build tree for the target):
  `make modules ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- KDIR=/path/to/target/build`.
  The test program alone: `make tools CROSS_COMPILE=aarch64-linux-gnu-`.
- Build container: see the header of `Dockerfile.dev`.
- DKMS (rebuild on kernel updates), inside the VM:

  ```sh
  sudo cp -r . /usr/src/{{project_slug}}-0.1.0     # from a clean tree
  sudo dkms install {{project_slug}}/0.1.0
  ```

- Release: update `CHANGELOG.md` and the version in `dkms.conf` and `MODULE_VERSION`, then push a
  `vX.Y.Z` tag. `.github/workflows/release.yml` publishes a source archive.

## Layout and why

| Path | Why it is there |
|---|---|
| `Kbuild` | What the kernel build system compiles |
| `Makefile` | Your commands; delegates to Kbuild via `KDIR` |
| `src/` | Kernel code |
| `include/` | The userspace ABI and logic that can be tested on the host |
| `user/` | Program that exercises the loaded device |
| `tests/` | Host unit tests (vendored `utest.h`, its licence beside it) |
| `scripts/vm-test.sh` | Load, check, unload, with guard rails |
| `dkms.conf` | Automatic rebuild for installed kernels |
| `docs/` | Architecture, decisions, VM testing, checkpatch |

## Licence

MIT (`LICENSE`). The kernel files carry `GPL-2.0 OR MIT` and `MODULE_LICENSE("Dual MIT/GPL")`,
so that they can be used under the kernel's licence too.
