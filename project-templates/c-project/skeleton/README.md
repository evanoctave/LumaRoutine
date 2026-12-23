# {{project_name}}

{{description}}

## Prerequisites

A C11 compiler (gcc or clang), CMake 3.21 or newer and make. The analysis and documentation
targets also need clang-format, clang-tidy, cppcheck and Doxygen.

Linux (Debian or Ubuntu):

```sh
sudo apt install build-essential clang cmake gdb clang-format clang-tidy cppcheck doxygen
```

macOS (Apple clang from the command line tools, the rest from Homebrew):

```sh
xcode-select --install
brew install cmake llvm cppcheck doxygen
export PATH="$PATH:$(brew --prefix llvm)/bin"   # for clang-format and clang-tidy
```

`Dockerfile.dev` describes the same Linux toolchain if you prefer a container.

## Build, test, run

| Task | Command |
|---|---|
| Debug build | `make` |
| Unit tests | `make test` |
| Release build and tests | `make release` |
| Tests under AddressSanitizer and UBSan | `make asan` (or `make test SAN=1`) |
| Run | `build/debug/{{project_slug}} Ada` |
| Format / check formatting | `make format` / `make format-check` |
| Static analysis | `make tidy`, `make cppcheck` |
| API documentation | `make docs`, then open `build/docs/html/index.html` |
| Cross-build for ARM64 Linux, test in QEMU | `make cross` |
| Remove all build output | `make clean` |

Without make: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug`.
To choose a compiler, set `CC` before the first configure: `make clean && CC=clang make test`.

`make cross` is for Linux hosts and needs `gcc-aarch64-linux-gnu`, `libc6-dev-arm64-cross` and
`qemu-user`.

## Debugging

```sh
make
gdb -x debug.gdb --args build/debug/{{project_slug}} Ada
```

The script stops in `greeting_format` and prints a backtrace; change the breakpoint to suit.
On macOS use `lldb -- build/debug/{{project_slug}} Ada`. VS Code users have
`.vscode/launch.json` (Microsoft C/C++ extension).

## Layout

| Path | Contents | Why |
|---|---|---|
| `include/` | Public headers with Doxygen comments | The interface is readable on its own |
| `src/` | Implementation and `main.c` | Logic is a library, so tests link what ships |
| `tests/` | Unit tests; `vendor/utest.h` is the framework | One header, no download, works offline |
| `cmake/` | Tool targets and the ARM64 toolchain file | Keeps `CMakeLists.txt` about the program |
| `docs/` | Architecture and decision records | The reasons outlive the code that shows them |
| `.github/` | CI, tagged releases, issue and PR templates | |

Warnings are errors. While experimenting you can turn that off with
`cmake --preset debug -DWERROR=OFF`; turn it back on before committing.

A new source file must be added to `CMakeLists.txt`. Releases: push a tag such as `v0.1.0`.

## Licence

MIT, see `LICENSE`. `tests/vendor/utest.h` has its own notice in `tests/vendor/LICENSE-utest`.
