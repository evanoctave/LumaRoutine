---
id: kb-cpp-in-embedded
title: "C++ in embedded firmware"
type: note
domain: cpp
tags: [cpp, embedded, firmware]
difficulty: 3
status: draft
prerequisites: [kb-raii, kb-templates-basics]
next: []
verified: false
updated: 2026-12-23
aliases: [embedded C++, freestanding C++]
sources: [tb-2-08-cpp-for-embedded-systems]
---

# C++ in embedded firmware

Embedded C++ means using the features that cost nothing or a known amount on a microcontroller, and switching off or avoiding those that need a heap, large runtime support or unbounded time.

| Feature | Cost on a microcontroller | Usual choice |
|---|---|---|
| classes, RAII, `enum class`, `constexpr`, `std::array`, `std::span` | none beyond the equivalent C | use |
| templates | code per instantiation | use, watch size |
| virtual functions | table in flash, pointer per object | fine in moderation |
| exceptions | unwind tables, runtime, unbounded throw path | `-fno-exceptions` |
| run-time type information (RTTI) | type data for `dynamic_cast`, `typeid` | `-fno-rtti` |
| `vector`, `string`, `function`, `new` | heap, fragmentation | avoid after start-up, or ban |

Flags commonly added to a GCC bare-metal build (Cortex-M4 shown; add the float ABI your project uses):

```
arm-none-eabi-g++ -std=c++20 -mcpu=cortex-m4 -mthumb -ffreestanding
    -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit
    -ffunction-sections -fdata-sections  -Wl,--gc-sections
```

Start-up duties: the reset code must copy `.data`, zero `.bss` and run the constructors listed in `.init_array` before `main`; the linker script must keep that section (`KEEP`).

Allocation-free callback to a member function:

```cpp
struct Button { int presses = 0; void on_press() { ++presses; } };

template <class T, void (T::*M)()>
void trampoline(void* ctx) { (static_cast<T*>(ctx)->*M)(); }

using Callback = void (*)(void*);
inline constexpr Callback on_button = &trampoline<Button, &Button::on_press>;
```

## Pitfalls

- Global constructors never run because start-up code skips `.init_array`; objects stay zeroed.
- Constructors that touch hardware before clocks are configured. Prefer an explicit `init()`.
- `-fno-threadsafe-statics` with a local static first used from both an interrupt and main code.
- Mangled interrupt handler names (missing `extern "C"`).
- Assuming `printf`, iostreams or `<thread>` come free; check the map file.
- A pure virtual call or `delete` can pull in library support code unexpectedly.

## Related

- [[name-mangling-and-extern-c]]
- [[static-initialization-order]]
- [[virtual-functions-and-vtables]]
- [[startup-code]]
- [[linker-scripts]]
- [[map-files]]
- [[memory-pools]]
- [[hardware-abstraction-layers]]
