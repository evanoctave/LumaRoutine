---
id: kb-map-files
title: "Map files"
type: note
domain: toolchain
tags: [toolchain, linker, size, memory]
difficulty: 3
status: draft
prerequisites: [kb-linker-scripts]
next: [kb-link-time-optimization]
verified: false
updated: 2026-12-23
aliases: ["linker map", "size report"]
sources: [tb-3-07-linkers-loaders-and-object-files, tb-4-24-firmware-optimization]
---

# Map files

A map file is the linker's report of what went where: memory regions, every output and input section with address and size, which archive member was pulled in and why, and what was discarded. It is the first thing to read when flash or RAM is full or a symbol is in an unexpected place.

```sh
arm-none-eabi-gcc ... -ffunction-sections -fdata-sections \
    -Wl,--gc-sections -Wl,-Map=app.map,--cref -Wl,--print-memory-usage -o app.elf
```

| Part of the file | Answers |
|---|---|
| Archive member included to satisfy reference | why is `printf` or soft-float code in my image? |
| Discarded input sections | what `--gc-sections` removed |
| Memory Configuration | region origins and lengths the linker used |
| Linker script and memory map | address, size and source object of each section |
| Cross Reference Table (`--cref`) | who references each symbol |

A typical entry reads as input section, address, size, object file:

```text
 .text.uart_send
                0x080001a4       0x3c build/uart.o
```

Sizes are hexadecimal. `-ffunction-sections -fdata-sections` gives one input section per function or object, so the map is per symbol and unused ones can be collected.

To find the biggest symbols without reading the map:

```sh
arm-none-eabi-nm --print-size --size-sort --reverse-sort app.elf | head -20
```

## Pitfalls

- Reading "Discarded input sections" as part of the image. Those bytes are not there.
- Ignoring `*fill*` lines: alignment padding can be significant.
- Forgetting that `.data` appears at a RAM address but also occupies flash at its load address.
- With link-time optimisation, object names become temporary partition files and functions may be inlined away, so attribution is less direct.
- Not keeping the map of a released build, so size regressions cannot be compared.

## Related

- [[linker-scripts]]
- [[sections-text-data-bss]]
- [[binutils-tools]]
- [[link-time-optimization]]
- [[optimization-levels]]
- [[procedure-debug-linker-errors]]
