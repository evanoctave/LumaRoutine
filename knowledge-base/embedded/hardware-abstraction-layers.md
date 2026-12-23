---
id: kb-hardware-abstraction-layers
title: Hardware Abstraction Layers
type: note
domain: embedded
tags: [hal, portability, design]
difficulty: 2
status: draft
prerequisites: [kb-function-pointers]
next: [kb-firmware-testing-strategies]
verified: false
updated: 2026-12-23
aliases: [HAL, board support package, BSP]
sources: [tb-4-21-hal-and-driver-design]
---

# Hardware Abstraction Layers

A hardware abstraction layer (HAL) is an interface that describes what the application needs from hardware ("set the status light", "read temperature") so the code above it does not name registers, pins or vendor functions. It buys portability and, more often valuable, the ability to test logic on a development computer.

```
application logic
    |  interface (your header)
drivers / adapters  <- vendor HAL or direct registers
    |
hardware            (or a fake, in host tests)
```

A vendor HAL such as STM32Cube HAL abstracts the **chip family**. Your own layer abstracts the **board and the application's needs**. A board support package (BSP) holds pin and clock choices for one board.

## Binding methods

| Method | Cost | Swap at |
|---|---|---|
| Same header, different `.c` file | None | Link time |
| Struct of function pointers | Indirect call, small RAM/flash | Run time |
| C++ templates | No indirection; more code per type | Compile time |

```c
#include <stdbool.h>

typedef struct {
    void (*set)(void *ctx, bool on);
    void *ctx;
} led_t;

static inline void led_set(const led_t *led, bool on)
{
    led->set(led->ctx, on);
}

/* Host-side fake */
static void fake_set(void *ctx, bool on) { *(bool *)ctx = on; }

led_t make_fake_led(bool *state)
{
    led_t led = { fake_set, state };
    return led;
}
```

## Pitfalls

- Mirroring the hardware: `gpio_write(port, pin, level)` in application code abstracts nothing about intent.
- Designing for imaginary future chips. Write the interface when there are two users, a test fake counting as one.
- Hiding timing and concurrency. State whether a call blocks, whether it is safe from an interrupt handler, and who owns buffers until a DMA (direct memory access) transfer ends.
- Returning no error from operations that can fail, such as a bus read.
- Letting vendor types leak through the interface, so every caller includes the vendor header.

## Related

- [[hardware-abstraction-pattern]]
- [[dependency-injection-in-c]]
- [[opaque-pointers-and-encapsulation]]
- [[firmware-testing-strategies]]
- [[memory-mapped-io]]
- [[function-pointers]]
- [[separation-of-concerns]]
