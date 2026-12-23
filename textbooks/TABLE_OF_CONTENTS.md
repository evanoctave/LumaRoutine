---
id: tb-table-of-contents
title: Textbook table of contents
type: doc
domain: meta
tags: [textbook, index]
updated: 2026-12-22
---

# The Engineering OS Textbook — table of contents

Seven parts, 94 chapters. Chapter **ids are permanent** — everything (quizzes, flashcards,
knowledge-base notes, labs, challenges, assessments) cross-references them.

Directory of a chapter: `textbooks/<part-dir>/<NN-slug>/` · id: `tb-<part>-<NN>-<slug>`.
Completion status of each chapter is tracked in `MASTER_INDEX.md` (generated), not here.

Suggested order for the embedded/firmware lane: Part 1 → Part 3 (ch. 1–3, 7–9) → Part 4 → Part 5
alongside EGEC 203/303 → Part 6 alongside CPSC 351. Part 2 runs in parallel with SENTINEL.

## Part 1 — C programming (`01-c-programming`)

| # | id | Title |
|---|---|---|
| 01 | `tb-1-01-c-foundations-and-build-process` | C foundations and the build process |
| 02 | `tb-1-02-pointers-arrays-strings` | Pointers, arrays and strings |
| 03 | `tb-1-03-memory-model-stack-heap-static` | The memory model: stack, heap and static storage |
| 04 | `tb-1-04-dynamic-memory-management` | Dynamic memory management |
| 05 | `tb-1-05-structs-unions-layout-endianness` | Structs, unions, layout and endianness |
| 06 | `tb-1-06-bit-manipulation` | Bit manipulation |
| 07 | `tb-1-07-undefined-behavior-and-integer-rules` | Undefined behavior and the integer rules |
| 08 | `tb-1-08-preprocessor-linkage-and-qualifiers` | The preprocessor, linkage and qualifiers (`static`, `extern`, `const`, `volatile`) |
| 09 | `tb-1-09-function-pointers-callbacks-state-machines` | Function pointers, callbacks and state machines |
| 10 | `tb-1-10-data-structures-in-c` | Data structures in C |
| 11 | `tb-1-11-algorithms-and-complexity` | Algorithms and complexity for systems programmers |
| 12 | `tb-1-12-defensive-c-and-coding-standards` | Defensive C, static analysis and coding standards |

## Part 2 — Modern C++ (`02-modern-cpp`)

| # | id | Title |
|---|---|---|
| 01 | `tb-2-01-cpp-core-language` | The C++ core language for C programmers |
| 02 | `tb-2-02-raii-and-resource-management` | RAII and resource management |
| 03 | `tb-2-03-move-semantics-and-value-categories` | Move semantics and value categories |
| 04 | `tb-2-04-templates-and-generic-programming` | Templates and generic programming |
| 05 | `tb-2-05-stl-containers-and-algorithms` | Standard containers and algorithms |
| 06 | `tb-2-06-error-handling-strategies` | Error handling strategies |
| 07 | `tb-2-07-concurrency-and-multithreading` | Concurrency and multithreading |
| 08 | `tb-2-08-cpp-for-embedded-systems` | C++ for embedded systems |

## Part 3 — The machine level: architecture, assembly and toolchains (`03-machine-level`)

| # | id | Title |
|---|---|---|
| 01 | `tb-3-01-computer-organization-and-data-representation` | Computer organization and data representation |
| 02 | `tb-3-02-arm-cortex-m-architecture` | Arm Cortex-M architecture |
| 03 | `tb-3-03-arm-assembly` | Arm (Thumb-2) assembly language |
| 04 | `tb-3-04-risc-v-architecture-and-assembly` | RISC-V architecture and assembly |
| 05 | `tb-3-05-pipelines-caches-and-memory-hierarchy` | Pipelines, caches and the memory hierarchy |
| 06 | `tb-3-06-compiler-internals` | Compiler internals |
| 07 | `tb-3-07-linkers-loaders-and-object-files` | Linkers, loaders and object files |
| 08 | `tb-3-08-build-systems-make-and-cmake` | Build systems: Make and CMake |
| 09 | `tb-3-09-debugging-tools-and-methodology` | Debugging tools and methodology |
| 10 | `tb-3-10-performance-analysis-and-optimization` | Performance analysis and optimization |

## Part 4 — Embedded systems and firmware (`04-embedded-systems`)

