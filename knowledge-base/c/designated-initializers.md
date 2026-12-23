---
id: kb-designated-initializers
title: "Designated initializers"
type: note
domain: c
tags: [initialization, structs, arrays]
difficulty: 1
status: draft
prerequisites: []
next: [kb-dispatch-tables]
verified: false
updated: 2026-12-23
aliases: [designated initialisers, compound literals]
sources: [tb-1-05-structs-unions-layout-endianness]
---

# Designated initializers

A designated initializer (C99) names the member or index being set: `.member = value` for structures and unions, `[index] = value` for arrays. Everything not mentioned is initialised to zero (null for pointers). The result survives reordering of structure members and reads as documentation.

```c
#include <assert.h>
#include <stdint.h>

struct uart_cfg {
    uint32_t baud;
    uint8_t  data_bits;
    uint8_t  parity;
    uint8_t  stop_bits;
};

enum state { IDLE, BUSY, FAULT, STATE_COUNT };

static const char *const state_names[STATE_COUNT] = {
    [IDLE]  = "idle",
    [BUSY]  = "busy",
    [FAULT] = "fault",           /* order independent */
};

int main(void)
{
    struct uart_cfg cfg = { .baud = 115200, .data_bits = 8, .stop_bits = 1 };
    assert(cfg.parity == 0);

    cfg = (struct uart_cfg){ .baud = 9600 };   /* compound literal */
    assert(cfg.data_bits == 0);
    assert(state_names[BUSY][0] == 'b');
    return 0;
}
```

| Feature | C (C99+) | C++20 |
|---|---|---|
| `.member =` | any order | declaration order only |
| `[index] =` | yes | no |
| Mixing designated and positional | yes | no |
| Nested `.a.b =` | yes | no |

## Pitfalls

- "Unmentioned means zero" may not be a safe default. Above, `data_bits == 0` is not a usable serial configuration; validate or start from a defaults value.
- A compound literal assignment replaces the **whole** object; members set earlier are reset.
- Naming the same member or index twice: the last wins. `-Wextra` includes `-Woverride-init` in GCC.
- An array without an explicit size takes its size from the largest index, leaving zero gaps.
- A gap in a function-pointer or string table is a null pointer; check before use, or assert the table length.
- Do not rely on padding bytes being zero when comparing structures with `memcmp` or sending them over a link.

## Related

- [[dispatch-tables]] — index-keyed handler tables
- [[table-driven-state-machines]] — tables keyed by state
- [[struct-padding-and-alignment]] — bytes no initializer names
- [[const-correctness]] — const tables in flash
- [[storage-duration]] — lifetime of compound literals
- [[c-standard-versions]] — which standard added what
