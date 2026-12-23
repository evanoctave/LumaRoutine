---
id: kb-binutils-tools
title: "Binutils tools"
type: note
domain: toolchain
tags: [toolchain, elf, inspection, symbols]
difficulty: 2
status: draft
prerequisites: [kb-object-files-and-elf]
next: [kb-map-files]
verified: false
updated: 2026-12-23
aliases: ["objdump", "nm", "readelf", "addr2line"]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-3-09-debugging-tools-and-methodology]
---

# Binutils tools

GNU Binutils are the programs for inspecting and transforming object files. For cross builds use the prefixed versions, such as `arm-none-eabi-objdump`.

| Question | Command |
|---|---|
| What symbols exist or are missing? | `nm -C file.o` |
| Biggest symbols? | `nm -C --print-size --size-sort app.elf` |
| Flash and RAM totals? | `size app.elf` |
| Disassemble with source (needs `-g`) | `objdump -d -S -C app.elf` |
| Dump a section's bytes | `objdump -s -j .rodata app.elf` |
| Headers, sections, segments | `readelf -h -S -l app.elf` |
| Shared library dependencies | `readelf -d app` |
| Address to file and line | `addr2line -f -C -i -e app.elf 0x080001a4` |
| Demangle a C++ name | `c++filt _Z3addii` |
| Convert format | `objcopy -O binary app.elf app.bin` |
| Remove symbols and debug data | `strip -o app.stripped app` |
| Build or list an archive | `ar rcs libx.a a.o` / `ar t libx.a` |
| Printable strings | `strings -n 8 app.elf` |

Common `nm` letters (lower case usually means local):

| Letter | Meaning |
|---|---|
| `T` | code |
| `D` | initialised data |
| `B` | bss |
| `R` | read-only data |
| `U` | undefined |
| `W` / `V` | weak symbol / weak object |

`addr2line` is how you turn a program counter saved by a fault handler into a source line, using the exact ELF file that was flashed. `c++filt _Z3addii` prints `add(int, int)`.

## Pitfalls

- Running the host `objdump` on Arm code gives "architecture UNKNOWN" or nonsense.
- Using an ELF from a different build with `addr2line`: plausible but wrong lines. Embed a build ID or version.
- On macOS the native tools are LLVM-based with different options, and there is no `readelf`.
- `strings` or `strip` do not protect secrets: anything stored in the image can be read back.

## Related

- [[object-files-and-elf]]
- [[map-files]]
- [[name-mangling-and-extern-c]]
- [[hardfault-debugging]]
- [[reading-a-stack-trace]]
- [[symbol-visibility]]