| # | id | Title |
|---|---|---|
| 01 | `tb-4-01-microcontroller-architecture` | Microcontroller architecture |
| 02 | `tb-4-02-bare-metal-programming-and-startup` | Bare-metal programming and startup |
| 03 | `tb-4-03-memory-mapped-io-and-registers` | Memory-mapped I/O and registers |
| 04 | `tb-4-04-gpio` | GPIO |
| 05 | `tb-4-05-interrupts-and-exceptions` | Interrupts and exceptions |
| 06 | `tb-4-06-timers-and-pwm` | Timers and PWM |
| 07 | `tb-4-07-adc-and-dac` | ADC and DAC |
| 08 | `tb-4-08-dma` | DMA |
| 09 | `tb-4-09-watchdogs-and-fault-handling` | Watchdogs and fault handling |
| 10 | `tb-4-10-uart` | UART |
| 11 | `tb-4-11-spi` | SPI |
| 12 | `tb-4-12-i2c` | I2C |
| 13 | `tb-4-13-can-bus` | CAN bus |
| 14 | `tb-4-14-usb-fundamentals` | USB fundamentals |
| 15 | `tb-4-15-bootloaders` | Bootloaders |
| 16 | `tb-4-16-ota-firmware-updates` | Over-the-air firmware updates |
| 17 | `tb-4-17-rtos-fundamentals-and-freertos` | RTOS fundamentals and FreeRTOS |
| 18 | `tb-4-18-zephyr-rtos` | Zephyr RTOS |
| 19 | `tb-4-19-stm32-development` | STM32 development |
| 20 | `tb-4-20-esp32-development` | ESP32 development |
| 21 | `tb-4-21-hal-and-driver-design` | Hardware abstraction layers and driver design |
| 22 | `tb-4-22-firmware-architecture-patterns` | Firmware architecture patterns |
| 23 | `tb-4-23-firmware-testing` | Firmware testing |
| 24 | `tb-4-24-firmware-optimization` | Firmware optimization |
| 25 | `tb-4-25-low-power-design` | Low-power design |
| 26 | `tb-4-26-firmware-security` | Firmware security |
| 27 | `tb-4-27-wireless-and-embedded-networking` | Wireless and embedded networking |

## Part 5 — Electronics and hardware engineering (`05-electronics-hardware`)

| # | id | Title |
|---|---|---|
| 01 | `tb-5-01-circuit-analysis-dc` | DC circuit analysis |
| 02 | `tb-5-02-transient-and-ac-analysis` | Transient and AC analysis |
| 03 | `tb-5-03-diodes-and-bjts` | Diodes and bipolar transistors |
| 04 | `tb-5-04-mosfets` | MOSFETs |
| 05 | `tb-5-05-operational-amplifiers` | Operational amplifiers |
| 06 | `tb-5-06-power-regulation` | Power regulation |
| 07 | `tb-5-07-digital-logic` | Digital logic |
| 08 | `tb-5-08-analog-digital-interfacing` | Analog and digital interfacing |
| 09 | `tb-5-09-signal-integrity` | Signal integrity |
| 10 | `tb-5-10-fpga-fundamentals` | FPGA fundamentals |
| 11 | `tb-5-11-verilog-and-systemverilog` | Verilog and SystemVerilog |
| 12 | `tb-5-12-schematics-datasheets-component-selection` | Schematics, datasheets and component selection |
| 13 | `tb-5-13-pcb-design-with-kicad` | PCB design with KiCad |
| 14 | `tb-5-14-test-equipment-oscilloscopes-logic-analyzers` | Test equipment: oscilloscopes and logic analyzers |
| 15 | `tb-5-15-hardware-troubleshooting-and-bring-up` | Hardware troubleshooting and board bring-up |

## Part 6 — Linux, operating systems and networking (`06-linux-networking-systems`)

| # | id | Title |
|---|---|---|
| 01 | `tb-6-01-linux-fundamentals-and-internals` | Linux fundamentals and internals |
| 02 | `tb-6-02-processes-and-threads` | Processes and threads |
| 03 | `tb-6-03-scheduling` | Scheduling |
| 04 | `tb-6-04-virtual-memory` | Virtual memory |
| 05 | `tb-6-05-filesystems-and-io` | Filesystems and I/O |
| 06 | `tb-6-06-system-calls` | System calls |
| 07 | `tb-6-07-kernel-modules` | Kernel modules |
| 08 | `tb-6-08-device-drivers` | Device drivers |
| 09 | `tb-6-09-embedded-linux-and-cross-compilation` | Embedded Linux and cross-compilation |
| 10 | `tb-6-10-buildroot-and-yocto` | Buildroot and Yocto fundamentals |
| 11 | `tb-6-11-tcp-ip-networking` | TCP/IP networking |
| 12 | `tb-6-12-socket-programming` | Socket programming |
| 13 | `tb-6-13-application-protocols-and-mqtt` | Application protocols and MQTT |
| 14 | `tb-6-14-network-troubleshooting` | Network troubleshooting |
| 15 | `tb-6-15-systemd-and-service-management` | systemd and service management |
| 16 | `tb-6-16-docker-and-containers` | Docker and containers |
| 17 | `tb-6-17-distributed-systems-fundamentals` | Distributed systems fundamentals |
| 18 | `tb-6-18-security-fundamentals` | Security fundamentals |

## Part 7 — Robotics and control (`07-robotics-control`)

| # | id | Title |
|---|---|---|
| 01 | `tb-7-01-feedback-control-and-pid` | Feedback control and PID |
| 02 | `tb-7-02-motors-actuators-and-drivers` | Motors, actuators and drivers |
| 03 | `tb-7-03-sensors-and-state-estimation` | Sensors and state estimation |
| 04 | `tb-7-04-robot-software-architecture-and-ros2` | Robot software architecture and ROS 2 |
