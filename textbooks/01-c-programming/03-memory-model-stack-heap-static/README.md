---
id: tb-1-03-memory-model-stack-heap-static
title: "The memory model: stack, heap and static storage"
type: chapter
domain: c
tags: [memory-model, stack, heap, static-storage, storage-duration, linkage, sections, bss, startup, stack-overflow, alignment]
difficulty: 3
status: draft
prerequisites: [tb-1-01-c-foundations-and-build-process, tb-1-02-pointers-arrays-strings]
next: [tb-1-04-dynamic-memory-management, tb-1-05-structs-unions-layout-endianness]
verified: "host examples, exercise solutions, lab skeleton and lab solution built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror, also with -fsanitize=address,undefined) and run on Linux x86-64; examples/mcu built with arm-none-eabi-gcc 13.2 and run under QEMU 8.2 -M lm3s6965evb; nothing built or run on macOS; not hardware-tested"
updated: 2026-12-22
---

# 1.03 — The memory model: stack, heap and static storage

> **Why this matters**
> Every C object lives somewhere, for some span of time, and the language checks neither. A
> pointer to a dead local, a recursion one level too deep, or a lookup table that silently
> occupies RAM instead of flash all compile cleanly and fail later, far from the cause. A
> desktop operating system catches some of these for you; a microcontroller catches none.
> Knowing where each object is placed and when it dies is what lets you read a `size`
> report, defend a stack size, and debug corruption instead of guessing.

## Learning objectives

After this chapter you can:

- State the storage duration, linkage and scope of any declaration and predict the section
  (`.text`, `.rodata`, `.data`, `.bss`) or region (stack, heap, thread-local) it lands in.
- Read `size`, `nm` and `objdump -h` output and match addresses printed by a running
  program to `/proc/self/maps`.
- Explain load address versus run address and say exactly what startup code must do before
  `main` on a microcontroller.
- Describe what a stack frame contains and how a call and a return use it under x86-64
  System V and the Arm AAPCS, without reading assembly.
- Compute a worst-case stack depth, measure real usage with `-fstack-usage` and a painted
  stack, and explain why a stack overflow crashes on Linux but corrupts silently on an MCU.
- Recognise and fix lifetime bugs: returning the address of a local, sharing a static
  buffer, modifying a string literal, sizing a stack array from untrusted input.
- Keep module state private with file-scope `static` and an accessor interface.

## Prerequisites and where this leads

You need [1.01 — C foundations and the build process](../01-c-foundations-and-build-process/README.md)
(translation units, object files, the linker) and
[1.02 — Pointers, arrays and strings](../02-pointers-arrays-strings/README.md).

Later chapters go deeper:
[1.04](../04-dynamic-memory-management/README.md) covers the heap itself;
[1.05](../05-structs-unions-layout-endianness/README.md) covers alignment *inside* a struct;
[1.08](../08-preprocessor-linkage-and-qualifiers/README.md) covers `static`, `extern`,
`const` and `volatile` as language rules;
[3.03](../../03-machine-level/03-arm-assembly/README.md) and
[3.07](../../03-machine-level/07-linkers-loaders-and-object-files/README.md) show the exact
instructions of a call and full linker scripts;
[4.02](../../04-embedded-systems/02-bare-metal-programming-and-startup/README.md) builds
the startup code you meet here in miniature; and
[6.04](../../06-linux-networking-systems/04-virtual-memory/README.md) explains how the
kernel constructs the address space this chapter only inspects.

## 1. Three questions about every object

An **object** in C is a region of storage that can hold a value: a variable, an array
element, a block returned by `malloc`. Its declaration fixes the answers to three
independent questions:

1. **Storage duration** — *when* does the storage exist?
2. **Linkage** — can *other translation units* refer to the same object by name?
3. **Scope** — in which part of the source text is the *name* visible?

Scope is a compile-time property of names and never affects memory. Duration decides
where the object is placed. Linkage decides whether the linker exports a symbol for it.

### 1.1 The four storage durations

C11 defines exactly four (section 6.2.4 of the standard):

| Duration | Storage exists | Declared by | Value if not initialised |
|---|---|---|---|
| **static** | from before `main` until the program ends | any file-scope object; a block-scope object declared `static` | zero |
| **automatic** | from entry to the enclosing block until that block exits | a block-scope object without `static`; parameters | **indeterminate**: whatever bytes were there |
| **allocated** | from `malloc`/`calloc`/`realloc` until `free` | a library call, not a declaration | indeterminate (`calloc`: zero bits) |
| **thread** | for the life of one thread; one instance per thread | `_Thread_local` | zero |

The **lifetime** of an object is the part of the run during which its storage is
guaranteed to exist. This chapter hangs on one rule: referring to an object outside its
lifetime is undefined behaviour, and a pointer to it becomes indeterminate when the
lifetime ends. The pointer's bits do not change; what ends is the guarantee about what is
stored there.

### 1.2 Linkage and the two meanings of `static`

| Declaration | Duration | Linkage | Name visible |
|---|---|---|---|
| `int g;` at file scope | static | **external**: one object shared by every file that declares `extern int g;` | rest of the file |
| `static int s;` at file scope | static | **internal**: private to this translation unit | rest of the file |
| `static int n;` in a function | static | **none** | that block |
| `int x;` in a function | automatic | none | that block |

`static` at file scope changes *linkage* (the duration was already static). `static` inside
a function changes *duration* (the linkage was already none). Functions follow the same
linkage rule.

With internal linkage two files may each define `static int s_file_counter;` and get two
different objects (the worked example prints both). With external linkage the linker must
find exactly one definition: two give "multiple definition", none "undefined reference".

### 1.3 From duration to a place in memory

The standard never mentions sections or stacks. Every mainstream toolchain implements the
durations the same way:

```mermaid
flowchart TD
    A["An object"] --> B{"Storage duration?"}
    B -->|automatic| S["Stack frame of its function<br/>or a CPU register"]
    B -->|allocated| H["Heap, managed by malloc and free"]
    B -->|thread| T["Thread-local block<br/>one copy per thread"]
    B -->|static| C{"const, with a<br/>constant initialiser?"}
    C -->|yes| RO[".rodata<br/>read-only, flash on an MCU"]
    C -->|no| Z{"Initialiser present<br/>and not all zero?"}
    Z -->|yes| D[".data<br/>RAM, initial values stored in the image"]
    Z -->|no| BSS[".bss<br/>RAM, zero-filled at startup,<br/>no bytes in the image"]
    F["A function"] --> TX[".text<br/>machine code"]
```

Two caveats. An automatic object has a stack address only if its address is needed or it
does not fit in a register. And `const` puts an object in `.rodata` only when it has
static duration: a `const` local is an ordinary stack object you may not assign to.

## 2. Sections: what the executable file contains

The compiler sorts everything it generates into **sections**, named byte ranges with
attributes, and the linker concatenates same-named sections from all object files.

| Section | Contents | Writable | Bytes in the file |
|---|---|---|---|
| `.text` | machine code | no | yes |
| `.rodata` | `const` statics, string literals, compiler tables | no | yes |
| `.data` | statics with a non-zero initialiser | yes | yes (the initial values) |
| `.bss` | statics with no initialiser or an all-zero one | yes | **no**: only a size |

