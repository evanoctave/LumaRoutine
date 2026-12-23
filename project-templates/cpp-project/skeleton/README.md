# {{project_name}}

{{description}}

## Prerequisites

A C++20 compiler (recent gcc or clang), CMake 3.21 or newer and make.
The format and analysis targets need clang-format and clang-tidy.

Linux (Debian or Ubuntu):

```sh
sudo apt install build-essential clang cmake gdb clang-format clang-tidy
```

macOS (Apple clang from the command line tools, the rest from Homebrew):

```sh
xcode-select --install
brew install cmake llvm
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
| Static analysis | `make tidy` |
| Remove all build output | `make clean` |

Without make: `cmake --preset debug && cmake --build --preset debug && ctest --preset debug`.
To choose a compiler, set `CXX` before the first configure: `make clean && CXX=clang++ make test`.

## Test framework

The default is `tests/minitest.hpp`: no download and nothing to install. To use Catch2 or
GoogleTest instead, fetched by CMake `FetchContent` (needs git and a network the first time):

```sh
cmake --preset debug -DTEST_FRAMEWORK=catch2       # or googletest, or minitest to go back
cmake --build --preset debug && ctest --preset debug
```

The choice is cached in the build directory. Tests that use only `TEST`, `EXPECT_TRUE` and
`EXPECT_EQ` need no changes. To make a choice permanent, change the default in
`cmake/test-framework.cmake`; the version tags are pinned there.

## Debugging

```sh
make
gdb -x debug.gdb --args build/debug/{{project_slug}} Ada
```

The script stops in `greeting::greet` and prints a backtrace. On macOS use
`lldb -- build/debug/{{project_slug}} Ada`. VS Code users have `.vscode/launch.json`
(Microsoft C/C++ extension).

## Layout

| Path | Contents | Why |
|---|---|---|
| `include/`, `src/` | The library: interface and implementation | Everything worth testing lives here |
| `app/` | `main.cpp` only | Argument handling stays thin |
| `tests/` | Tests, the small runner and the framework switch | Tests link the library that ships |
| `cmake/` | Test framework selection and tool targets | Keeps `CMakeLists.txt` about the program |
| `docs/` | Architecture and decision records | The reasons outlive the code that shows them |
| `.github/` | CI, tagged releases, issue and PR templates | |

Warnings are errors; `cmake --preset debug -DWERROR=OFF` turns that off while experimenting.
A new source file must be added to `CMakeLists.txt`. Releases: push a tag such as `v0.1.0`.

## Licence

MIT, see `LICENSE`.
