---
id: kb-sections-text-data-bss
title: "Sections: text, data, bss"
type: note
domain: toolchain
tags: [toolchain, elf, memory, flash, ram]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-linker-scripts]
verified: false
updated: 2026-12-23
aliases: ["text data bss", "rodata", "flash and RAM usage"]
sources: [tb-1-03-memory-model-stack-heap-static, tb-3-07-linkers-loaders-and-object-files]
---

# Sections: text, data, bss

A section is a named block of an object file with one kind of content. The split decides what costs flash, what costs RAM, and what must be initialised before `main`.

| Section | Holds | Flash | RAM |
|---|---|---|---|
| `.text` | machine code | yes | no (unless run from RAM) |
| `.rodata` | `const` objects, string literals | yes | no on a typical Cortex-M |
| `.data` | static objects with non-zero initialiser | yes (initial image) | yes |
| `.bss` | static objects zero or not initialised | no | yes |
| stack, heap | run-time | no | yes |

```c
#include <stdint.h>

const uint16_t table[4] = {1, 2, 3, 4};  /* .rodata */
uint32_t baud = 115200;                  /* .data   */
uint8_t rx_buffer[256];                  /* .bss    */
const char *msg = "hi";                  /* pointer: .data, text: .rodata */
const char *const fixed = "hi";          /* pointer is const too: .rodata */
```

Totals for firmware:

$$\text{flash} \approx \text{text} + \text{data}, \qquad \text{static RAM} = \text{data} + \text{bss}$$

In the default (Berkeley) output of `size`, the `text` column includes read-only data.

```sh
arm-none-eabi-size app.elf       # text data bss dec hex
arm-none-eabi-size -A app.elf    # per section, with addresses
arm-none-eabi-nm --print-size --size-sort --radix=d app.elf
```

## Pitfalls

- A large lookup table without `const` lands in `.data` and costs both flash and RAM.
- One non-zero element in a big array moves the whole array from `.bss` to `.data`, adding its full size to flash.
- `size` says nothing about stack depth; a build that "fits" can still overflow the stack.
- Assuming static variables are zero in a custom startup that never clears `.bss`. The C standard promises zero; your startup code has to deliver it.

## Related

- [[linker-scripts]]
- [[startup-code]]
- [[map-files]]
- [[storage-duration]]
- [[const-correctness]]
- [[stack-usage-analysis]]