`.bss` exists for economy. `static uint8_t buffer[65536];` needs 64 KiB at run time, but
storing 65,536 zeros would enlarge the file or flash image for no information. The section
header records only a size, and whoever prepares memory before `main` zero-fills the
range. Give the array one non-zero initialiser (`= {1}`) and it moves to `.data`, with
all 65,536 bytes stored.

The stack and the heap are **not sections of the file**. They are regions set up at run
time: by the kernel and C library on a hosted system, by the linker script and startup
code on a microcontroller.

### 2.1 Three tools

All three are GNU binutils; a cross toolchain ships them with a prefix
(`arm-none-eabi-size`, ...).

**`size`** prints three totals that are categories, not section names: `text` is
everything read-only (code *and* `.rodata`), `data` is initialised writable data, `bss` is
zero-initialised data. For a microcontroller this is the capacity report:

$$\text{flash used} = \text{text} + \text{data} \qquad \text{static RAM used} = \text{data} + \text{bss}$$

`data` counts in both because those bytes exist in two places (section 4).

**`nm`** lists symbols with a class letter: `T`/`t` code, `R`/`r` read-only data, `D`/`d`
initialised data, `B`/`b` `.bss`; upper case is external linkage, lower case internal.
`nm -n` sorts by address.

**`objdump -h`** prints the section table: size, two addresses (VMA and LMA, section 4),
file offset and alignment.

macOS uses Mach-O instead of ELF: `__TEXT,__text` for code, `__TEXT,__cstring` and
`__TEXT,__const` for constants, `__DATA,__data` and `__DATA,__bss` for writable data.
`size -m` and `otool -l` replace `size` and `objdump -h`, and `nm` prefixes C names with
an underscore. (Not run on a Mac for this chapter.)

## 3. A Linux process: one private address space

When a program starts on Linux, the kernel creates a **virtual address space** for the
process and *maps* pieces of the executable file into it: pages are associated with the
file and read on first touch, not copied up front.

```mermaid
flowchart TB
    K["Kernel space, not accessible from user code"]
    ST["Stack of the main thread, grows DOWN"]
    G1["unmapped guard gap"]
    MM["Memory mappings: shared libraries, large malloc blocks,<br/>thread stacks, thread-local blocks"]
    HP["Heap, grows UP: small malloc blocks"]
    BS[".bss: anonymous zero pages"]
    DA[".data: private writable copy of file pages"]
    RO[".rodata: read-only file pages"]
    TX[".text: read-only executable file pages"]
    LO["Low addresses: page 0 unmapped so that NULL faults"]
    K --- ST --- G1 --- MM --- HP --- BS --- DA --- RO --- TX --- LO
```

The order is conventional; the absolute addresses are not. **Address-space layout
randomisation** (ASLR) places the stack, the mappings, the heap and (for the now-default
position-independent executables) the program itself at a random base on every run.
Distances *within* one mapping stay constant, so `nm` can print offsets.

Each region gets page permissions from its section's attributes, and the
memory-management unit (MMU) checks every access: writing to `.rodata` faults.

The live map of a process is the text file `/proc/<pid>/maps` (`/proc/self/maps` from
inside): one line per mapping with address range, permissions, file offset, device, inode
and the backing file or a tag such as `[heap]`. macOS has no `/proc`; use `vmmap <pid>`.

Three details explain what the worked example shows:

- **The heap is not one region.** The C library gets small blocks by extending the
  `[heap]` mapping and large ones (glibc: from 128 KiB) as separate anonymous mappings.
- **The stack is mapped lazily.** Its limit is a resource limit (`ulimit -s`, typically
  8 MiB), but pages are mapped only as the stack pointer reaches them.
- **Thread storage is neither.** The initial image of a `_Thread_local` object is in the
  file (`.tdata`, or `.tbss` for zeros); each thread gets a private copy, and each extra
  thread also gets its own stack mapping with its own guard page.

## 4. A microcontroller: flash, RAM and two addresses

A microcontroller has no kernel, no loader and no virtual memory: addresses are physical
and the map is fixed by the silicon. The planned STM32F446RE has 512 KiB of flash at
`0x08000000` and 128 KiB of RAM at `0x20000000` (`FLASH_BASE` and `SRAM1_BASE` in the
vendored CMSIS header; sizes from the datasheet). The Cortex-M3 that QEMU emulates here
has 256 KiB of flash at `0x00000000` and 64 KiB of RAM at `0x20000000`.

**Flash** keeps its contents without power and is read-only to the running program; code
executes directly from it. **RAM** is writable and holds unpredictable values at power-on.
That asymmetry is a problem for exactly one section:

- `.text` and `.rodata` never change: they stay in flash.
- `.bss` is all zeros: it needs RAM but no stored bytes.
- `.data` must be **writable** (so it runs in RAM) and must have **defined values after
  power-on** (so those values must be stored in flash).

The linker therefore gives every section two addresses: the **VMA** (virtual memory
address; on an MCU, the *run address*), where code expects the bytes to be, and the
**LMA** (load memory address), where the bytes sit in the programmed image. They are equal
for `.text` and `.rodata`. For `.data` the VMA is in RAM and the LMA in flash, and code
that runs before `main` copies one to the other.

```mermaid
flowchart LR
    subgraph FLASH["Flash: non-volatile, read-only at run time"]
        direction TB
        V["vector table: initial SP, reset address"]
        T[".text: code, executed in place"]
        R[".rodata: constants, read in place"]
        DI["initial values of .data, at its LMA"]
    end
    subgraph RAM["RAM: volatile, garbage at power-on"]
        direction TB
        D[".data, at its VMA"]
        B[".bss"]
        HPM["heap, if any: grows up"]
        STK["stack: grows down from the top"]
    end
    DI -->|"startup copies"| D
    Z["startup writes zeros"] --> B
    V -->|"CPU loads SP at reset"| STK
```

Two consequences. A non-`const` initialised table costs its size **twice**, in flash and
in RAM; adding `const` moves it to `.rodata` and the RAM cost disappears. And RAM has no
enforced boundaries: `.data`, `.bss`, heap and stack are adjacent ranges of one memory,
kept apart only because none is *supposed* to grow into its neighbour.

## 5. Initialization: what happens before `main`

C promises that every static object holds its initial value when `main` starts. Something
has to make that true.

**On a hosted system** the kernel's loader maps `.data` from the file and supplies zero
pages for `.bss`. Control enters the C runtime's entry point (`_start`, in an object
traditionally called `crt0` or `crt1`), which sets up the library, calls `main`, and
passes its return value to `exit`.

**On a microcontroller** you provide that code. A Cortex-M core does two things at reset:
it loads the stack pointer from word 0 of the vector table and the program counter from
word 1. The reset handler does the loader's job:

```c
/* excerpt: examples/mcu/startup.c */
void Reset_Handler(void)
{
    const uint32_t *src = _sidata;
    uint32_t *dst;

    for (dst = _sdata; dst < _edata;) { /* 1. copy .data: flash (LMA) -> RAM (VMA) */
        *dst++ = *src++;
    }
    for (dst = _sbss; dst < _ebss;) { /* 2. zero .bss */
        *dst++ = 0u;
    }
    stack_paint(); /* 3. (optional) paint the stack for later measurement */

    (void)main(); /* 4. only now do C objects have their promised values */
    demo_exit();
}
```

