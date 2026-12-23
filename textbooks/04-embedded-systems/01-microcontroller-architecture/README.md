---
id: tb-4-01-microcontroller-architecture
title: Microcontroller architecture
type: chapter
domain: embedded
tags: [microcontroller, cortex-m4, stm32f446re, memory-map, clock-tree, rcc, reset, boot, nucleo, datasheet]
difficulty: 2
status: draft
prerequisites: [tb-1-06-bit-manipulation, tb-3-01-computer-organization-and-data-representation, tb-3-02-arm-cortex-m-architecture]
next: [tb-4-02-bare-metal-programming-and-startup, tb-4-03-memory-mapped-io-and-registers]
verified: "host examples, lab and exercise solutions built with gcc 13.3 and clang 18.1 (-std=c11 -Wall -Wextra -Wpedantic -Werror, also with -fsanitize=address,undefined) on Linux x86-64 and run; coreid firmware built with arm-none-eabi-gcc 13.2.1 and run under QEMU 8.2.2 -M netduinoplus2 (STM32F405 model); peripheral addresses and RCC enable bits checked mechanically against the vendored CMSIS headers; lab tests fail on the skeleton and pass on the reference solution; not built on macOS; nothing run on physical hardware; datasheet/reference-manual facts not present in the CMSIS headers are marked (unverified)"
updated: 2026-12-22
---

# 4.01 — Microcontroller architecture

> **Why this matters** Every line of firmware you will write is an access to a fixed address,
> timed by a clock you configured, on a chip whose behaviour is specified in four PDF
> documents. If you can picture what is on the die, where each thing sits in the address
> space, which clock feeds it and which document describes it, register-level programming
> stops being guesswork. This chapter builds that picture for the STM32F446RE, the part
> your driver-library, RTOS and bootloader projects all target.

## Learning objectives

After this chapter you can:

- state what is physically on the die of a microcontroller, a microprocessor, an application
  SoC and an FPGA, and predict from that what the software for each looks like;
- draw the inside of a Cortex-M microcontroller: core, flash, SRAM, bus matrix, AHB and APB
  buses, bridges, clock and reset controller, peripherals, debug port;
- decode any 32-bit address on an STM32F446RE into its architectural region, its memory or
  peripheral, its bus and its clock-enable bit, and explain why address 0 shows flash;
- compute SYSCLK, HCLK, PCLK1, PCLK2 and the timer clocks from PLL and prescaler settings,
  check them against the device limits, and explain what a clock change does to a baud rate;
- list the reset sources, the boot modes and the steps from power-up to the first instruction;
- name the supply pins of an STM32 and say what each decoupling capacitor is for;
- find a pin's alternate functions in the datasheet and spot a pin conflict on a board;
- open the right document — datasheet, reference manual, programming manual, errata sheet,
  board user manual — for a given question, and name the section to look in;
- choose a microcontroller for a project from stated requirements.

## Prerequisites and where this leads

You need binary and hexadecimal fluency and bit masks
([1.06 Bit manipulation](../../01-c-programming/06-bit-manipulation/README.md)), the idea of a
CPU executing instructions from memory
([3.01 Computer organization](../../03-machine-level/01-computer-organization-and-data-representation/README.md)),
and a first acquaintance with the Cortex-M core: its registers, modes and exception model
([3.02 Arm Cortex-M architecture](../../03-machine-level/02-arm-cortex-m-architecture/README.md)).
This chapter stays outside the core and looks at the chip around it.

It leads directly to [4.02 Bare-metal programming and startup](../02-bare-metal-programming-and-startup/README.md)
(the linker script and startup code that turn this chapter's memory map into a running
program) and [4.03 Memory-mapped I/O and registers](../03-memory-mapped-io-and-registers/README.md)
(how C reaches the addresses decoded here). Every peripheral chapter after that assumes you can
answer "which bus, which clock, which pin" without help.

The reference platform is the NUCLEO-F446RE. Nothing in this chapter has been run on a physical
board; what was run, was run on a host computer or under QEMU, and each place says which.

## 1. What is on the die: MCU, MPU, SoC, FPGA

A computer needs a processor, memory for the program, memory for data, a clock, a way to start
up, and connections to the outside world. The four families of digital chips you will meet
differ in **which of those are on the silicon die and which are on the board around it** — and
that single fact decides what the software looks like.

| | Microcontroller (MCU) | Microprocessor (MPU) / application SoC | "Wireless SoC" | FPGA |
|---|---|---|---|---|
| Example near you | STM32F446RE; ATmega328P on the Arduino Uno | Broadcom BCM2710A1 in the Raspberry Pi Zero 2 W | ESP32 | any Lattice/Xilinx/Intel part |
| Processor | one small core (Cortex-M4 here) | one or more large cores with caches and an MMU | one or two small cores | none, unless you build or buy one in logic |
| Program memory | on-chip flash (512 KiB) | off-chip: SD card, eMMC, NAND | off-chip SPI flash in the same module | off-chip configuration flash holds the *circuit* |
| Data memory | on-chip SRAM (128 KiB) | off-chip DRAM, hundreds of megabytes and up | on-chip SRAM (hundreds of KiB) | block RAM inside the fabric |
| Clocks, reset, regulators | on-chip | mostly external power-management chip | mostly on-chip | external |
| Peripherals | many, simple: timers, UART, SPI, I2C, ADC | fewer, complex: USB host, display, camera, Ethernet | MCU-like set plus radio | whatever you describe in HDL |
| Starts running after power-up in | microseconds to milliseconds | seconds | tens to hundreds of milliseconds | tens of milliseconds to load the bitstream |

Why the table predicts the software:

**Where code lives decides how it starts.** An MCU's flash is wired to the processor's bus, so
the processor executes instructions straight out of it (*execute in place*, XIP). There is
nothing to load: the first instruction runs a few clock cycles after reset. An application
processor has only a small boot ROM on the die; that ROM must find a storage device,
initialise DRAM and copy a boot loader into it, which loads a kernel, which mounts a
filesystem. The ESP32 sits in between: a ROM boot loader reads a second-stage loader from the
external SPI flash into RAM, and the application is then executed from flash through a cache.

**Whether there is an MMU decides whether there is an operating system in the usual sense.**
A memory management unit translates virtual addresses to physical ones per process; Linux
requires it. A Cortex-M has none. All code — your application, an RTOS kernel, interrupt
handlers — shares one physical address space, and a wild pointer in one task can overwrite
another's data. That is why firmware is a single statically linked image and why
[Part 6](../../06-linux-networking-systems/09-embedded-linux-and-cross-compilation/README.md)
treats embedded Linux as a different discipline.

**How much memory there is decides how you allocate.** With 128 KiB of RAM and no MMU, a
fragmented heap cannot be fixed by swapping or by killing a process. Firmware therefore
prefers static allocation and fixed-size pools.

**How simple the path from pin to instruction is decides how predictable timing can be.** No
caches, no virtual memory and a deterministic interrupt entry mean a Cortex-M4 can promise to
react to a pin change within a known number of clock cycles. An application processor running
Linux cannot.

**An FPGA has no software at all until you put a processor in it.** Its die holds lookup
tables, flip-flops, block RAM and programmable wiring; the "program" is a bitstream that
configures a circuit. You describe hardware
([5.10 FPGA fundamentals](../../05-electronics-hardware/10-fpga-fundamentals/README.md)) rather
than write instructions, and you get true parallelism and nanosecond timing in exchange for
cost, power and a much longer design loop.

Two vocabulary traps. First, *SoC* literally means "system on a chip", which every MCU is; in
practice the word is used for application processors and for radio-integrated chips, and
vendors use it loosely. Ask "what is on the die?" instead of trusting the label. Second, **MPU
means two unrelated things**: *microprocessor unit* (this section) and *memory protection unit*
(an optional block inside a Cortex-M core that restricts access to address ranges, without
translating them). The STM32F446 is not an MPU in the first sense and contains an MPU in the
second.

## 2. Inside a Cortex-M microcontroller

A microcontroller is a processor core licensed from Arm plus everything the chip vendor wraps
around it. For the STM32F446:

```mermaid
flowchart TB
    subgraph CORE["Arm Cortex-M4F core (designed by Arm)"]
        CPU["CPU + FPU"] --- NVIC["NVIC, SysTick, SCB, MPU<br/>(private peripheral bus)"]
        DBG["Debug: SW-DP, AHB-AP, breakpoints, trace"]
    end
    CPU -->|"I-bus: instruction fetch"| MATRIX
    CPU -->|"D-bus: data in the code region"| MATRIX
    CPU -->|"S-bus: everything else"| MATRIX
    DBG -->|"debugger memory access"| MATRIX
    DMA["DMA1, DMA2<br/>(bus masters too)"] --> MATRIX
    MATRIX{{"AHB bus matrix<br/>address decode + arbitration"}}
    MATRIX --> FLASH["Flash interface<br/>512 KiB flash"]
    MATRIX --> SRAM["SRAM1 112 KiB<br/>SRAM2 16 KiB"]
    MATRIX --> AHB1["AHB1 peripherals<br/>GPIOA..H, RCC, CRC, DMA registers"]
    MATRIX --> AHB2["AHB2 peripherals<br/>USB OTG FS, DCMI"]
    AHB1 --> BR1["AHB-to-APB1 bridge"]
    AHB1 --> BR2["AHB-to-APB2 bridge"]
    BR1 --> APB1["APB1 (PCLK1, at most 45 MHz)<br/>USART2/3, UART4/5, I2C1-3, SPI2/3,<br/>CAN1/2, TIM2-7, TIM12-14, PWR, DAC"]
    BR2 --> APB2["APB2 (PCLK2, at most 90 MHz)<br/>USART1/6, SPI1/4, ADC1-3, TIM1, TIM8-11,<br/>SYSCFG, EXTI, SDIO"]
    RCC["RCC: clocks and reset"] -.->|"clock + enable gate to every block"| MATRIX
    PINS(["pins"]) --- AHB1
    PINS --- APB1
    PINS --- APB2
```

