---
id: kb-stack-usage-analysis
title: Stack Usage Analysis
type: note
domain: embedded
tags: [stack, memory, analysis]
difficulty: 3
status: draft
prerequisites: [kb-cortex-m-stack-frames]
next: [kb-stack-overflow-detection]
verified: false
updated: 2026-12-23
aliases: [stack depth, stack sizing, high-water mark]
sources: [tb-4-24-firmware-optimization, tb-3-02-arm-cortex-m-architecture]
---

# Stack Usage Analysis

Stack usage analysis finds the largest number of bytes a stack can reach, so it can be sized with margin. On a microcontroller an overflow usually overwrites other RAM silently and fails much later.

## Worst case

$$S_{max} = S_{thread} + \sum_{\text{preemption levels}} \left(S_{frame} + S_{handler}\right)$$

$S_{thread}$ is the deepest call path in normal code. On Cortex-M, exception entry pushes 8 words (32 bytes), or 26 words (104 bytes) when a floating-point context is stacked, plus 4 bytes if needed for 8-byte alignment (see PM0214). Only one handler per priority level can be nested at a time. With separate process and main stack pointers (PSP, MSP), each task stack needs its own frame and saved registers, while handler nesting accumulates on the main stack.

## Static method

GCC writes per-function frame sizes:

```text
gcc -c -Os -fstack-usage file.c      # produces a .su file
gcc -c -Wstack-usage=256 file.c      # warns above the limit
```

Each `.su` line gives the function, bytes, and `static`, `dynamic` or `bounded`. You still have to add them along the call graph; recursion, function pointers and library or assembly code must be handled by hand.

## Measurement: paint and scan

Fill the stack with a pattern at startup, run a stressful workload, count untouched words from the far (low) end.

```c
#include <stddef.h>
#include <stdint.h>

#define STACK_PAINT 0xDEADBEEFu

/* low points at the lowest address of a descending stack. */
size_t stack_unused_words(const uint32_t *low, size_t words)
{
    size_t n = 0;
    while (n < words && low[n] == STACK_PAINT) {
        n++;
    }
    return n;
}
```

This is a high-water mark: it shows what happened in that run, not the worst case. FreeRTOS offers `uxTaskGetStackHighWaterMark()` using the same idea.

## Pitfalls

- Large local arrays and `printf` family calls with floating-point formats.
- Variable-length arrays and `alloca`, which defeat static bounds.
- Forgetting interrupt frames in every task stack.
- A function that reserves a large frame but writes little can skip over a painted region or guard.
- Measuring a debug build and shipping a different optimization level.

## Related

- [[cortex-m-stack-frames]]
- [[stack-overflow-detection]]
- [[procedure-debug-stack-overflow]]
- [[linker-scripts]]
- [[map-files]]
- [[memory-management-in-rtos]]