`_sidata`, `_sdata`, `_edata`, `_sbss` and `_ebss` are symbols the linker script defines
at section boundaries; only their addresses mean anything. If this code is missing the
program still links and runs, and every initialised global holds garbage. [Chapter 4.02](../../04-embedded-systems/02-bare-metal-programming-and-startup/README.md)
builds the complete version.

The language rules that make a plain copy sufficient:

- A static object's initialiser must be a **constant expression**, computable without
  running code. `static int n = 3 * 4;` and `static int *p = &other_global;` are fine;
  `static int n = read_sensor();` is a compile error. Every initial value is therefore a
  known byte pattern in the image.
- Because no code runs, C has **no initialization-order problem** between files. (C++
  permits run-time initialisers for globals and pays for it; see
  [Part 2](../../02-modern-cpp/01-cpp-core-language/README.md).)
- A `static` local is initialised **once, before the program starts**, like a global, not
  "on the first call". Its initialiser is never executed at run time.
- A static object without an initialiser is zero. An **automatic** one is indeterminate:
  it holds whatever the last user of those stack bytes left, which is often zero in a
  debug build and something else in release.

## 6. The stack in detail

### 6.1 Why a stack

A function needs memory for one call: parameters, locals, the address to return to, and
registers it must restore. Calls nest strictly, so the most recent call always returns
first. Such last-in, first-out storage needs one register, the **stack pointer** (SP),
marking the boundary between used and free memory. Allocating a frame is one subtraction
and freeing it one addition, which is why automatic storage is far cheaper than `malloc`.

On x86-64, Arm and RISC-V the stack **grows towards lower addresses**: a call decrements
SP. This is an ABI convention, not a law, so the examples detect the direction.

### 6.2 What a frame contains

The block of stack owned by one active call is its **stack frame**:

```text
higher addresses
        +---------------------------+
        |   caller's frame          |
        +---------------------------+  <- SP just before the call
        |   return address          |  where to continue in the caller
        |   saved registers         |  callee-saved registers this function modifies
        |   local variables         |  arrays, structs, anything whose address is taken
        |   padding for alignment   |
        |   outgoing arguments      |  only those that do not fit in registers
        +---------------------------+  <- SP while the function runs
        |   (free)                  |
lower addresses
```

Who puts what where is the **calling convention**, part of the platform's application
binary interface (ABI). The two you need:

| | x86-64 System V (Linux) | Arm AAPCS, 32-bit (Cortex-M) |
|---|---|---|
| First arguments | six in `rdi, rsi, rdx, rcx, r8, r9` | four in `r0`–`r3` |
| Further arguments | stack | stack |
| Return value | `rax` | `r0` (`r0`–`r1` for 64-bit) |
| Return address | pushed on the **stack** by `call` | put in the **link register** `lr` by `bl`; a function that itself calls saves `lr` on the stack |
| Callee must preserve | `rbx, rbp, r12`–`r15` | `r4`–`r11` |
| SP alignment at a call | 16 bytes | 8 bytes (4 at all times) |
| Red zone | 128 bytes below SP | none |

64-bit Arm (an Apple Silicon Mac) follows the Arm scheme with eight argument registers
and 16-byte alignment.

So small arguments and scalar locals usually never reach the stack, and frame sizes change
with optimisation level. On Arm a **leaf function** (one that calls nothing) may need no
frame at all, because its return address stays in `lr`.

The **red zone** lets an x86-64 leaf function use 128 bytes *below* SP without moving
it; kernels are built without it. The AAPCS has none because a Cortex-M interrupt pushes
registers onto the current stack at any instant.

### 6.3 A call and a return

```mermaid
sequenceDiagram
    participant C as Caller
    participant S as Stack
    participant F as Callee
    C->>C: put arguments in registers, extra ones on the stack
    C->>F: call - record the return address, then jump
    F->>S: prologue - save return address and callee-saved registers
    F->>S: prologue - SP = SP - frame size, locals now exist
    F->>F: body runs, result goes into the return register
    F->>S: epilogue - SP = SP + frame size, locals cease to exist
    S->>F: epilogue - restore saved registers
    F->>C: return - jump to the saved return address
```

In the epilogue the locals cease to exist by an **addition to a register**. Nothing is
erased; the bytes keep their values until the next call lays its frame over them. That is
why a dangling pointer to a local often *seems* to work, and why it stops working when
someone inserts an unrelated call. The instructions themselves are in
[chapter 3.03](../../03-machine-level/03-arm-assembly/README.md).

`examples/frames.c` records the address of a local at each level of a recursion. A real
run (gcc 13.3, `-O0`, x86-64):

```text
descend(depth=1): scratch at 0x7ffe46882140
descend(depth=2): scratch at 0x7ffe468820d0  (-112 bytes from its caller's)
descend(depth=3): scratch at 0x7ffe46882060  (-112 bytes from its caller's)
descend(depth=4): scratch at 0x7ffe46881ff0  (-112 bytes from its caller's)
descend(depth=5): scratch at 0x7ffe46881f80  (-112 bytes from its caller's)
checksum 15
the stack grows DOWN (towards lower addresses) on this machine; one frame of descend() is 112 bytes
local of 1st call at 0x7ffe46882174, local of 2nd call at 0x7ffe46882174 -> the same bytes, reused
```

Every frame of one function has the same size, and two consecutive calls from the same
place occupy the *same bytes*. The function declares a 48-byte array and one `unsigned`,
yet a frame is 112 bytes: return address, saved frame pointer, a stack-protector canary
that this distribution's gcc adds, and padding. You get frame sizes by asking the
compiler (section 8.3), not by counting variables.

### 6.4 Variable-length arrays and `alloca`

Since C99 a local array may have a run-time size:

```c
void handle(size_t n)
{
    unsigned char buffer[n];   /* VLA: n bytes carved from this frame at run time */
    /* ... */
}
```

A **variable-length array** (VLA) makes the frame size a run-time value; the non-standard
`alloca(n)` does the same explicitly. Both share three hazards:

1. **No failure path.** `malloc` can return `NULL`. A VLA reports nothing: if `n` is too
   large, SP moves outside the stack and the first write lands wherever that is.
2. **The caller picks the size.** If `n` comes from a packet, a corrupt byte chooses
   your frame size. A size of zero is undefined behaviour too.
3. **Static analysis gives up.** The compiler reports the function's stack use as
   `dynamic`, and no worst-case calculation that includes it has an answer.

`alloca` memory is released only when the *function* returns, so a loop accumulates it.
C11 made VLAs optional and MISRA C forbids them. The alternative is a fixed worst-case
buffer and an explicit size check, as in `bounded_copy()` in `examples/vla_frame.c`.

## 7. Alignment

A type's **alignment requirement** is a power of two $a$: every object of the type must
start at an address that is a multiple of $a$. `_Alignof(type)` yields it (`alignof` with
`<stdalign.h>`). On the 64-bit host used here `char` is 1, `int` 4, `double` and pointers
8, and `max_align_t`, the strictest fundamental alignment, 16.

The reason is hardware. A 4-byte load from a multiple of 4 is one bus access; from an odd
address it straddles two words, which some CPUs do slowly and others refuse with a fault
(a Cortex-M0 always; a Cortex-M3/M4 for some instructions). Compilers place every object
at an aligned address and insert unused **padding** where needed.