*Which peripheral sits on which bus is taken from the base-address macros in
[`stm32f446xx.h`](../../../third_party/cmsis/device-stm32f4/stm32f446xx.h). The matrix topology
is a simplification of the figure in RM0390, "System architecture".*

**The core** executes instructions. It is the part Arm designed and every Cortex-M4 shares:
CPU, optional floating-point unit, the nested vectored interrupt controller (NVIC), the SysTick
timer, the system control block (SCB), the optional memory protection unit, and the debug
logic. Chapter 3.02 covers it.

**The memories.** Flash is non-volatile: it keeps its contents without power, can be read like
ROM at full speed, but is erased in large sectors and written slowly through a controller
(the "flash interface", a peripheral in its own right). SRAM is volatile, fast and symmetric
for reads and writes. An MCU has far more flash than RAM because code and constants are
bigger than live data and because a flash bit is much smaller on the die than an SRAM bit.

**The buses.** The core does not have a wire to each peripheral. It has three *bus master*
interfaces: the I-bus fetches instructions from the code region, the D-bus loads data and
constants from the code region, and the S-bus (system bus) does everything else — SRAM,
peripherals, external memory. Each presents an address, a direction and data, following Arm's
AMBA AHB protocol: an *address phase* in one clock cycle, the *data phase* in the next, with a
ready signal a slow slave can hold low to insert wait cycles.

**The bus matrix** connects several masters to several slaves. It does two jobs. It
*decodes* the address: the upper address bits select exactly one slave — that decoder's truth
table **is** the memory map of section 3. And it *arbitrates*: the core is not the only
master. The DMA controllers (and the debugger, below) can drive the buses too, moving data
between a peripheral and RAM while the core does something else or sleeps
([4.08 DMA](../08-dma/README.md)). When two masters want the same slave in the same cycle,
one waits.

**AHB versus APB.** AHB is fast and pipelined, and its interface logic is comparatively
large. Most peripherals are a handful of slow configuration registers, so they sit on a
simpler bus, APB, in which every transfer takes at least two cycles and nothing is pipelined.
A *bridge* is an AHB slave that turns each AHB transfer into an APB one. The STM32F446 has two
APB buses, which differ in their maximum clock: APB1 ("low speed") and APB2 ("high speed").
You care for one reason: **the bus a peripheral is on determines its clock**, and the clock
determines every baud rate and timer period you compute (section 5).

**RCC** (reset and clock control) generates all clocks, distributes them, and holds an enable
bit for the clock of every peripheral. Section 5 is about it.

**Peripherals** are small digital (sometimes mixed-signal) circuits with registers on one
side and pins on the other. A UART's shift register, a timer's counter, an ADC's
successive-approximation logic: each is hardware that runs in parallel with the core. Firmware
configures it by writing registers, then the hardware does the work.

**The debug access port.** Two pins, SWDIO and SWCLK (PA13 and PA14 on this part), lead to a
*debug port* inside the core, behind which sits an *access port* that is one more bus master.
A debug probe can therefore read and write any address — flash controller registers, RAM,
peripherals — with the core halted, running, or not yet started. That is how a probe programs
flash, how `x/4xw 0x40020000` in GDB shows a GPIO register, and why a chip with blank or
broken firmware can still be recovered. The protocol and its register model are Arm's ADIv5
specification; using it is [3.09 Debugging tools](../../03-machine-level/09-debugging-tools-and-methodology/README.md).

## 3. The memory map

A Cortex-M has a 32-bit address bus: $2^{32}$ byte addresses, 4 GiB. A chip with 512 KiB of
flash and 128 KiB of RAM fills about 0.015 % of that. The rest is used not for storage but for
*organisation*: Arm divides the space into fixed regions, the same on every Armv7-M
processor, and each vendor places its memories and peripherals inside them.

| Address range | Architectural region | Execute | On the STM32F446RE |
|---|---|---|---|
| `0x0000_0000`–`0x1FFF_FFFF` | Code | yes | boot alias at `0x0000_0000`; main flash `0x0800_0000`–`0x0807_FFFF`; system memory (ST boot loader ROM) at `0x1FFF_0000`; OTP bytes `0x1FFF_7800`; unique ID `0x1FFF_7A10`; option bytes `0x1FFF_C000` |
| `0x2000_0000`–`0x3FFF_FFFF` | SRAM | yes | SRAM1 `0x2000_0000` (112 KiB), SRAM2 `0x2001_C000` (16 KiB), contiguous: 128 KiB ending at `0x2001_FFFF`; bit-band alias at `0x2200_0000` |
| `0x4000_0000`–`0x5FFF_FFFF` | Peripheral | never | APB1 `0x4000_0000`, APB2 `0x4001_0000`, AHB1 `0x4002_0000`, AHB2 `0x5000_0000`; bit-band alias at `0x4200_0000` |
| `0x6000_0000`–`0x9FFF_FFFF` | External RAM | yes | external memory through the FMC and QUADSPI controllers |
| `0xA000_0000`–`0xDFFF_FFFF` | External device | never | FMC and QUADSPI control registers at `0xA000_0000` (AHB3) |
| `0xE000_0000`–`0xE00F_FFFF` | Private peripheral bus | never | core peripherals: SysTick `0xE000_E010`, NVIC `0xE000_E100`, SCB `0xE000_ED00`, MPU, FPU, debug; ST's DBGMCU at `0xE004_2000` |
| `0xE010_0000`–`0xFFFF_FFFF` | Vendor-specific | never | unused |

*Regions and their default execute permission: Armv7-M Architecture Reference Manual, "The
system address map". STM32 addresses: `stm32f446xx.h`, except the system-memory and
option-byte addresses, which are from RM0390 "Memory map" and are not in the header
(unverified here).*

### Why a fixed map matters

- **No discovery.** A PC enumerates its hardware at boot. A microcontroller's hardware is
  known when the firmware is *linked*: `USART2` is `0x40004400` on every STM32F446 ever made,
  so the compiler emits a load or store with a constant address and nothing else. The header's
  `#define USART2 ((USART_TypeDef *) USART2_BASE)` costs zero instructions.
- **The core part is identical across vendors.** SysTick, the NVIC and the SCB are at the
  same addresses on an NXP, a Nordic and an ST Cortex-M4. An RTOS context switch or a fault
  handler written against them is portable to all of them. Everything below `0xE000_0000`
  is vendor territory and is not.
- **The linker script is the map, written down.** `FLASH ORIGIN = 0x08000000, LENGTH = 512K`
  and `RAM ORIGIN = 0x20000000, LENGTH = 128K` are this table in linker syntax. Get one
  number wrong and the image is built for a chip that does not exist.
- **Faults become informative.** A crash address of `0x2002_0010` is "just past the end of
  RAM": a stack that started too high or an array index gone wild. A data address of a few
  bytes above `0x0000_0000` is a null pointer plus a struct-member offset. `0x4002_3800` is RCC. You will read
  addresses like this in every debugging session, which is why the worked example builds a
  decoder for them.
- **Default access rules come with the regions.** The peripheral and system regions are
  *execute-never*: a jump into them faults instead of executing register contents as code.

### The alias at address zero

After reset a Cortex-M loads its initial stack pointer from the word at address `0x0000_0000`
and its first program counter from `0x0000_0004`. But the flash is at `0x0800_0000`. ST
resolves this by making a 512 KiB window at address 0 an **alias** — a second set of
addresses that select the same physical cells. Which memory appears there is chosen at reset
by the boot pins (section 6): normally main flash, alternatively the system memory or SRAM.

So the core reads the reset vector through the alias, but the *value* it reads is an address
in the `0x0800_0000` range, because the firmware was linked there. From the first instruction
on, the program runs at the flash's real address. Linking for `0x0800_0000` rather than `0`
means the image does not depend on what the boot mode puts at address 0. One side effect to
remember: because flash is readable at address 0, *reading* through a null pointer does not
fault on this chip — it quietly returns the initial stack pointer. The worked example reads
the same word through both addresses.

### Harvard versus von Neumann, in practice

Textbooks define two machine organisations. A **von Neumann** machine has one memory holding
both instructions and data, one address space, one bus. A **Harvard** machine has separate
instruction and data memories with separate address spaces and buses, so it can fetch an
instruction and access data in the same cycle.

Real microcontrollers split the definition in two, and the two halves have different
consequences:

- **Address spaces.** The AVR in your Arduino Uno is Harvard in the full sense: program
  address `0x0100` and data address `0x0100` are different places, and a normal C pointer can
  only address data space. That is why Arduino code needs `PROGMEM`, `pgm_read_byte()` and
  `F("text")` to keep constants out of the 2 KiB of RAM. A Cortex-M has **one** address space.
  A `const` table is linked into flash and read through an ordinary pointer; code can be
  copied into RAM and executed there (flash-programming routines do exactly this, because
  flash cannot be read while it is being erased).
