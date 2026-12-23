---
id: kb-procedure-debug-stack-overflow
title: "Procedure: debug a stack overflow"
type: procedure
domain: debugging
tags: [procedure, stack, overflow, rtos]
difficulty: 3
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [stack exhaustion]
sources: [tb-1-03-memory-model-stack-heap-static, tb-4-17-rtos-fundamentals-and-freertos]
---

# Procedure: debug a stack overflow

## When to use
Faults or corrupted variables that depend on call depth, on which interrupts fire, or on adding a harmless-looking buffer. Stack overflow is the stack pointer passing the end of the memory reserved for the stack.

## What you need
`.map` file, debug probe, `-fstack-usage` build. Power: board on 3.3 V from USB, never mains.

## Decision path
```mermaid
flowchart TD
  A["Suspect stack"] --> B["Paint stacks and run worst case"]
  B --> C{"Paint fully consumed?"}
  C -->|no| D["Look for other corruption"]
  C -->|yes| E{"Recursion or big locals?"}
  E -->|yes| F["Remove or bound them"]
  E -->|no| G["Enlarge stack, keep margin"]
```

## Steps
1. **Know the limits.** On a host: `ulimit -s` (often 8192 KiB for the main thread; thread stacks are set at creation). On a microcontroller: stack region from the linker script, plus each RTOS (real-time operating system) task's stack. Note that FreeRTOS stack depth is in words, not bytes, on the standard Cortex-M ports.
2. **Catch it in the act.** Host: AddressSanitizer reports `stack-overflow`; `bt` in GDB shows the repeating frames. Target: set a watchpoint on the lowest word of the stack (`watch *(uint32_t*)ADDRESS`). Healthy: never triggers.
3. **Paint and measure.** Fill unused stack with a pattern at start-up, run the worst case, then find how much pattern survives. FreeRTOS does this for you: `uxTaskGetStackHighWaterMark()` returns the minimum free words. Healthy: a comfortable margin (25 % is a common starting point, [[margin-and-derating]]).
4. **Enable RTOS checking:** `configCHECK_FOR_STACK_OVERFLOW` set to 2 and implement `vApplicationStackOverflowHook`. It is a late detector, not a guarantee.
5. **Find the consumers:**

```sh
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -O2 -fstack-usage -c file.c
sort -t"$(printf '\t')" -k2 -n -r *.su | head
```

Healthy: no unexpectedly large frame. Lines marked `dynamic` (variable-length arrays, `alloca`) have no static bound.
6. **Add the call chain**, then interrupt nesting: each preempting level adds its own frame plus the hardware-stacked 8 words, 26 words with floating-point context ([[cortex-m-stack-frames]]). Interrupts use the main stack.
7. **Fix:** move large buffers to static storage, replace recursion with a loop, call `printf` from fewer tasks, then resize.
8. **Guard** on parts with a memory protection unit (MPU): a no-access region below the stack turns silent corruption into an immediate fault.

## Common dead ends
- Enlarging stacks until symptoms stop without measuring.
- Measuring a high-water mark in a run that never took the error path.

## Pitfalls
- Full-descending stacks grow toward lower addresses; on many layouts that is into `.bss`, so the victim is an unrelated global.
- A large local array skips past the checked words entirely.

## Related
[[stack-overflow-detection]], [[stack-usage-analysis]], [[map-files]], [[linker-scripts]], [[procedure-debug-hardfault]], [[memory-corruption-symptoms]]