Rounding an offset $n$ up to a multiple of a power of two $a$ is the arithmetic behind
every placement:

$$\operatorname{roundup}(n, a) = (n + a - 1) \mathbin{\&} \sim(a - 1)$$

For $n = 13$, $a = 8$: $13 + 7 = 20 = \texttt{0b10100}$, and clearing the low three bits
leaves $\texttt{0b10000} = 16$. For $n = 41$, $a = 16$: $41 + 15 = 56$, low four bits
cleared, $48$.

Alignment appears at three levels:

- **Objects.** Every local and static is aligned for its type. `malloc` cannot know what
  you will store, so it aligns for `max_align_t`.
- **Sections.** A section's alignment is the largest of anything in it (the `Algn` column
  of `objdump -h`; `2**3` means 8). Linker scripts write `ALIGN(4)` so that word-by-word
  startup loops cannot run past a ragged end.
- **The stack pointer.** The ABI requires SP to be a multiple of 16 (x86-64, 64-bit Arm)
  or 8 (32-bit Arm) at every call, so that functions can align locals by fixed offsets.
  Hand-written assembly or a context switch that leaves SP misaligned crashes correct C
  code, classically `printf` with a `double`.

Padding *inside* structs is [chapter 1.05](../05-structs-unions-layout-endianness/README.md).

## 8. Stack overflow

### 8.1 How much stack does a program need?

The stack holds one frame for every function on the current call path. If function $i$
has frame size $f_i$, the worst case is the heaviest path through the call graph:

$$S_{\max} = \max_{\text{call paths } p} \; \sum_{i \in p} f_i$$

On a microcontroller, interrupts borrow the same stack (unless an RTOS gives them their
own). An interrupt can arrive at the deepest point of the main program, so its cost *adds*;
each priority level able to preempt the previous one adds again:

$$S_{\text{total}} = S_{\max}(\text{main}) + \sum_{\text{levels } k} \bigl(F_{\text{exc}} + S_{\max}(\text{handler}_k)\bigr)$$

$F_{\text{exc}}$ is the register frame the CPU pushes on exception entry: 32 bytes on a
Cortex-M without floating-point state, 104 with it, plus up to 4 of alignment.

Recursion makes the sum depend on data. With frame size $f$, fixed overhead $c$ and stack
size $S$, the deepest safe recursion is

$$d_{\max} = \left\lfloor \frac{S - c}{f} \right\rfloor$$

For the microcontroller demo below, $S = 1024$, $c = 48$, $f = 32$:
$d_{\max} = \lfloor 976 / 32 \rfloor = 30$. Depth 31 does not fit. When input controls the
depth (a parser, a tree walk), the bound must be enforced in code or the recursion replaced
by a loop with an explicit fixed-size stack.

### 8.2 What happens when it overflows

**On Linux** the memory below the lowest permitted stack address is unmapped: a guard. The
first access there is a page fault the kernel cannot resolve, and it delivers `SIGSEGV`.
The process dies at the faulting instruction; a shell reports status 139 (128 + signal
11). Two caveats: one frame larger than the guard can step *over* it (compiler stack probing,
`-fstack-clash-protection`, prevents that), and thread stacks can be far smaller than the
main stack (512 KiB by default for secondary threads on macOS).

**On a microcontroller** there is no guard and no kernel. Below the stack is more RAM,
usually the heap or `.bss`, and the push that overflows simply overwrites a variable. No
fault is raised and the function returns normally; later, other code reads a value it
never wrote. It also runs the other way: a legitimate write to that variable now modifies
a saved return address in a live frame, and the *return* jumps to garbage, typically a
HardFault far from the cause. The symptoms move whenever link order changes, because that
changes which variable sits next to the stack.

Defences, cheapest first:

- **Put the stack at the bottom of RAM**, below `.data` and `.bss`. An overflow then runs
  off the start of RAM into unmapped addresses and faults at once.
- **Paint and check** (section 8.3): learn after the fact that the margin is gone.
- **A hardware guard**: a no-access memory-protection-unit (MPU) region at the stack's
  end, or the stack-limit registers of Armv8-M cores.

`-fstack-protector` is often mentioned here but solves a different problem: its canary
detects a buffer overrun *inside* a frame, not a stack that is too small.

### 8.3 Measuring: static analysis and watermarking

Use both; they fail in opposite ways.

**Static: `-fstack-usage`.** gcc and clang write a `.su` file per object file, one line
per function: location, name, frame bytes, qualifier.

```text
main.c:102:43:recurse	32	static
vla_frame.c:20:18:vla_reach	80	dynamic
```

`static` means the size is a compile-time constant; `dynamic` means a VLA or `alloca`, and
the number covers only the fixed part; `dynamic,bounded` means it varies but never exceeds
the number. Summing along the heaviest path gives $S_{\max}$. The numbers are exact but
say nothing about calls through function pointers, library code without `.su` files, or
recursion depth. `-Wstack-usage=N` warns about any function that may exceed N bytes.

**Dynamic: watermarking.** At startup, fill the unused stack with a known pattern. Later,
scan from the *lowest* address upward; words still holding the pattern were never touched,
and everything above the first changed word was used at some time. That is the
**high-water mark**.

```c
/* excerpt: examples/mcu/main.c */
static uint32_t stack_high_water(void)
{
    const uint32_t *p = _sstack;

    while (p < _estack && *p == STACK_PAINT) {
        p++;
    }
    return (uint32_t)((const uint8_t *)_estack - (const uint8_t *)p);
}
```

Watermarking measures what really happened, interrupts included. Its weakness mirrors the
static method's: it sees only paths that ran, and the rare error path that is the true
worst case is the one it misses. It also detects an overflow only after the damage.

A defensible stack size is the static worst case, confirmed by a long-run watermark that
does not exceed it, plus a margin.

## 9. Lifetime bugs

### 9.1 Returning the address of a local

```c
/* excerpt: examples/bug_return_local.c */
static const char *make_label(int id)
{
    char label[24];

    snprintf(label, sizeof label, "sensor-%d", id);
    return label; /* BUG: label's lifetime ends when this function returns */
}
```

`label` is automatic; its lifetime ends at the closing brace and the returned pointer is
indeterminate before the caller can use it. The bytes still hold the text at that moment,
so printing *immediately* may show the right answer, until the frames of `printf` itself
land on them.

A pointer whose target's lifetime has ended is a **dangling pointer**. The quieter forms
get no reliable compiler warning: storing `&local` in a global or struct that outlives the
function, passing it to a driver or queue that keeps it, or using a pointer to a variable
of an inner block after that block closed (**use after scope**). There are three correct
designs, and choosing among them is choosing *who owns the bytes*:

| Design | Lifetime | Cost |
|---|---|---|
| Caller passes a buffer and its size | the caller decides | one more parameter; the firmware default |
| Return a pointer to a `static` buffer | whole program | one shared buffer: not reentrant, each call overwrites the last |
| Return `malloc`ed memory | until `free` | can fail; caller must free; usually banned in firmware |

### 9.2 Static locals: valid forever, shared by everyone

A `static` local never dangles, which makes it a tempting fix. But there is one instance:
two results cannot coexist, and a call from an interrupt handler corrupts the result the
main loop is reading. `strtok`, `asctime` and `inet_ntoa` are the classic examples, each
later given a caller-buffer replacement. `examples/static_local.c` shows the aliasing.