- **Buses.** The Cortex-M4 nevertheless has separate bus interfaces for instruction fetch and
  for data, as section 2 described, so a fetch from flash and a load from RAM proceed in
  parallel. Arm calls this a "Harvard bus architecture".

So a Cortex-M4 is von Neumann to the programmer and Harvard to the bus designer. The
programmer's view has one more consequence worth remembering: because RAM is executable by
default, a buffer overflow that plants bytes in RAM and redirects a return address can run
them. Marking RAM execute-never is one of the things the memory protection unit is for
([4.26 Firmware security](../26-firmware-security/README.md)).

### Two details you will meet again

**Bit-banding.** The Cortex-M4 in the STM32F4 maps each *bit* of the first mebibyte of the
SRAM and peripheral regions to its own 32-bit word in an alias region (`0x2200_0000`,
`0x4200_0000`). Writing 1 or 0 to that word sets or clears the one bit atomically, without
the read-modify-write sequence an interrupt could split. It is an optional Cortex-M3/M4
feature — absent on Cortex-M0+ and Cortex-M7 — so portable code does not rely on it.
Exercise 7 derives the address formula.

**Endianness.** The core is little-endian: the least significant byte of a 32-bit word has
the lowest address. The 16-bit flash-size value at `0x1FFF_7A22` and the three unique-ID
words at `0x1FFF_7A10` are read accordingly.

## 4. The STM32F446RE, piece by piece

