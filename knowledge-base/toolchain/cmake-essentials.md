---
id: kb-cmake-essentials
title: "CMake essentials"
type: note
domain: toolchain
tags: [toolchain, cmake, build]
difficulty: 2
status: draft
prerequisites: [kb-make-essentials]
next: [kb-cross-compilation]
verified: false
updated: 2026-12-23
aliases: ["CMake", "CMakeLists"]
sources: [tb-3-08-build-systems-make-and-cmake]
---

# CMake essentials

CMake is a build-system generator: it reads `CMakeLists.txt` and writes Makefiles or Ninja files. Modern CMake is about **targets** and the properties that travel with them.

```cmake
cmake_minimum_required(VERSION 3.16)
project(demo LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(util STATIC util.c)
target_include_directories(util PUBLIC include)
target_compile_options(util PRIVATE -Wall -Wextra -Wpedantic)

add_executable(app main.c)
target_link_libraries(app PRIVATE util)

enable_testing()
add_test(NAME app_runs COMMAND app)
```

| Keyword | Applies to this target | Passed to users of it |
|---|---|---|
| `PRIVATE` | yes | no |
| `INTERFACE` | no | yes |
| `PUBLIC` | yes | yes |

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure     # --test-dir needs CMake 3.20+
cmake --build build --verbose                  # see the real commands
cmake -S . -B build-arm -DCMAKE_TOOLCHAIN_FILE=arm-gcc.cmake
```

`CMAKE_BUILD_TYPE` (`Debug`, `Release`, `RelWithDebInfo`, `MinSizeRel`) applies to single-configuration generators; multi-configuration ones use `--config` at build time.

`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` writes `compile_commands.json` for editors and static analysers.

## Pitfalls

- Editing the cache by re-running with different options: compiler and toolchain file are fixed at first configure. Delete the build directory.
- Global `include_directories` and `CMAKE_C_FLAGS` edits leak into every target.
- `file(GLOB ...)` does not notice new files until reconfigured.
- In-source builds litter the tree. Always use `-B`.
- Leaving the build type empty means no `-O` flag is added at all.

## Related

- [[snippet-cmake-skeleton]]
- [[sheet-cmake-commands]]
- [[make-essentials]]
- [[cross-compilation]]
- [[static-vs-dynamic-linking]]