### 9.3 Constants and string literals

A string literal is a static-duration array in `.rodata` that you must not modify.
`char *p = "HELLO";` points *into* `.rodata`; `char a[] = "HELLO";` creates a writable
array and copies six bytes into it. Writing through `p` is undefined behaviour: a fault on
a hosted OS, no effect or a bus fault on flash. For historical reasons the literal's type
is `char[]`, not `const char[]`, so the compiler stays silent; declare such pointers
`const char *` and build with `-Wwrite-strings`.

On a microcontroller `const` is also a placement decision (section 4): without it a
2 KiB table costs 2 KiB of flash *and* 2 KiB of RAM.

## 10. Global state: costs and discipline

A static-duration object with external linkage is a **global variable**: any function in
any file can read and write it. The costs grow with the program:

- **No invariant can be enforced.** Any line anywhere can store an invalid value.
- **Hidden coupling.** A function's behaviour depends on state missing from its parameter
  list, so it cannot be understood or tested alone, and tests leak state into each other.
- **Not reentrant.** A function using a global cannot safely run in both an interrupt
  handler and the main loop without protection.

Firmware cannot avoid static *storage*: state must outlive calls and the heap is usually
off limits. The discipline is to keep the storage and give up the global *access*:

```c
/* excerpt: solutions/ex09_status.c */
static uint32_t s_uptime_ms;              /* .bss */
static status_level_t s_level;            /* .bss: STATUS_OK is 0 on purpose */
static char s_message[STATUS_MSG_MAX];    /* .bss */
```

File-scope `static` gives internal linkage: the same bytes of `.bss`, but no other file
can name them. The header exports functions (`status_report()`, `status_level()`) instead
of variables. Every write passes through code that can validate it, one breakpoint catches
every change, a `status_reset()` gives tests a clean start, and interrupt protection can
later be added in one place. The price is a function call per access.

When a module needs several instances, put the state in a struct and pass a pointer, as
the lab's `sg_stack_t` and `sb_graph_t` do; the caller then chooses the duration.

## Worked example

Everything is in [`examples/`](examples/): `make`, `make run`, `make test`; `CC=clang` and
`SAN=1` are supported.

### Part 1 — every storage class on Linux

`examples/storage_map.c` (plus a second translation unit, `storage_other.c`) defines one
object of each kind, prints its address, then prints its own `/proc/self/maps`. One run
(gcc 13.3, `-O0`, Linux x86-64; the executable's path is shortened to `./storage_map` and
library mappings are omitted):

```text
code and constants (read-only, from the executable file):
  function main                      0x55eb88928487  .text
  function nested                    0x55eb889282c7  .text
  const int k_limit                  0x55eb88929008  .rodata
  const char k_banner[]              0x55eb88929010  .rodata
  string literal *s_message          0x55eb8892901c  .rodata

static storage (writable, lives for the whole run):
  int g_initialized = 42             0x55eb8892b010  .data
  s_file_counter in storage_map.c    0x55eb8892b014  .data
  s_file_counter in storage_other.c  0x55eb8892b028  .data
  pointer object s_message           0x55eb8892b020  .data
  static local `ticket`              0x55eb8892b018  .data
  int g_zeroed                       0x55eb8892b080  .bss
  s_big_buffer[0]                    0x55eb8892b0a0  .bss
  s_big_buffer[65535]                0x55eb8893b09f  .bss

allocated storage (lives from malloc to free):
  malloc(64)                         0x55eb991852a0  heap
  malloc(8 MiB)                      0x7f3b711ff010  heap or its own mapping

thread storage (one copy per thread):
  _Thread_local t_per_thread         0x7f3b71d4a73c  TLS block of this thread

automatic storage (lives until its block exits):
  local_in_main                      0x7ffe2e3fffd8  stack
  local_array (a copy of a literal)  0x7ffe2e3ffff0  stack
  local in nested(), depth 1         0x7ffe2e3fff84  stack (below its caller)
  local in nested(), depth 2         0x7ffe2e3fff24  stack (below its caller)
  local in nested(), depth 3         0x7ffe2e3ffec4  stack (below its caller)

checks:
  both translation units see one g_initialized: yes
  the two s_file_counter objects are distinct:  yes
  .bss really was zeroed before main:           yes
  k_banner = "storage map", k_limit = 1000, t_per_thread = 5, ticket = 1

/proc/self/maps (start-end perms offset dev inode path):
55eb88927000-55eb88928000 r--p 00000000 fe:00 648125                     ./storage_map
55eb88928000-55eb88929000 r-xp 00001000 fe:00 648125                     ./storage_map
55eb88929000-55eb8892a000 r--p 00002000 fe:00 648125                     ./storage_map
55eb8892a000-55eb8892b000 r--p 00002000 fe:00 648125                     ./storage_map
55eb8892b000-55eb8892c000 rw-p 00003000 fe:00 648125                     ./storage_map
55eb8892c000-55eb8893c000 rw-p 00000000 00:00 0 
55eb99185000-55eb991a6000 rw-p 00000000 00:00 0                          [heap]
7f3b711ff000-7f3b71a00000 rw-p 00000000 00:00 0 
7f3b71a00000-7f3b71a28000 r--p 00000000 fe:00 44                         /usr/lib/x86_64-linux-gnu/libc.so.6
    ... (libc, vdso and dynamic-loader mappings omitted) ...
7f3b71d4a000-7f3b71d4d000 rw-p 00000000 00:00 0 
7ffe2e3e0000-7ffe2e404000 rw-p 00000000 00:00 0                          [stack]
```

`make inspect` on the same binary:

```text
   text	   data	    bss	    dec	    hex	filename
   5682	    712	  65632	  72026	  1195a	storage_map

Idx Name          Size      VMA               LMA               File off  Algn
 15 .text         0000077d  00000000000011a0  00000000000011a0  000011a0  2**4
 17 .rodata       00000559  0000000000002000  0000000000002000  00002000  2**3
 20 .tdata        00000004  0000000000003d64  0000000000003d64  00002d64  2**2
 25 .data         0000002c  0000000000004000  0000000000004000  00003000  2**3
 26 .bss          00010060  0000000000004040  0000000000004040  0000302c  2**5

0000000000000000 d t_per_thread
00000000000012c7 t nested
0000000000001377 t next_ticket
0000000000001487 T main
0000000000002008 R k_limit
0000000000002010 r k_banner
0000000000004010 D g_initialized
0000000000004014 d s_file_counter
0000000000004018 d ticket.0
0000000000004020 d s_message
0000000000004028 d s_file_counter
0000000000004080 B g_zeroed
00000000000040a0 b s_big_buffer
```

Connecting the three views:

- **Load base.** The first mapping starts at `0x55eb88927000` with file offset 0: where the
  kernel put this executable on this run. `nm` gives `main` the offset `0x1487`, and
  $\texttt{0x55eb88927000} + \texttt{0x1487} = \texttt{0x55eb88928487}$, the address the
  program printed, inside the only mapping with `x` permission. `k_limit` at base +
  `0x2008` falls in the third mapping, `r--p`: `.rodata`, enforced by the MMU.
