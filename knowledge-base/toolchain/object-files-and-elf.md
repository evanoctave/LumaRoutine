---
id: kb-object-files-and-elf
title: "Object files and ELF"
type: note
domain: toolchain
tags: [toolchain, elf, linker, symbols]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-linker-scripts]
verified: false
updated: 2026-12-23
aliases: ["ELF", "relocatable object", "Executable and Linkable Format"]
sources: [tb-3-07-linkers-loaders-and-object-files]
---

# Object files and ELF

ELF (Executable and Linkable Format) is the container used for object files, executables and shared libraries on Linux and by the Arm bare-metal toolchain. It holds machine code, data, a **symbol table** (names and where they are) and **relocations** (places the linker must patch once addresses are known). macOS uses Mach-O instead, so `readelf` does not apply to native macOS binaries.

| ELF type | Meaning |
|---|---|
| `REL` | relocatable object (`.o`): addresses not yet assigned |
| `EXEC` | executable linked at fixed addresses (usual for firmware) |
| `DYN` | shared object or position-independent executable |
| `CORE` | core dump |

Two views of one file:

- **Sections** (`.text`, `.rodata`, `.symtab`, `.debug_info`) are the linker's view.
- **Segments** (program headers, `LOAD` entries) are the loader's or flash programmer's view. Each has a virtual address (VMA, where it runs) and a physical address (LMA, where it is stored).

```sh
readelf -h app.elf      # type, machine, entry point
readelf -S app.elf      # sections
readelf -l app.elf      # segments: VirtAddr versus PhysAddr
readelf -s main.o       # symbols; UND means "needed from elsewhere"
readelf -r main.o       # relocations
```

A `.hex` file (Intel HEX) keeps addresses; a `.bin` file is raw bytes with no addresses at all, so the programmer must be told where to put it.

```sh
arm-none-eabi-objcopy -O ihex   app.elf app.hex
arm-none-eabi-objcopy -O binary app.elf app.bin
```

## Pitfalls

- Flashing the ELF file as if it were a raw binary writes headers into flash; convert first, or use a tool that parses ELF.
- A `.bin` made from an image with widely separated load regions is padded across the whole gap and can be enormous.
- ELF file size is not flash usage: debug sections are large and never loaded. Use `size`.
- Stripping the only copy of a release ELF loses the ability to symbolise crash addresses. Archive the unstripped file.

## Related

- [[sections-text-data-bss]]
- [[linker-scripts]]
- [[binutils-tools]]
- [[map-files]]
- [[core-dumps]]
- [[name-mangling-and-extern-c]]
