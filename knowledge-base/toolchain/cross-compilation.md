---
id: kb-cross-compilation
title: "Cross-compilation"
type: note
domain: toolchain
tags: [toolchain, cross, build, targets]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-arm-none-eabi-toolchain]
verified: false
updated: 2026-12-23
aliases: ["cross compiler", "target triple"]
sources: [tb-6-09-embedded-linux-and-cross-compilation, tb-4-02-bare-metal-programming-and-startup]
---

# Cross-compilation

Cross-compilation builds on one machine (the **host**, in everyday speech) code that runs on another (the **target**), for example an x86-64 or Apple Silicon laptop producing Cortex-M firmware. GNU documentation calls these "build" and "host" respectively.

A target triple names what the output runs on: architecture, vendor or OS, and ABI (application binary interface).

| Toolchain prefix | Output runs on |
|---|---|
| `arm-none-eabi-` | bare-metal 32-bit Arm, no operating system |
| `arm-linux-gnueabihf-` | 32-bit Arm Linux, glibc, hardware floating point |
| `aarch64-linux-gnu-` | 64-bit Arm Linux, glibc |

A cross build needs a compiler, assembler and linker for the target, plus a **sysroot**: the target's headers and libraries.

```sh
gcc -dumpmachine                  # what this compiler targets
file app                          # architecture of a binary
readelf -h app | grep Machine
aarch64-linux-gnu-gcc --sysroot=/path/to/sysroot main.c -o app
```

A CMake toolchain file for Cortex-M4:

```cmake
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16")
```

## Pitfalls

- Host headers or libraries leaking into the target build: never add `-I/usr/include` to a cross build.
- Assuming host type sizes. `long` and pointers are 4 bytes on 32-bit Arm and 8 on 64-bit Linux.
- Building against a newer glibc than the target has: the program fails to start with a `GLIBC_x.y not found` message.
- `Exec format error` means the binary is for another architecture; use an emulator or copy it to the target.
- Plain `char` is unsigned on Arm and usually signed on x86.

## Related

- [[arm-none-eabi-toolchain]]
- [[cmake-essentials]]
- [[fixed-width-integers]]
- [[endianness]]
- [[embedded-linux-build-systems]]
- [[remote-debugging-with-gdb]]