- **`.data`.** `g_initialized` is at base + `0x4010`, in the `rw-p` mapping whose file
  offset `0x3000` matches the `File off` of `.data`. Among its neighbours are the *static
  local* `ticket` (gcc names it `ticket.0` because it has no linkage) and the *pointer*
  `s_message`, whose characters are back in `.rodata`. The two `s_file_counter` entries,
  both lower-case `d`, are internal linkage in action: one name, two objects.
- **`.bss`.** The section is `0x10060` = 65,632 bytes, 65,536 of them the buffer. Its
  `File off` is where `.data` ends and nothing follows it in the file. In memory its first
  bytes share the last file-backed page with `.data` and the rest is the next mapping,
  exactly `0x10000` bytes with no file name: anonymous zero pages.
- **Heap.** `malloc(64)` is `0x2a0` bytes into `[heap]`. The 8 MiB block is 16 bytes into
  a separate anonymous mapping of `0x801000` bytes (8 MiB plus a page) near the libraries.
- **Thread-local.** `nm` shows `t_per_thread` at 0 because a thread-local symbol's value
  is an offset inside the thread's block; the initial value is the 4 bytes of `.tdata`.
- **Stack.** `local_in_main` is inside `[stack]`, currently 144 KiB long although the
  limit is 8 MiB. Each nested call is `0x60` = 96 bytes lower. `local_array` is there too:
  initialised *from* a literal, but a separate writable copy.

Run it twice: every address changes, every relationship stays.

### Part 2 — the same model on a microcontroller

`examples/mcu/` is a bare-metal program for QEMU's `lm3s6965evb` machine (Cortex-M3):
linker script, startup file, demo. `make mcu-run` (needs `arm-none-eabi-gcc` and
`qemu-system-arm`) printed the following; QEMU adds one unrelated line of its own, `Timer
with period zero, disabling`.

```text
== memory map from the linker script ==
.data load address (LMA)   0x00000a6c  flash
.data run address  (VMA)   0x20000000  RAM
.data end                  0x20000004
.bss start                 0x20000004  RAM, zeroed by startup
.bss end                   0x20000058
stack lowest address       0x20000058  RAM
stack top = initial SP     0x20000458

== where objects live ==
function main              0x0000024d  flash (.text); bit 0 = Thumb
const k_gain_table         0x00000a64  flash (.rodata)
g_boot_count (= 3)         0x20000000  RAM (.data)
g_ticks (= 0)              0x20000004  RAM (.bss)
g_rx_buffer                0x20000008  RAM (.bss)
g_control                  0x20000048  RAM (.bss), last object
local_in_main              0x2000042c  RAM (stack)
g_boot_count = 3, g_ticks = 0, k_gain_table[3] = 800, g_rx_buffer[63] = 0

== stack watermark (stack size 1024 bytes) ==
high water so far:        72 bytes
after recurse(4):         176 bytes
after recurse(8):         304 bytes
=> one frame of recurse() = 32 bytes; everything else on the path = 48 bytes

== overflow: recurse(32) needs 1072 bytes of a 1024-byte stack ==
before: setpoint_rpm=0x000005dc limit_rpm=0x00000bb8 enabled=0x00000001 fault_count=0x00000000
after:  setpoint_rpm=0xa5a5a5a5 limit_rpm=0xa5a5a5a5 enabled=0xa5a5a5a5 fault_count=0xa5a5a5a5
the recursion returned normally and no fault was raised
high water now:           1024 of 1024 bytes -> the paint is gone: overflow detected after the fact
```

`make mcu-inspect` (symbol list and four small `.su` lines omitted here):

```text
   text	   data	    bss	    dec	    hex	filename
   2668	      4	   1108	   3780	    ec4	demo.elf

Idx Name          Size      VMA       LMA       File off  Algn
  0 .text         0000056c  00000000  00000000  00001000  2**2
  1 .rodata       00000500  0000056c  0000056c  0000156c  2**2
  2 .data         00000004  20000000  00000a6c  00002000  2**2
  3 .bss          00000054  20000004  00000a70  00002004  2**2
  4 .stack        00000400  20000058  00000a70  00002058  2**0

main.c:23:13:put_str	0	static
main.c:90:17:stack_high_water	4	static
main.c:102:43:recurse	32	static
main.c:41:13:put_dec	24	static
main.c:30:13:put_hex	8	static
main.c:55:13:put_line	16	static
main.c:117:13:show_control	8	static
main.c:131:5:main	40	static
startup.c:60:6:Reset_Handler	8	static
```

- **Load versus run address.** For `.text` and `.rodata`, VMA = LMA. For `.data` the VMA
  is `0x20000000` and the LMA `0x00000a6c`, directly after `.rodata`
  ($\texttt{0x56c} + \texttt{0x500} = \texttt{0xa6c}$). `g_boot_count` printed 3 only
  because `Reset_Handler` copied 4 bytes from `0xa6c` to `0x20000000`; `g_ticks` printed 0
  only because it zeroed `0x20000004`–`0x20000058`.
- **Capacity.** Flash = text + data = 2668 + 4 = 2672 bytes. Static RAM = data + bss =
  4 + 1108 = 1112 bytes, 1024 of which is the stack region this script declares.
- **`main` is at an odd address.** On Cortex-M, bit 0 of a function pointer is the Thumb
  flag, not part of the address; the code is at `0x24c`.
- **Static analysis equals measurement.** Before any recursion the watermark reads 72. The
  deepest path so far is `Reset_Handler` → `main` → `put_line` → `put_hex` → `put_str`:
  $8 + 40 + 16 + 8 + 0 = 72$ from the `.su` lines. The compiler says a frame of `recurse`
  is 32 bytes; the watermark says $(304 - 176)/4 = 32$.
- **The overflow.** `recurse(32)` needs $48 + 32 \times 32 = 1072$ bytes, 48 more than
  exist. The 48 bytes below `_sstack` are all of `g_control` (`0x20000048`–`0x20000057`)
  and the top 32 bytes of `g_rx_buffer`. The setpoint went from 1500 (`0x5dc`) to
  `0xa5a5a5a5`, the fill value of a local array in the deepest frame. The recursion
  returned, nothing faulted, the program carried on. The only evidence is the watermark.

### Part 3 — the deliberate crashes and what catches them

**Stack overflow on Linux** (`make overflow`); each frame of `dive()` holds about 1 KiB:

```text
stack size limit of this shell (ulimit -s, KiB): 8192
depth    5000  stack used so far:  5438912 bytes
depth    6000  stack used so far:  6526912 bytes
depth    7000  stack used so far:  7614912 bytes
exit status: 139  (128 + signal number when killed by a signal)
```

$5{,}438{,}912 / 4999 = 1088$ bytes per frame, so 8 MiB holds at most
$\lfloor 8{,}388{,}608 / 1088 \rfloor = 7710$ frames. Under
`gdb -batch -ex run -ex 'bt -4' ./bug_stack_overflow` (first frame's argument list
shortened):

```text
Program received signal SIGSEGV, Segmentation fault.
0x00005555555551b8 in dive (depth=<error reading variable: Cannot access memory at address 0x7fffff7fed18>, ...) at bug_stack_overflow.c:26
#7694 0x000055555555529f in dive (depth=3, max_depth=100000000) at bug_stack_overflow.c:41
#7695 0x000055555555529f in dive (depth=2, max_depth=100000000) at bug_stack_overflow.c:41
#7696 0x000055555555529f in dive (depth=1, max_depth=100000000) at bug_stack_overflow.c:41
#7697 0x000055555555531d in main (argc=1, argv=0x7fffffffb698) at bug_stack_overflow.c:54
```