Start with the name; ST encodes the essentials in it (scheme: DS10693, "Ordering
information").

```
STM32  F  446  R  E  T  6
  |    |   |   |  |  |  +-- temperature range: 6 = -40 to +85 C
  |    |   |   |  |  +----- package: T = LQFP
  |    |   |   |  +-------- flash size: E = 512 KiB   (C = 256 KiB)
  |    |   |   +----------- pin count: R = 64         (M = 81, V = 100, Z = 144)
  |    |   +--------------- product line within the family
  |    +------------------- product type: F = general purpose
  +------------------------ Arm-based 32-bit microcontroller
```

| Item | STM32F446RE | Checked against |
|---|---|---|
| Core | Arm Cortex-M4 revision r0p1, with single-precision FPU and MPU | header: `__CM4_REV 0x0001`, `__FPU_PRESENT 1`, `__MPU_PRESENT 1` |
| Maximum core clock | 180 MHz | DS10693 features (unverified here) |
| Interrupt priority bits | 4 (16 levels) | header: `__NVIC_PRIO_BITS 4` |
| Interrupt lines | IRQ 0–96 | header: `IRQn_Type`, last entry `FMPI2C1_ER_IRQn = 96` |
| Main flash | 512 KiB at `0x0800_0000`, 8 sectors: 4 × 16 KiB, 1 × 64 KiB, 3 × 128 KiB | size from header `FLASH_END 0x0807FFFF`; sector layout from RM0390 "Embedded Flash memory interface" (unverified) |
| SRAM | 112 KiB + 16 KiB contiguous, plus 4 KiB battery-backed SRAM | header: `SRAM1_BASE`, `SRAM2_BASE`, `BKPSRAM_BASE` comments |
| Timers | TIM1–TIM14 (TIM2 and TIM5 are 32-bit; TIM1 and TIM8 are advanced-control), two watchdogs, RTC, SysTick | instances from header; widths from DS10693 (unverified) |
| Serial | USART1/2/3/6, UART4/5, SPI1–4, I2C1–3 + FMPI2C1, CAN1/2, USB OTG FS and HS, SDIO, SAI1/2, SPDIF-RX, HDMI-CEC | header base addresses |
| Analog | three 12-bit ADCs, one DAC | header: `ADC1..3`, `DAC`; resolution from DS10693 (unverified) |
| Other | DMA1 and DMA2, CRC unit, camera interface, QUADSPI, FMC; **no** true random number generator | header (no `RNG` definition exists) |
| Package | LQFP64, 10 × 10 mm, 0.5 mm pitch; about 50 I/O pins | DS10693 "Package information" (unverified) |
| Supply | 1.7 V to 3.6 V | DS10693 (unverified) |

Two cautions about that table. A peripheral in the header exists on the *die*; whether its
signals reach a pin depends on the *package*. The 64-pin part has no room for a useful
external memory bus, and several timers lose channels. Only the datasheet's pin tables answer
"can I use X on this package" (section 8). And the numbers marked unverified are the author's
reading of the datasheet from memory: confirm each in DS10693 before you design around it.

The chip also describes itself. `0x1FFF_7A22` holds the flash size in KiB, `0x1FFF_7A10` a
96-bit unique ID programmed at the factory, and `DBGMCU->IDCODE` at `0xE004_2000` a device
and revision code (RM0390, "Device electronic signature" and "Debug support"). Production
firmware uses them for serial numbers and for refusing to run on the wrong part.

## 5. Clocks

Every flip-flop on the die changes state on a clock edge. "Configuring the clock" means
choosing which oscillator drives the system, multiplying it up, dividing it down for each bus,
and switching it on for the peripherals you use.

### Four oscillators

| Source | What it is | Frequency | Why it exists |
|---|---|---|---|
| **HSI** | internal RC oscillator | 16 MHz, factory-trimmed to about ±1 % at 25 °C (unverified) | needs no external parts, starts in microseconds; it is the clock after every reset |
| **HSE** | external crystal, or an external clock signal fed in ("bypass") | 4–26 MHz crystal | accurate to tens of parts per million; required for USB, CAN at high bit rates, Ethernet-class timing |
| **LSI** | internal low-power RC | about 32 kHz, very inaccurate | keeps the independent watchdog and optionally the RTC running when everything else is stopped |
| **LSE** | external 32.768 kHz watch crystal | $2^{15}$ Hz | accurate real-time clock at microamp power; divides to exactly 1 Hz |

An RC oscillator's frequency is set by a resistor and a capacitor on the die, both of which
drift with temperature and voltage. A quartz crystal is a mechanical resonator and is one
hundred to one thousand times more stable. That is the entire trade: accuracy against cost,
board area, start-up time and one more thing that can fail.

### The PLL

The HSE oscillator accepts crystals only up to 26 MHz, yet the core can run at 180 MHz. A
phase-locked loop (PLL) multiplies: it divides the input by $M$, drives a voltage-controlled
oscillator (VCO) until the VCO divided by $N$ matches that, then divides the VCO output for
each consumer.

$$f_\text{VCO} = f_\text{in}\cdot\frac{N}{M} \qquad f_\text{PLLP} = \frac{f_\text{VCO}}{P} \qquad f_\text{PLLQ} = \frac{f_\text{VCO}}{Q}$$

with $M$ = `PLLM` (2–63), $N$ = `PLLN` (50–432), $P$ = `PLLP` ∈ {2, 4, 6, 8}, $Q$ = `PLLQ`
(2–15), all fields of `RCC->PLLCFGR`. The analogue loop only works inside limits (RM0390,
`RCC_PLLCFGR` description; unverified here): $f_\text{in}/M$ between 1 and 2 MHz, and
$f_\text{VCO}$ between 100 and 432 MHz.

Worked numbers, 8 MHz in, 180 MHz wanted: choose $M = 4$ so the VCO input is 2 MHz (the upper
end reduces jitter), $N = 180$ gives $f_\text{VCO} = 360$ MHz, $P = 2$ gives 180 MHz. Now the
catch: USB needs exactly 48 MHz from $f_\text{VCO}/Q$, and $360/48 = 7.5$ is not an integer.
At 180 MHz the main PLL cannot also supply USB. Dropping to 168 MHz ($N = 168$,
$f_\text{VCO} = 336$ MHz, $Q = 7$) can — which is why so many STM32F4 designs run at 168 MHz.
(The F446 has a second PLL, PLLSAI, that can supply the 48 MHz instead.)

### The tree

```mermaid
flowchart LR
    HSI["HSI<br/>16 MHz RC"] --> SRC{"PLLSRC"}
    HSE["HSE<br/>crystal or bypass"] --> SRC
    SRC --> M["÷ PLLM"] --> VCO["VCO<br/>× PLLN"]
    VCO --> P["÷ PLLP"]
    VCO --> Q["÷ PLLQ"] --> USB["48 MHz: USB FS, SDIO"]
    VCO --> R["÷ PLLR"]
    HSI --> SW{"SW<br/>(status: SWS)"}
    HSE --> SW
    P --> SW
    R --> SW
    SW -->|SYSCLK| HPRE["÷ HPRE<br/>1..512"]
    HPRE -->|HCLK| AHB["core, flash, SRAM, DMA,<br/>AHB peripherals, SysTick"]
    HPRE --> P1["÷ PPRE1<br/>1,2,4,8,16"]
    HPRE --> P2["÷ PPRE2<br/>1,2,4,8,16"]
    P1 -->|"PCLK1 ≤ 45 MHz"| A1["APB1 peripherals"]
    P1 --> X1["×1 if PPRE1 = 1<br/>else ×2"] --> T1["timers on APB1"]
    P2 -->|"PCLK2 ≤ 90 MHz"| A2["APB2 peripherals"]
    P2 --> X2["×1 if PPRE2 = 1<br/>else ×2"] --> T2["timers on APB2"]
    LSI["LSI ~32 kHz"] --> IWDG["independent watchdog"]
    LSI --> RTCS{"RTCSEL"}
    LSE["LSE 32.768 kHz"] --> RTCS --> RTC["RTC"]
```

*Field names from `stm32f446xx.h` (`RCC_PLLCFGR_*`, `RCC_CFGR_*`, `RCC_BDCR_RTCSEL`). The
authoritative drawing is the "Clock tree" figure in RM0390, "Reset and clock control (RCC)".*

Continuing the 180 MHz example with the usual prescalers: `HPRE` = 1 gives HCLK = 180 MHz;
`PPRE1` = 4 gives PCLK1 = 45 MHz, exactly at its limit; `PPRE2` = 2 gives PCLK2 = 90 MHz.
Timers get special treatment: when an APB prescaler is anything other than 1, the timers on
that bus are clocked at **twice** the bus frequency (90 MHz on APB1, 180 MHz on APB2 here), so
that dividing the bus down does not cost timer resolution.

Four things in the tree are easy to miss:

- Above 168 MHz the voltage regulator needs help. Before using 180 MHz, enable the PWR clock,
  keep the regulator at its highest voltage scale (`PWR_CR_VOS`), then enable *over-drive*
  (`PWR->CR` `ODEN`, wait for `ODRDY`) and switch to it (`ODSWEN`, wait for `ODSWRDY`). The bit
  names are from `stm32f446xx.h`; the sequence and the 168 MHz threshold are from RM0390,
  "Power controller (PWR)", from memory (unverified here).
- `SW` is the *request* for a system clock source; `SWS` is the *status* that says which
  source is actually in use. Firmware writes `SW`, then waits until `SWS` agrees.
- The flash cannot deliver a word in one cycle at 180 MHz. Before raising HCLK you must tell
  the flash interface to insert wait states (`FLASH->ACR`, field `LATENCY`): on this part one
  more for every 30 MHz at 2.7–3.6 V, so 5 at 180 MHz (RM0390, "Embedded Flash memory
  interface", wait-state table; unverified here). Raise the frequency first and the core
  executes garbage.
- If the HSE crystal stops, the optional clock security system (`RCC_CR_CSSON`) switches back
  to HSI and raises a non-maskable interrupt, so the product can fail safe instead of
  freezing.

### Why peripherals must have their clock enabled

CMOS logic consumes dynamic power $P \approx \alpha\,C\,V^2 f$: it costs energy every time a
node toggles. A timer you never use would still burn power on every clock edge. So RCC puts
an AND gate in each peripheral's clock line, controlled by one bit in `RCC->AHB1ENR`,
`AHB2ENR`, `AHB3ENR`, `APB1ENR` or `APB2ENR` — and **every one of those bits is 0 after
reset**.

A peripheral without a clock is frozen: its registers do not latch what you write. RM0390
states that a peripheral's registers cannot be used while its clock is off; the commonly
reported behaviour is that the access does not fault, the write is lost and a read returns 0
(not verified on hardware here, and QEMU does not model RCC at all). The first step of every driver is therefore the same:

```c
RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;    /* GPIOA is on AHB1: bit 0  */
RCC->APB1ENR |= RCC_APB1ENR_USART2EN;   /* USART2 is on APB1: bit 17 */
```

Which register holds the bit follows from the bus, and the bus follows from the address —
that chain is what the `addr2region` tool in the worked example prints. RM0390 adds a subtle
rule: the enable takes two peripheral-clock cycles to act, so a register write in the very
next instruction can be lost; reading the enable register back once is the usual remedy.

### What the clock choice does to baud rates and timers

Peripherals do not know what time it is. A UART counts clock cycles per bit; a timer counts
clock cycles per tick. Both compute their divider from a frequency *you told the code*:

$$\text{baud} = \frac{f_\text{PCLK}}{16 \cdot \text{USARTDIV}} \qquad f_\text{tick} = \frac{f_\text{TIMxCLK}}{\text{PSC} + 1}$$

For 115200 baud from the 16 MHz reset clock, $\text{USARTDIV} = 16\,000\,000 / (16 \cdot 115200)
= 8.68$. The `BRR` register stores it as a 12.4 fixed-point number: mantissa 8, fraction
$\operatorname{round}(0.68 \cdot 16) = 11$, `BRR = 0x8B`, actual rate $16\,000\,000/139 = 115108$
baud, error −0.08 %. If the firmware later switches PCLK1 to 45 MHz and leaves `BRR` alone, the
line runs at $45\,000\,000/139 = 323741$ baud and the terminal shows garbage. The worked
example tabulates these numbers. Two receivers tolerate a combined mismatch of only a few
percent ([4.10 UART](../10-uart/README.md) derives the bound), which is also why an RC
oscillator's drift matters for a UART and a crystal is mandatory for USB and CAN.

To see a clock instead of trusting arithmetic, RCC can route an internal clock to a pin
(MCO1 on PA8, MCO2 on PC9, selected in `RCC->CFGR`) for an oscilloscope.

## 6. Reset and boot

### Reset sources

RM0390 ("Reset") distinguishes three kinds. A **power reset** happens when the supply rises
through the power-on threshold or falls through the brown-out threshold. A **system reset**
resets the core and nearly all registers and has several triggers: the NRST pin pulled low,
either watchdog expiring, software writing `SYSRESETREQ` to `SCB->AIRCR`, or entry to a
low-power mode that the option bytes forbid. A **backup domain reset** clears the RTC and backup registers and
happens only when requested or when both VDD and VBAT were lost.

After any reset, flags in `RCC->CSR` tell you why: `PORRSTF`, `BORRSTF`, `PINRSTF`,
`SFTRSTF`, `IWDGRSTF`, `WWDGRSTF`, `LPWRRSTF`. They accumulate until firmware clears them by
writing `RMVF`, and more than one is normally set — every internal source also drives the
NRST line, so `PINRSTF` accompanies them all. Robust firmware reads the register once at
start-up, records the cause, then clears it: "the device was reset by the watchdog 14 times
last night" is the kind of fact that finds bugs
([4.09 Watchdogs and fault handling](../09-watchdogs-and-fault-handling/README.md)).

### From power to the first instruction

```
VDD    ______/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾   rises through the power-on threshold
                  :<- delay ->:
NRST   _______________________/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾   held low by the chip, then released
HSI    _______________________/‾\_/‾\_/‾\_/‾\_/‾\_/‾   16 MHz RC starts and is SYSCLK
BOOT0  =======================X===<latched>=========   sampled on the 4th SYSCLK edge
core   -----------------------<SP><PC><Reset_Handler   two vector fetches, then code
```

*Schematic, not to scale. The delay is the reset temporisation specified in DS10693,
"Embedded reset and power control block characteristics".*

```mermaid
sequenceDiagram
    participant PWR as Power / reset circuit
    participant RCC as RCC
    participant SYS as Boot logic
    participant CPU as Cortex-M4 core
    participant FW as Firmware in flash
    PWR->>RCC: supply valid, release reset
    RCC->>CPU: start HSI (16 MHz), SYSCLK = HSI, all peripheral clocks off
    SYS->>SYS: latch BOOT0 / BOOT1, choose what appears at address 0
    CPU->>FW: read word at 0x00000000
    FW-->>CPU: initial main stack pointer
    CPU->>FW: read word at 0x00000004
    FW-->>CPU: address of Reset_Handler, bit 0 set for Thumb
    CPU->>FW: execute Reset_Handler
    FW->>FW: copy .data to RAM, zero .bss
    FW->>RCC: optionally HSE, flash wait states, PLL, switch SYSCLK
    FW->>FW: call main()
```

Everything from `Reset_Handler` on is software and the subject of
[chapter 4.02](../02-bare-metal-programming-and-startup/README.md). The points for this
chapter: the chip always wakes on HSI at 16 MHz with every peripheral clock off and almost
every pin a floating input; the core does exactly two reads before it executes anything; and
if flash is blank those two reads return `0xFFFFFFFF`, the core tries to run from an invalid
address and locks up — a brand-new chip does nothing until programmed.

### Boot modes

What appears at address 0 is selected by two pins, sampled once after reset (RM0390, "Boot
configuration"; `BOOT1` shares pin PB2):

| BOOT0 | BOOT1 | Memory aliased at `0x0000_0000` | Use |
|---|---|---|---|
| 0 | any | main flash | normal operation |
| 1 | 0 | system memory | ST's factory boot loader |
| 1 | 1 | embedded SRAM | debugging code loaded into RAM |

The **system memory** is a ROM programmed by ST that cannot be erased. Its code listens on a
set of interfaces — a USART, USB (DFU), CAN and others, exactly which pins is listed per
device in application note AN2606 — and accepts commands to erase and write main flash. It
gives every STM32 a way to be programmed with no debug probe: on a production line, in the
field, or after your own boot loader has been corrupted. Your CAN boot loader project is a
second, application-specific loader that lives in main flash
([4.15 Bootloaders](../15-bootloaders/README.md)); this one is the safety net beneath it.
Firmware can also change the alias at run time through `SYSCFG->MEMRMP` and can jump to the
system memory deliberately.

On the NUCLEO-F446RE, BOOT0 is held low by a resistor (per UM1724; unverified here), so the
board boots from flash unless you jumper BOOT0 to VDD on the morpho header.

## 7. Power

A microcontroller has more supply pins than seems reasonable. Each exists for a reason.

| Pin | Supplies | Note |
|---|---|---|
| VDD / VSS (several pairs) | I/O ring and the internal regulator | every pair must be connected; they are joined on the die only through thin metal |
| VDDA / VSSA | ADC, DAC, PLLs, oscillators, reset circuitry | must be at the same voltage as VDD, but separately filtered |
| VREF+ | the ADC's full-scale reference | a separate pin only on larger packages; internally tied to VDDA on small ones (check the pin table) |
| VBAT | RTC, 32 kHz oscillator, backup registers, backup SRAM when VDD is absent | tie to VDD if no battery is used |
| VCAP | output of the internal 1.2 V core regulator | needs the external capacitor the datasheet specifies; the chip does not start without it |

The core logic runs at about 1.2 V from an on-chip regulator; only the I/O ring uses the full
supply. Value and number of VCAP capacitors differ between packages: take them from DS10693,
"Power supply scheme", not from another STM32's schematic.

**Decoupling.** Logic draws current in spikes at each clock edge. The supply trace and
package lead have inductance, and $V = L\,\mathrm{d}i/\mathrm{d}t$: 10 nH carrying a 50 mA step
in 1 ns drops $10\,\text{nH} \times 50\,\text{mA} / 1\,\text{ns} = 0.5$ V — enough to corrupt
logic. A ceramic capacitor (typically 100 nF) placed within millimetres of each VDD pin is a
local reservoir that supplies the spike, so the fast current loop never leaves the pin's
neighbourhood; one larger capacitor per supply covers slower demand. VDDA gets its own
filter because the ADC measures relative to it: one 12-bit step at 3.3 V is
$3.3 / 4096 \approx 0.8$ mV, so 5 mV of digital noise on the analogue rail is six counts of
error. The recommended network is in ST's AN4488; the physics is
[5.06 Power regulation](../../05-electronics-hardware/06-power-regulation/README.md) and
[5.09 Signal integrity](../../05-electronics-hardware/09-signal-integrity/README.md).

**Low-power modes, in one paragraph.** Since power follows clock frequency, saving power
means stopping clocks. *Sleep* stops only the core's clock; peripherals keep running and any
interrupt wakes it. *Stop* halts all clocks in the 1.2 V domain while keeping RAM and
register contents; an external-interrupt line or the RTC wakes it, and it resumes on HSI.
*Standby* switches the core regulator off: RAM is lost, and waking up is a reset. Each step
saves roughly an order of magnitude or more — from tens of milliamps running flat out to
microamps in standby (orders of magnitude only; the figures are in DS10693, "Supply current
characteristics"). Entry sequences, wake-up sources and measurement are
[4.25 Low-power design](../25-low-power-design/README.md).

## 8. Pins and alternate functions

The die has far more signals than the package has pins: USART2 alone has five. So almost
every pin is a multiplexer. Per pin, two bits of `GPIOx->MODER` select one of four modes:

| MODER | Mode | The pin is driven or read by |
|---|---|---|
| 00 | input | `GPIOx->IDR` |
| 01 | general-purpose output | `GPIOx->ODR` |
| 10 | alternate function | one peripheral, chosen by a 4-bit field in `GPIOx->AFR[0]` (pins 0–7) or `AFR[1]` (pins 8–15) |
| 11 | analog | ADC or DAC; the digital input buffer is switched off |

There are sixteen alternate-function numbers, AF0 to AF15, and each pin has its own fixed
assignment. **The mapping is not in the reference manual** — it depends on the package — it
is in the datasheet, in two tables you must learn to read:

- *Pin definitions* (DS10693, "Pinouts and pin description"): one row per pin. Columns give
  the pin number in each package, the pin name, its type (supply, I/O), its I/O structure
  (`FT` means 5 V tolerant as a digital input, `TTa` means 3.3 V only with analog capability),
  and two lists: *alternate functions* (routed through the AF multiplexer) and *additional
  functions* (ADC inputs, wake-up, oscillator pins — selected by enabling the peripheral or
  analog mode, not by an AF number).
- *Alternate function mapping*: a grid, pins down the side, AF0–AF15 across the top. Find the
  row for your pin and read across, or find your signal and read which pins offer it.

Reading the row for PA2 gives (from the author's memory of DS10693; verify): AF1 `TIM2_CH3`,
AF2 `TIM5_CH3`, AF3 `TIM9_CH1`, AF7 `USART2_TX`, and the additional function `ADC123_IN2`. To
use PA2 as the USART2 transmit line you therefore enable GPIOA's clock, set `MODER` bits 5:4
to `10` and `AFR[0]` bits 11:8 to 7 — which is exactly what the kit's
[`uart_console.h`](../../../firmware-labs/common/qemu-stm32f4/uart_console.h) does.

The rules that follow from the multiplexer:

- A signal is available only on the few pins listed for it. You cannot put `USART2_TX` on an
  arbitrary pin.
- A pin carries one function at a time. A design is a constraint puzzle: every signal needs
  a pin, no pin is used twice. Solve it on paper (or with STM32CubeMX's pin planner) **before**
  the schematic. Exercise 8 is one such puzzle.
- Some pins are spoken for at reset. PA13 and PA14 come up as the debug port, PA15, PB3 and
  PB4 as JTAG; `GPIOA->MODER` resets to `0xA8000000`, not zero (RM0390, GPIO register
  descriptions; unverified here). All others reset to floating inputs, which is why
  an unconfigured pin reads noise and an unused pin should be given a defined state.
- Pins are electrical, not ideal. Each can source or sink only a few milliamps at guaranteed
  logic levels, with a limit on the total; inputs must stay within the supply rails unless the
  pin is marked `FT`. The numbers are in DS10693, "Absolute maximum ratings" and "I/O port
  characteristics". [4.04 GPIO](../04-gpio/README.md) covers the electrical side.

## 9. Anatomy of a development board: NUCLEO-F446RE

A development board is the chip plus the parts section 7 said it needs, plus a debugger.
Knowing what is on it tells you which pins are already in use. Board facts in this section
are from the board manual UM1724 as the author remembers it; the board has not been examined
for this chapter.

| Part | What it does | Connected to |
|---|---|---|
| ST-LINK/V2-1 | a second microcontroller running ST's debug-probe firmware; over one USB cable it provides SWD debugging, a virtual COM port and a drag-and-drop mass-storage programmer | target PA13/PA14 (SWD), NRST, PB3 (SWO) |
| Virtual COM port | the ST-LINK's USB serial port, wired to the target's **USART2** | PA2 (TX), PA3 (RX) |
| LD2 | green user LED | PA5 — which is also Arduino pin D13 and `SPI1_SCK` |
| B1 | blue user button | PC13 (reads low when pressed, unverified); interrupt via EXTI line 13, `EXTI15_10_IRQn` |
| B2 | black reset button | NRST |
| LD1, LD3 | ST-LINK communication, power | — |
| 8 MHz clock | the ST-LINK's clock output, fed to the target's HSE input | PH0; use **HSE bypass**, there is no crystal on the target side by default |
| 32.768 kHz crystal | LSE for the RTC | PC14, PC15 |
| Arduino Uno headers | CN5, CN6, CN8, CN9: shield-compatible subset of pins | see UM1724 tables |
| ST morpho headers | CN7, CN10: every MCU pin, on 2.54 mm pitch | see UM1724 tables |
| Jumpers | CN2 (ST-LINK connected to on-board target), JP5 (power from USB or external), JP6 (in series with the MCU supply: remove it and insert an ammeter to measure current) | — |

Consequences worth knowing before your first program:

- `printf` over the USB cable means USART2 on PA2/PA3 at whatever baud rate you programmed.
  This is why the repository's QEMU kit prints on USART2.
- The Arduino header's D0/D1 pins are **not** connected to PA3/PA2 by default; solder bridges
  route those pins to the ST-LINK instead (UM1724, "USART communication"). An Arduino shield
  that expects serial on D0/D1 will not talk until the bridges are moved.
- Using SPI1 on its default pins makes LD2 flicker with the clock, and driving LD2 while SPI1
  is active corrupts the bus. One pin, one function.
- The ST-LINK can be separated and used to debug another board, including your future custom
  PCB, through its SWD connector.

## 10. Choosing a microcontroller

Selection is elimination against requirements, roughly in this order.

1. **Peripherals and pins.** List every external signal: buses, analog inputs, PWM outputs,
   interrupts, debug. Count them, add a margin, and check with the datasheet's
   alternate-function table that they can all be routed at once on a real package. This
   eliminates most candidates before anything else matters.
2. **Memory.** Estimate flash (code, constants, a second image slot if you update over the
   air — which doubles it) and RAM (stacks, buffers, protocol state). Prototype on a part with
   generous headroom, measure with `arm-none-eabi-size`, and only then size the production
   part. Running out of RAM is a redesign; a bigger flash in the same family is usually a
   pin-compatible swap.
3. **Processing.** Is there arithmetic that needs an FPU or DSP instructions (filters, control
   loops, sensor fusion)? Is there a hard deadline that needs clock speed? A Cortex-M0+ at
   48 MHz is ample for most control and communication work.
4. **Power.** For a battery, the average current decides everything:
   $t = Q / I_\text{avg}$. A sensor that wakes for 10 ms each second at 10 mA and otherwise
   sleeps at 2 µA averages $0.01 \times 10\,\text{mA} + 0.99 \times 2\,\mu\text{A} \approx 102\,\mu\text{A}$,
   about 90 days from a 220 mAh coin cell; the same firmware on a part that sleeps at 200 µA
   lasts 30. Compare *stop-mode* current and wake-up time, not the headline run current.
5. **Package.** Can you — or your assembler — solder it? LQFP with 0.5 mm pitch is feasible by
   hand; QFN needs hot air; BGA needs a multi-layer board and X-ray inspection. Package also
   sets how many of the die's signals you can reach.
6. **Cost and availability.** Unit price at your volume, but also: is it in stock at more than
   one distributor, does the vendor commit to a production lifetime, is there a pin-compatible
   part with more or less memory? The 2021–2022 shortage made "can we buy it" the first
   question for many teams.
7. **Ecosystem.** A cheap development board, a debug probe you already own, open toolchain
   support (GCC, OpenOCD, pyOCD), an RTOS port, readable documentation, errata that are
   published, and a community that has already hit your bug. This criterion is why the
   STM32F4 is this repository's reference platform even where a smaller part would do.
8. **Special requirements.** Functional-safety documentation, a wide temperature grade, secure
   boot and key storage, radio certification.

Then buy the development board for the leading candidate and bring up the riskiest peripheral
first. A weekend with real hardware disproves more assumptions than a week of datasheets.
[5.12 Schematics, datasheets and component selection](../../05-electronics-hardware/12-schematics-datasheets-component-selection/README.md)
extends the method to every other component on the board.

## Worked example

Three small programs in [`examples/`](examples/) make the chapter concrete without hardware.
Run them with `make run` in that directory; `make test` also runs the unit tests and the
cross-check against the CMSIS headers.

### 1. Ask the core what it is (QEMU)

[`examples/coreid/main.c`](examples/coreid/main.c) is bare-metal firmware built on the shared
kit in [`firmware-labs/common/qemu-stm32f4`](../../../firmware-labs/common/qemu-stm32f4/README.md).
It reads identification registers that sit at architecture-defined addresses and prints them
on USART2:

```c
/* examples/coreid/main.c (excerpt) */
#define SCB_CPUID     REG32(0xE000ED00u)   /* SCB_BASE + 0x00 */
#define SCB_CPUID_IMPLEMENTER(x)  (((x) >> 24) & 0xFFu)
#define SCB_CPUID_PARTNO(x)       (((x) >> 4) & 0xFFFu)
/* ... */
uint32_t cpuid = SCB_CPUID;
line("CPUID        = ", cpuid);
```

Output of `make -C examples/coreid test` (QEMU 8.2.2, `-M netduinoplus2`, an STM32F405 model —
**the emulator's answers, not a real STM32F446's**):

```text
== core identification (Armv7-M system control space) ==
CPUID        = 0x410FC240
  implementer  0x00000041  'A' = Arm
  architecture 0x0000000F  Armv7-M
  part number  0x00000C24  Cortex-M4
  revision     r0p0
== optional core features ==
ICTR         = 0x00000002  up to 96 external interrupt lines
NVIC priority bits implemented: 8
MPU_TYPE     = 0x00000800  8 MPU regions
MVFR0        = 0x10110021  single-precision FPU only
CPACR        = 0x00000000  FPU access disabled (the reset state)
AIRCR        = 0xFA050000  little-endian data
== memory map in action ==
VTOR                 = 0x00000000
word at 0x00000000   = 0x20020000
word at 0x08000000   = 0x20020000
word at 0x00000004   = 0x08000689
word at 0x08000004   = 0x08000689
&main      (code)    = 0x080002A5
&k_banner  (.rodata) = 0x08000AE0
&g_counter (.data)   = 0x20000000
&stack_marker        = 0x2001FFCC
self-check: PASS
```

What to read off it:

- `CPUID` splits into fields: `0x41` is ASCII 'A', Arm's implementer code; part number `0xC24`
  is the Cortex-M4. The same read on a Cortex-M0+ returns part `0xC60`, on a Cortex-M7
  `0xC27`. One register at one fixed address identifies the core on any vendor's chip.
- **Where the emulator differs from the real part.** QEMU reports revision r0p0 and 8 priority
  bits. The CMSIS header for the real STM32F446 says r0p1 (`__CM4_REV`), which would read
  `0x410FC241`, and 4 priority bits (`__NVIC_PRIO_BITS`). The program finds the priority width
  by writing `0xFF` to a priority byte and reading back which bits stuck — unimplemented bits
  read as zero, a common hardware convention worth remembering.
- `CPACR` = 0: the FPU exists (`MVFR0` says single precision only) but is switched off at
  reset. Executing a floating-point instruction before firmware enables it raises a
  UsageFault. "Present" and "enabled" are separate facts for cores as well as peripherals.
- `AIRCR` reads `0xFA05` in its top half: the register demands the key `0x05FA` on every
  write and returns the complement pattern on read, so a stray write cannot reset the chip.
- **The alias.** The words at `0x0000_0000` and `0x0800_0000` are identical: the initial stack
  pointer `0x2002_0000`, one past the last byte of the 128 KiB RAM the linker script declares.
  The reset vector is `0x0800_0689` through both addresses — an address in flash proper, with
  bit 0 set to mark Thumb code. `VTOR` is 0 because nothing has moved the vector table.
- **Sections land in the regions.** Code and the `const` string are at `0x0800_xxxx` (flash);
  the initialised variable is at `0x2000_0000` (start of RAM); the local variable is just
  below the top of RAM, on the stack. `&main` prints an odd number for the same Thumb-bit
  reason.

The program reads address 0 through a small helper that hides the constant from the compiler:
on a microcontroller address 0 is real memory, but to C it is the null pointer, and an
optimiser that can prove a pointer is null may remove the access. The comment on `peek32()`
explains the trick.

### 2. Decode any address (host)

[`examples/memmap.c`](examples/memmap.c) is a table-driven model of the memory map and
[`examples/addr2region.c`](examples/addr2region.c) a command-line front end. Each peripheral
is one row:

```c
/* examples/memmap.c (excerpt) */
#define P_APB1(n, base, enbit)   { #n, (base), 0x400u, MM_BUS_APB1, "APB1ENR", (enbit), #n "EN", NULL }
/* ... */
    P_APB1(USART2,  0x40004400u, 17),
```

Excerpt from `make run` (the full run decodes ten addresses):

```text
0x00000004
  architecture : Code region 0x00000000-0x1FFFFFFF
  STM32F446RE  : boot alias + 0x4 - mirror of main flash, system memory or SRAM, chosen by BOOT pins / SYSCFG_MEMRMP
  note         : with BOOT0 low this is the same cell as 0x08000004
0x20020000
  architecture : SRAM region 0x20000000-0x3FFFFFFF
  STM32F446RE  : nothing is mapped here - expect a bus fault on access
0x40004408
  architecture : Peripheral region 0x40000000-0x5FFFFFFF (execute-never)
  STM32F446RE  : USART2 + 0x008 on APB1
  clock gate   : RCC->APB1ENR bit 17 (USART2EN) must be set before any access
0x40023830
  architecture : Peripheral region 0x40000000-0x5FFFFFFF (execute-never)
  STM32F446RE  : RCC + 0x030 on AHB1
  clock gate   : none in the RCC enable registers
0xE000ED00
  architecture : Private peripheral bus region 0xE0000000-0xE00FFFFF (execute-never)
  STM32F446RE  : SCB + 0x000 on PPB
  clock gate   : none - core peripheral, clocked whenever the core runs
```

The address `0x2002_0000` is worth a second look: it is a perfectly legal *initial stack
pointer* (the stack pre-decrements, so the first push lands at `0x2001_FFFC`) but not a legal
address to *access*.

A hand-typed table of 73 rows is exactly the kind of thing that contains a typo, so
`make test` runs [`examples/tools/verify_against_cmsis.py`](examples/tools/verify_against_cmsis.py),
which evaluates the `*_BASE` and `RCC_*ENR_*_Pos` macros in the vendored headers and compares
every row:

```text
8 tests, 1042 checks, 0 failed checks, 0 failed tests
skip FPB: no CMSIS base macro (address from the Armv7-M ARM)
skip ETM: no CMSIS base macro (address from the Armv7-M ARM)
skip ROM table: no CMSIS base macro (address from the Armv7-M ARM)
verify_against_cmsis: 135 values checked, 3 rows skipped, 0 failed
```

That is the habit to copy: when a number comes from a document, find a way to check it
mechanically against a primary source.

### 3. What a clock change does (host model)

[`examples/clock_effects.c`](examples/clock_effects.c) evaluates the two formulas of
section 5. It is arithmetic, not emulation — QEMU's USART ignores `BRR` altogether. Selected
output:

```text
USART divider for each peripheral clock (oversampling by 16)
   f_CK (Hz)   target      BRR       actual    error
    16000000     9600   0x0683       9598.1   -0.02%
    16000000   115200   0x008B     115107.9   -0.08%
    16000000   921600   0x0011     941176.5   +2.12%
    45000000   115200   0x0187     115089.5   -0.10%
    45000000   921600   0x0031     918367.3   -0.35%

BRR = 0x008B was computed for 16 MHz / 115200 baud. Same BRR after a clock change:
  PCLK1 = 16000000 Hz ->  115107.9 baud (   -0.1%, 1.00x)
  PCLK1 = 42000000 Hz ->  302158.3 baud ( +162.3%, 2.62x)
  PCLK1 = 45000000 Hz ->  323741.0 baud ( +181.0%, 2.81x)

TIM2 with PSC = 15999 (meant to give 1000 Hz):
  reset: HSI 16 MHz, APB1 /1   PCLK1 = 16000000 Hz, TIM2CLK = 16000000 Hz ->   1000.0 Hz
  PLL 168 MHz, APB1 /4         PCLK1 = 42000000 Hz, TIM2CLK = 84000000 Hz ->   5250.0 Hz
  PLL 180 MHz, APB1 /4         PCLK1 = 45000000 Hz, TIM2CLK = 90000000 Hz ->   5625.0 Hz
```

Three lessons. The divider is an integer, so the achievable rate is quantised: 921600 baud
from 16 MHz is off by 2.1 %, on the edge of what a link tolerates, while the same rate from
45 MHz is fine — a faster clock gives finer steps. A stale `BRR` after a clock switch is not
subtly wrong, it is wrong by a factor near three. And the timer is off by 5.25, not by
$42/16 = 2.6$, because of the ×2 rule for timers on a divided bus.

## Common mistakes

1. **Peripheral clock not enabled.** *Symptom:* a GPIO, UART or timer "ignores" its
   configuration; registers read back 0 in the debugger; no fault. *Cause:* its bit in
   `RCC->AHBxENR`/`APBxENR` is still 0, so the peripheral is frozen. *Fix:* set the enable bit
   first — in the register for the bus the peripheral is on. *Catch it earlier:* make the
   clock enable the first line of every init function; when a register reads 0 unexpectedly,
   look at RCC before anything else.

2. **Dividers not recomputed after a clock change.** *Symptom:* UART output turns to garbage,
   or a 1 ms tick becomes 190 µs, right after "the clock setup was added". *Cause:* `BRR`,
   timer prescalers and delay loops were computed for 16 MHz. *Fix:* derive every divider from
   one variable holding the current bus frequency (CMSIS calls it `SystemCoreClock`) and
   update it whenever the tree changes. *Catch it earlier:* never write a frequency as a
   literal in a driver; output a clock on MCO and measure it once.

3. **Forgetting that timers get twice the APB clock.** *Symptom:* every timer period and PWM
   frequency is exactly double what was calculated, UARTs on the same bus are correct.
   *Cause:* the APB prescaler is not 1, so the timer kernel clock is 2 × PCLK. *Fix:* compute
   timer clocks with the rule in section 5. *Catch it earlier:* keep separate
   `pclk1` and `tim_apb1` values in your clock code; the lab makes you write that function.

4. **Waiting forever for an oscillator.** *Symptom:* the board (or QEMU) never reaches
   `main`; the debugger shows the PC in a `while (!(RCC->CR & RCC_CR_HSERDY))` loop. *Cause:*
   no crystal is fitted, bypass mode was needed, the crystal failed to start — or the
   emulator does not model RCC. *Fix:* bound every ready-flag wait with a timeout and fall
   back to HSI. *Catch it earlier:* read the board manual's clock section before writing
   clock code; test the failure path.

5. **Raising the frequency before the flash wait states.** *Symptom:* HardFault or random
   behaviour immediately after switching SYSCLK to the PLL; lower speeds work. *Cause:* flash
   reads at the new speed return wrong instructions because `FLASH_ACR_LATENCY` is too low.
   *Fix:* when speeding up, increase latency first, then switch; when slowing down, switch
   first. *Catch it earlier:* write the clock-up sequence once, in the documented order, and
   reuse it.

6. **Killing the debug port.** *Symptom:* after flashing new firmware the probe reports "no
   target" or "cannot connect". *Cause:* the code assigned a whole value to `GPIOA->MODER`
   (or `GPIOB->MODER`), reconfiguring PA13/PA14, or entered a low-power mode that stops the
   debug clock. *Fix:* connect under reset (hold NRST while the probe attaches) or boot the
   system memory with BOOT0 high, then erase. *Catch it earlier:* only ever modify the two
   `MODER` bits of the pin you mean, with a mask.

7. **Looking in the wrong document, or the right document for the wrong chip.** *Symptom:* a
   register bit "does not exist" or an alternate-function number does not work. *Cause:*
   pinout and electrical data are in the datasheet, registers in the reference manual, core
   registers in the programming manual; and the STM32F405 (RM0090) is not the STM32F446
   (RM0390). *Fix:* use the navigation table below. *Catch it earlier:* keep the four PDFs for
   your exact part number in the project and write the document number in a comment next to
   every magic value.

8. **Assuming the board is just the chip.** *Symptom:* serial output never appears on a shield
   connected to D0/D1; SPI is corrupted when the LED is used; HSE never becomes ready in
   crystal mode. *Cause:* the Nucleo routes PA2/PA3 to the ST-LINK, shares PA5 between LD2
   and `SPI1_SCK`, and feeds HSE from an external clock rather than a crystal. *Fix:* read
   UM1724 for your board revision. *Catch it earlier:* before using any pin, look it up in the
   board manual's connector table, not only in the datasheet.

9. **Linking for the wrong address or the wrong size.** *Symptom:* the image flashes but
   never runs, or runs until the stack first grows. *Cause:* a linker script copied from
   another part: code linked at `0x00000000`, RAM length of a bigger chip (the initial stack
   pointer then points outside real RAM). *Fix:* take origins and lengths from the header and
   datasheet of the exact part. *Catch it earlier:* check the first two words of the binary —
   a stack pointer of the form `0x2002_0000` and a reset vector of the form `0x0800_xxxx`
   with bit 0 set.

## In industry

- **The memory map is data that tools consume.** Vendors publish it as a CMSIS-SVD file, an
  XML description of every peripheral, register and field; debuggers use it to show registers
  by name. Zephyr and Linux describe the same facts — addresses, interrupt numbers, clock
  gates — in a devicetree. The `memmap.c` table in the worked example is a miniature of both.
- **Clock configuration is generated, then reviewed.** Teams use STM32CubeMX's clock-tree
  view to find legal PLL settings and then keep the resulting numbers in reviewed source.
  The value of doing it by hand once, as in this chapter and its lab, is being able to tell
  when the tool's output is wrong for your board.
- **Bring-up follows this chapter's order.** A new board is checked supply rails first, then
  reset and oscillator, then debug connection, then a clock on MCO, then one GPIO, then one
  UART ([5.15 Hardware troubleshooting and bring-up](../../05-electronics-hardware/15-hardware-troubleshooting-and-bring-up/README.md)).
  Each step relies only on the ones before it.
- **Production uses the boot ROM and the debug port.** Factories program devices through SWD
  on a test fixture or through the system-memory boot loader, read the unique ID into a
  database, set the option bytes that enable read-out protection, and record the result.
- **The reset-cause register is telemetry.** Fielded products log it on every boot; a rising
  count of watchdog or brown-out resets is often the first sign of a firmware or power defect.
- **Selection is a team decision with a spreadsheet.** Hardware, firmware and purchasing
  each hold a veto. Popular open-source firmware — the PX4 and Betaflight flight stacks,
  for example — standardised on STM32F4/F7/H7 parts largely for ecosystem and availability.
- **Tools you will see:** STM32CubeProgrammer, OpenOCD, pyOCD, SEGGER J-Link, Arm's CMSIS
  packs, and for the electrical side an oscilloscope on the MCO pin and a current probe in
  the supply jumper.

## Reading the documentation

An STM32 is specified by four documents, and the board by a fifth. Knowing which to open is
most of the skill; all are free from the product page on `www.st.com`. Section titles below
are given as the author remembers them — search the PDF bookmarks for the keyword if a title
differs in your revision. No page numbers are given because they change between revisions.

| Document | What it is | Open it when you need |
|---|---|---|
| **DS10693** — datasheet, *STM32F446xC/E* | the contract for one product line: what exists, on which pin, within which electrical limits | peripheral counts per package; pinout; alternate functions; voltage, current, timing and temperature limits; package drawings; part numbering |
| **RM0390** — reference manual, *STM32F446xx advanced Arm-based 32-bit MCUs* | how every ST-designed block works, register by register | anything you program: RCC, GPIO, USART, timers, flash interface, boot modes, memory map |
| **PM0214** — programming manual, *STM32 Cortex-M4 MCUs and MPUs* | ST's edition of Arm's description of the core | NVIC, SysTick, SCB, MPU, FPU registers; the instruction set; exception and fault behaviour |
| **Errata sheet** for STM32F446xC/xE (ES0298, number unverified) | the list of known silicon bugs with workarounds | whenever hardware contradicts the reference manual; before finalising a design |
| **UM1724** — user manual, *STM32 Nucleo-64 boards (MB1136)* | the board: schematic-level description | which MCU pin goes to which connector pin, LEDs, button, jumpers, solder bridges, clock and power options |

**Navigating the datasheet (DS10693).** Read the first page and the features table in
"Description" once, to learn what the family offers. After that you use three places:
"Pinouts and pin description" (the pin-definition table and the alternate-function table of
section 8), "Electrical characteristics" (start with "Absolute maximum ratings" — the values
that destroy the part — then "General operating conditions", then the table for the block you
are designing: supply current, oscillator characteristics, I/O port characteristics, ADC
characteristics), and "Ordering information" for the part-number scheme. Every electrical
table has *conditions*; a number is only valid under them.

**Navigating the reference manual (RM0390).** It has one chapter per block, each built the
same way: introduction, main features, functional description, then a register section, and
finally a *register map* — a one-table summary of every register with offsets and reset
values. Work through it in that order the first time; later you will jump straight to the
register map. Chapters this chapter relied on: "Memory and bus architecture" (system
architecture, memory map, boot configuration), "Embedded Flash memory interface" (wait
states, sectors, option bytes), "Power controller (PWR)" (supplies, low-power modes), "Reset
and clock control (RCC)" (reset sources, the clock-tree figure, every enable bit),
"General-purpose I/Os (GPIO)", "System configuration controller (SYSCFG)", "Debug support
(DBG)", and "Device electronic signature". Conventions to learn once: `rw`, `r`, `w`,
`rc_w1` access codes under each bit; "Reserved, must be kept at reset value"; and reset
values given per register.

**Navigating the programming manual (PM0214).** Three parts: the processor (programmer's
model, memory model, exception model, fault handling, power management), the instruction
set, and "Core peripherals" (NVIC, SCB, SysTick, MPU, FPU). The `CPUID`, `AIRCR`, `CPACR` and
`MPU_TYPE` registers of the worked example are in "Core peripherals". Arm's own *Cortex-M4
Devices Generic User Guide* covers the same ground; the *Armv7-M Architecture Reference
Manual* is the final authority and the source of the address-map regions in section 3.

**Navigating the errata sheet.** It opens with a summary table: one row per limitation, one
column per silicon revision, marked as fixed, workaround available, or no fix. Find your
revision (it is printed on the package and readable from `DBGMCU->IDCODE`), read every row
for the peripherals you use, then the detailed description and workaround. Do this before
you spend two days debugging correct code.

**Navigating the board manual (UM1724).** It covers all Nucleo-64 boards, so first find the
tables for *your* board. "Hardware layout and configuration" describes the ST-LINK, power
selection, LEDs, buttons, the oscillator options and "USART communication"; the solder-bridge
table lists every bridge with its default state; the connector tables near the end give the
Arduino and morpho pin assignments per board.

**The vendored header is a sixth document, and the only one in this repository.**
[`third_party/cmsis/device-stm32f4/stm32f446xx.h`](../../../third_party/cmsis/device-stm32f4/stm32f446xx.h)
is ST's machine-readable summary of RM0390: base addresses, register layouts as structs, bit
positions as `_Pos`/`_Msk` macros, interrupt numbers. `grep -n "USART2" stm32f446xx.h` is
often faster than the PDF, and it is what this chapter's facts were checked against.

Application notes worth knowing by number: **AN2606** (system-memory boot loader, per
device), **AN4488** (hardware design for STM32F4: supplies, decoupling, reset, clocks, boot
pins), **AN2867** (crystal oscillator design).

## Practical lab

In [`lab.md`](lab.md) you look up fourteen facts about the chip and board in the CMSIS header
and the manuals, and then write a clock-tree decoder: a host-side C module that turns raw
`RCC` register values into SYSCLK, bus, and timer frequencies, checks them against the device
limits and reports the flash wait states required. The starter is in [`lab/`](lab/);
`make test` there fails until your work is correct. About two hours, no hardware needed.

## Exercises

Twelve exercises, from classification and address decoding to a PLL solver and an MCU
selection, are in [`exercises.md`](exercises.md). Worked solutions are kept separately in
`solutions/` — attempt each exercise before opening that directory.

## Knowledge check

[`quiz.yaml`](quiz.yaml) has 14 questions; run it with
`eng quiz tb-4-01-microcontroller-architecture`. The spaced-repetition deck is
[`flashcards.yaml`](flashcards.yaml).

## Interview questions

Model answers are in [`interview.yaml`](interview.yaml). Try each aloud first.

1. What is the difference between a microcontroller and a microprocessor, and how does it
   change the software you write?
2. Walk me through what happens between power being applied to a Cortex-M microcontroller and
   the first line of `main()`.
3. You configured a GPIO pin as an output and set it high, but the pin stays low and the
   registers read back zero. What do you check?
4. Describe the Cortex-M memory map. Why is it useful that it is fixed?
5. A UART that worked at the default clock prints garbage after you enable the PLL. Why, and
   how do you design the code so this cannot happen?
6. Is a Cortex-M4 a Harvard or a von Neumann machine?
7. How would you choose a microcontroller for a battery-powered sensor product?
8. What are the BOOT pins for, and what is the system-memory boot loader?
9. Which documents do you need to write a driver for an STM32 peripheral, and what do you
   look up in each?

## Summary

- What is on the die decides the software. An MCU has flash, RAM, clocks and peripherals on
  one chip, executes in place, has no MMU, and runs one statically linked image; an
  application processor needs external memory, a boot chain and an operating system.
- Inside, a bus matrix connects masters (the core's three buses, DMA, the debugger) to slaves
  (flash, SRAM, peripherals). Fast peripherals sit on AHB, most others on APB1 or APB2 behind
  bridges. The address decoder in that matrix is the memory map.
- The map is fixed: code at `0x0000_0000` (STM32 flash at `0x0800_0000`, aliased at 0), SRAM at
  `0x2000_0000`, peripherals at `0x4000_0000`, core peripherals at `0xE000_0000`. An address
  tells you the region, the device, the bus and the clock gate.
- A Cortex-M has one address space (constants in flash need no special access) and separate
  fetch and data buses.
- The chip wakes on the 16 MHz HSI with every peripheral clock off. Firmware may select HSE,
  multiply with the PLL ($f_\text{VCO} = f_\text{in} N / M$), and divide for AHB, APB1 and
  APB2; timers on a divided APB bus run at twice the bus clock. Flash wait states go up
  before the frequency does.
- Every baud rate and timer period is a division of a bus clock; change the clock and every
  divider must be recomputed.
- Reset causes are recorded in `RCC->CSR`. The core's first two reads are the stack pointer
  and reset vector at address 0; BOOT0 chooses whether that is your flash or ST's boot ROM.
- Every supply pin needs its capacitor; VDDA is filtered separately; VCAP is not optional.
- Pins are multiplexers; the alternate-function table in the datasheet says which signal can
  reach which pin, and the board manual says which pins the board already uses.
- Datasheet for pins and limits, reference manual for registers, programming manual for the
  core, errata for when reality disagrees, board manual for the board.

## References

- STMicroelectronics, **DS10693**, *STM32F446xC/E* datasheet — sections "Description",
  "Pinouts and pin description", "Memory mapping", "Electrical characteristics", "Package
  information", "Ordering information". Product page:
  <https://www.st.com/en/microcontrollers-microprocessors/stm32f446re.html>
- STMicroelectronics, **RM0390**, *STM32F446xx advanced Arm-based 32-bit MCUs* reference
  manual — chapters "Memory and bus architecture", "Embedded Flash memory interface", "Power
  controller (PWR)", "Reset and clock control (RCC)", "General-purpose I/Os (GPIO)", "System
  configuration controller (SYSCFG)", "Debug support (DBG)", "Device electronic signature".
- STMicroelectronics, **PM0214**, *STM32 Cortex-M4 MCUs and MPUs programming manual* — "Core
  peripherals".
- STMicroelectronics, *STM32F446xC/xE device errata* (ES0298 — document number from memory,
  unverified).
- STMicroelectronics, **UM1724**, *STM32 Nucleo-64 boards (MB1136)* user manual. Board page:
  <https://www.st.com/en/evaluation-tools/nucleo-f446re.html>
- STMicroelectronics application notes **AN2606** *STM32 microcontroller system memory boot
  mode*; **AN4488** *Getting started with STM32F4xxxx MCU hardware development*; **AN2867**
  *Oscillator design guide for STM8AF/AL/S, STM32 MCUs and MPUs*.
- Arm, *Armv7-M Architecture Reference Manual* (DDI 0403) — "The system address map", "System
  Control Space". <https://developer.arm.com/documentation/ddi0403/latest/>
- Arm, *Cortex-M4 Devices Generic User Guide* (DUI 0553) — "Cortex-M4 Peripherals".
  <https://developer.arm.com/documentation/dui0553/latest/>
- Arm, *Cortex-M4 Technical Reference Manual* (DDI 0439) — bus interfaces.
- Arm, *AMBA 3 AHB-Lite Protocol Specification* (IHI 0033) and *AMBA 3 APB Protocol
  Specification* (IHI 0024).
- Arm, *Arm Debug Interface Architecture Specification ADIv5.0 to ADIv5.2* (IHI 0031).
- Vendored CMSIS headers in this repository: `third_party/cmsis/device-stm32f4/stm32f446xx.h`
  and `third_party/cmsis/core/core_cm4.h` — the source every address, bit position and
  interrupt number in this chapter was checked against.
- Joseph Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, 3rd ed. —
  chapters on architecture, memory system and low-power features.
- Elecia White, *Making Embedded Systems*, 2nd ed. — chapters on system architecture and on
  reading datasheets.
- Paul Horowitz and Winfield Hill, *The Art of Electronics*, 3rd ed. — chapter on
  microcontrollers.
- QEMU behaviour used here is documented in this repository:
  [`firmware-labs/common/qemu-stm32f4/README.md`](../../../firmware-labs/common/qemu-stm32f4/README.md).