It died entering frame 7697, 13 short of the estimate: the stack also holds environment
strings, `argv` and the C runtime's frames. The debugger signature of a stack overflow is
a fault at a function's *opening brace*, unreadable arguments and a backtrace thousands
of frames long. `make SAN=1 overflow` names it:

```text
==19769==ERROR: AddressSanitizer: stack-overflow on address 0x7ffc8571de28 (pc 0x55bc8d55e341 bp 0x7ffc8571e330 sp 0x7ffc8571de10 T0)
```

**Returning a local, direct form** (`make bug-return-local`): gcc, then clang, both
refusing under `-Werror`:

```text
bug_return_local.c:17:12: error: function returns address of local variable [-Werror=return-local-addr]
bug_return_local.c:17:12: error: address of stack memory associated with local variable 'label' returned [-Werror,-Wreturn-stack-address]
```

**Dangling pointer, indirect form** (`make bug-dangling`). `bug_dangling.c` passes the
address of a local to a function that stores it; neither compiler warns at `-O0`. The
program's one output line, from each compiler:

```text
gcc 13.3:   reading: 3300 mV on channel 2 (expected 3300 mV on channel 2), work = -64000
clang 18.1: reading: -1000 mV on channel -1000 (expected 3300 mV on channel 2), work = -64000
```

The gcc build prints the *right answer*: its frame layout happened to leave those eight
bytes alone. Undefined behaviour in practice is correctness that depends on the compiler.
`make SAN=1 bug-dangling` removes the luck in both builds (paths shortened):

```text
==11004==ERROR: AddressSanitizer: stack-use-after-return on address 0x7fdc4d500024 at pc 0x563f8b9d1921 bp 0x7ffc1aaa27c0 sp 0x7ffc1aaa27b0
READ of size 4 at 0x7fdc4d500024 thread T0
    #0 0x563f8b9d1920 in main .../examples/bug_dangling.c:61
Address 0x7fdc4d500024 is located in stack of thread T0 at offset 36 in frame
    #0 0x563f8b9d1312 in sample_adc .../examples/bug_dangling.c:29
  This frame has 1 object(s):
    [32, 40) 'r' (line 30) <== Memory access at offset 36 is inside this variable
```

gcc can also see it statically once it inlines: `make bug-dangling-O2` reports
`error: using a dangling pointer to 'r' [-Werror=dangling-pointer=]`. Build with
optimisation in CI even if you debug at `-O0`.

**Writing to a literal** (`make bug-rodata`) prints `array copy modified: JELLO` for the
stack copy, then dies with a segmentation fault on the write into `.rodata`.

One caution: AddressSanitizer moves address-taken locals to a separate "fake stack", so
under `SAN=1` the stack addresses these programs print are not real. Study layouts in a
normal build; hunt bugs in a sanitizer build.

## Common mistakes

1. **Returning or storing the address of a local.**
   *Symptom:* data is right when used at once and garbage after another call; behaviour
   changes with compiler or optimisation level.
   *Cause:* the object's lifetime ended; later frames reuse its bytes.
   *Fix:* caller-supplied buffer, or deliberately chosen static or allocated storage.
   *Catch it earlier:* `-Wall -Werror`, a gcc `-O2` build (`-Wdangling-pointer`),
   AddressSanitizer in tests, and review of every `&local` that outlives its block.

2. **A large local array or deep recursion on a small stack.**
   *Symptom (MCU):* unrelated variables change, behaviour shifts when code is added
   elsewhere, occasional HardFault with a nonsensical return address.
   *Cause:* the stack grew into `.bss` or the heap and nothing stopped it.
   *Fix:* make big buffers `static`, bound or remove recursion, size the stack from
   numbers.
   *Catch it earlier:* `-Wstack-usage=N` in the build, `.su` review, a painted stack
   checked periodically, stack at the bottom of RAM or an MPU guard.

3. **Using two results of a function that returns its static buffer.**
   *Symptom:* `printf("%s %s", f(a), f(b))` prints one string twice; which one differs
   between gcc and clang.
   *Cause:* one buffer, overwritten by the later call; argument evaluation order is
   unspecified.
   *Fix:* caller-supplied buffers.
   *Catch it earlier:* document "returns pointer to static storage" in the header and ban
   such functions from interrupt and multi-thread paths.

4. **Forgetting `const` on tables and messages.**
   *Symptom:* the `data` column of `size` and RAM use are far larger than expected.
   *Cause:* an initialised non-`const` static is `.data`: flash for the image plus RAM for
   the copy.
   *Fix:* `static const`; for string tables `const char *const table[]`.
   *Catch it earlier:* check `size` and `nm -S --size-sort` after each feature and keep
   the `size` report in CI.

5. **Modifying a string literal.**
   *Symptom:* segmentation fault on an innocent-looking assignment; on an MCU the write
   has no effect or faults.
   *Cause:* literals live in read-only memory; `char *p = "..."` hid that.
   *Fix:* `char a[] = "..."` for a writable copy, `const char *` otherwise.
   *Catch it earlier:* `-Wwrite-strings`.

6. **Sizing a stack array from external input.**
   *Symptom:* corruption only with certain packets; stack analysis reports `dynamic`.
   *Cause:* a VLA or `alloca` with an unchecked length and no failure path.
   *Fix:* fixed worst-case buffer and a length check that returns an error.
   *Catch it earlier:* `-Werror=vla` and `-Walloca` project-wide.

7. **Sizing the stack from a debug build.**
   *Symptom:* the measured margin disappears in the release build, or the reverse.
   *Cause:* frame sizes depend on optimisation level, compiler version and flags;
   inlining merges frames.
   *Fix:* measure the configuration you ship; re-measure when the toolchain changes.
   *Catch it earlier:* generate `.su` files in the release build and leave a watermark
   check in the firmware permanently.

## In industry

- **RTOS task stacks.** Every RTOS task has its own fixed stack, so "how big?" is asked
  per task. FreeRTOS fills each stack with a known byte at creation, reports the remaining
  margin through `uxTaskGetStackHighWaterMark()`, and can call an overflow hook
  (`configCHECK_FOR_STACK_OVERFLOW`). Zephyr has equivalent facilities. See
  [chapter 4.17](../../04-embedded-systems/17-rtos-fundamentals-and-freertos/README.md).
- **Coding standards encode this chapter.** MISRA C:2012 forbids recursion (Rule 17.2),
  VLAs (18.8), `<stdlib.h>` allocation (21.3) and copying the address of an automatic
  object to anything that outlives it (18.6), and asks for internal linkage and block
  scope wherever possible (8.7–8.9). Each targets a failure that a small target cannot
  detect at run time.
- **The Linux kernel** runs each thread on a fixed 16 KiB stack (x86-64), bans VLAs and
  ships `scripts/checkstack.pl` to list the largest frames.
- **Certified software must demonstrate a stack bound.** Tools combine frame sizes with
  the call graph: gcc's `-fstack-usage` and `-fcallgraph-info`, the open-source
  `puncover`, commercial analysers. The lab builds the core of one.
- **Sanitizers in CI.** Host tests built with `-fsanitize=address,undefined` are the
  cheapest detector of the bugs in section 9.

## Reading the documentation

- **The C standard.** The free final draft of C11 is WG14 document N1570. Read 6.2.4
  "Storage durations of objects", 6.2.2 "Linkages of identifiers", 6.7.9 "Initialization",
  6.7.6.2 "Array declarators" (VLAs) and 5.1.2 "Execution environments" (program startup;
  5.1.2.1 is the freestanding case, which is firmware).
- **Your platform's ABI.** Cortex-M: *Procedure Call Standard for the Arm Architecture*
  (AAPCS32, IHI 0042), the parts on core registers and on the stack. x86-64: *System V
  Application Binary Interface, AMD64 Architecture Processor Supplement*, section 3.2
  "Function Calling Sequence".
- **GCC manual.** Look options up in the Option Index: `-fstack-usage`, `-Wstack-usage`,
  `-Wframe-larger-than`, `-Wvla`, `-Walloca`, `-Wdangling-pointer`. The "Instrumentation
  Options" page covers the sanitizers and `-fstack-protector`.
- **GNU ld and binutils.** In the ld manual's "Linker Scripts" chapter read "Output Section
  LMA" (the `AT>` syntax of `examples/mcu/link.ld`), "MEMORY Command" and the builtin
  `LOADADDR`. *GNU Binary Utilities* documents `size`, `nm` (with the table of symbol
  letters) and `objdump`.
- **Linux man pages.** `proc(5)` for `/proc/<pid>/maps`, `getrlimit(2)` for
  `RLIMIT_STACK`, `sigaltstack(2)` for the alternate signal stack of exercise 11.
- **Your microcontroller.** The *datasheet* gives the flash and RAM sizes of the exact
  part; the *reference manual* (RM0390 for the STM32F446) has a "Memory map" section with
  the address of every region. Exception entry and the stacked frame are documented by
  Arm (the Cortex-M4 generic user guide, or the Armv7-M Architecture Reference Manual),
  not by the chip vendor.
- **Your own build.** The linker map file (`-Wl,-Map=out.map`) lists every input section
  and every linker-script symbol with its address.

## Practical lab

[`lab.md`](lab.md) — **A stack budget you can defend** (2–3 hours). You implement two
heap-free C modules against given headers and tests: a stack *gauge* (paint a region, read
its high-water mark) and a stack *budget* calculator (parse `.su` lines, record a call
graph, compute the worst-case depth, detect recursion). The last test feeds it the real
`.su` output of this chapter's microcontroller demo and expects the measured 72 bytes.
The skeleton in `lab/` builds and fails `make test`; you make it pass.

## Exercises

[`exercises.md`](exercises.md) has twelve exercises, one to four stars. Worked solutions
are separate, in `solutions/solutions.md`, with compiled source in `solutions/`. Attempt
each exercise before opening that directory.

## Knowledge check

[`quiz.yaml`](quiz.yaml) — 14 questions. Run `eng quiz tb-1-03-memory-model-stack-heap-static`.
Flashcards are in [`flashcards.yaml`](flashcards.yaml).

## Interview questions

Model answers, key points and follow-ups are in [`interview.yaml`](interview.yaml).

1. Where does each of these live: an initialised global, an uninitialised global, a
   `static` local, a `const` global, a string literal, a local array, a `malloc`ed block?
2. What happens between reset and `main()` on a microcontroller?
3. What is wrong with returning a pointer to a local array, and why does it sometimes
   appear to work?
4. How do you decide the stack size for a bare-metal image or an RTOS task?
5. A device corrupts a global variable about once a day. How do you determine whether a
   stack overflow is the cause?
6. What are the two meanings of `static` in C?
7. What is `.bss`, and how do the `size` columns map to flash and RAM?
8. Why do embedded coding standards ban variable-length arrays and `alloca`?
9. Why does a stack overflow segfault on Linux but usually not fault on a Cortex-M?

## Summary

- Every object has a **storage duration** (static, automatic, allocated, thread) that
  fixes its lifetime; using it outside that lifetime is undefined behaviour even though
  the bytes are still there.
- **Linkage** is a separate property: `static` at file scope changes linkage, `static` in
  a function changes duration.
- Code goes to `.text`, constants to `.rodata`, initialised statics to `.data`, zero
  statics to `.bss`, automatics to stack frames, allocated objects to the heap.
- `.bss` has a size but no bytes in the image. On a microcontroller `.data` has a load
  address in flash and a run address in RAM; startup code copies `.data` and zeroes `.bss`
  before `main`. Flash = text + data; static RAM = data + bss.
- A stack frame holds the return address, saved registers and locals of one call. It is
  freed by adjusting the stack pointer, so its bytes keep their contents until reused.
- Worst-case stack depth is the heaviest call path plus interrupt frames. Measure it
  statically (`-fstack-usage`) and dynamically (a painted stack); never let input choose a
  frame size or a recursion depth.
- A stack overflow is a clean crash on a hosted OS and silent corruption on a
  microcontroller unless you arrange a guard.
- Keep long-lived state `static` at file scope behind functions, and make everything that
  never changes `const` so that it stays in flash.

## References

- ISO/IEC 9899:2011 (C11), final draft N1570, sections 5.1.2, 6.2.2, 6.2.4, 6.2.8, 6.4.5,
  6.7.6.2, 6.7.9. <https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf>
- Kernighan and Ritchie, *The C Programming Language*, 2nd ed., chapter 4 "Functions and
  Program Structure".
- Bryant and O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed.,
  chapters 3, 7 and 9.
- Kerrisk, *The Linux Programming Interface*, chapter 6 "Processes".
- Levine, *Linkers and Loaders*.
- White, *Making Embedded Systems*, 2nd ed.
- Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed.
- Arm, *Procedure Call Standard for the Arm Architecture* (IHI 0042) and *Armv7-M
  Architecture Reference Manual* (DDI 0403). <https://developer.arm.com/documentation>
- *System V Application Binary Interface, AMD64 Architecture Processor Supplement*,
  section 3.2 (cited by title).
- *Using the GNU Compiler Collection (GCC)*, Option Index and "Program Instrumentation
  Options". <https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html>
- *The GNU linker (ld)* and *GNU Binary Utilities*. <https://sourceware.org/binutils/docs/>
- Clang documentation, "AddressSanitizer". <https://clang.llvm.org/docs/AddressSanitizer.html>
- Linux man-pages: proc(5), getrlimit(2), sigaltstack(2), pthread_attr_setstacksize(3).
  <https://man7.org/linux/man-pages/man5/proc.5.html>
- STMicroelectronics RM0390 (STM32F446xx reference manual), "Memory map", and the
  STM32F446xC/E datasheet. Base addresses checked against the vendored `stm32f446xx.h`.
- FreeRTOS kernel documentation: `uxTaskGetStackHighWaterMark()`,
  `configCHECK_FOR_STACK_OVERFLOW`. <https://www.freertos.org>
- MISRA C:2012, *Guidelines for the use of the C language in critical systems*; the rule
  numbers quoted above were not re-checked against the document (unverified).
- macOS details (Mach-O names, `vmmap`, `otool`, 512 KiB thread stacks) are from Apple's
  developer documentation as recalled (unverified).
