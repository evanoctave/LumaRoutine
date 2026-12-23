# Porting to an STM32 board

Nothing here has been tried on hardware. Treat it as a checklist, and take every number from the
documents for your exact part: its datasheet, reference manual and errata sheet, the Cortex-M
programming manual for the family, the board's user manual, and the FreeRTOS documentation
page about running the kernel on Arm Cortex-M cores.

Do it in this order, and keep the QEMU build working so that you can compare.

1. **Core and port.** Pick the kernel port matching the core: `GCC/ARM_CM0` (M0, M0+),
   `GCC/ARM_CM3` (M3), `GCC/ARM_CM4F` (M4 with FPU), `GCC/ARM_CM7/r0p1` (M7 revision r0p1;
   the kernel's notes in that directory say which port other M7 revisions use). Set `-mcpu` to
   match. For an M4F add `-mfpu=fpv4-sp-d16 -mfloat-abi=hard` to compile and link flags, and
   enable the FPU in the reset code if your startup code does not.
2. **Startup and vector table.** Use the startup file and CMSIS device headers from ST's
   STM32Cube package for your family. Its table already lists every peripheral interrupt. It
   uses the names `SVC_Handler`, `PendSV_Handler` and `SysTick_Handler`, which
   `FreeRTOSConfig.h` already maps; remove any other definitions of those three.
3. **Linker script.** Replace origins and lengths with your part's flash and SRAM.
4. **Clock.** Set `configCPU_CLOCK_HZ` to the frequency you actually configure (CMSIS
   `SystemCoreClock`). Out of reset an STM32 runs from an internal oscillator, usually much
   slower than the maximum. If you use ST's HAL, move its time base off SysTick to a timer.
5. **Interrupt priorities.** Set `APP_NVIC_PRIO_BITS` to `__NVIC_PRIO_BITS` from the device
   header, and set the priority grouping so all implemented bits are preemption priority
   (HAL: `NVIC_PRIORITYGROUP_4`). Every interrupt that calls a `...FromISR()` function needs a
   priority number at or above `configMAX_SYSCALL_INTERRUPT_PRIORITY`; the default priority 0
   is not allowed to.
6. **Board file.** Write `src/board_<name>.c` implementing `include/board.h`: enable the clocks
   for the GPIO port and UART, set the pins' alternate function, set the baud rate from the
   peripheral clock. `board_exit()` must not execute `BKPT` without a debugger: halt or reset.
7. **First tests on the board.** Toggle a pin at a known tick interval and measure it: this
   checks the clock settings. Then check the console, then build with `FAULT=STACK` and
   `FAULT=MALLOC` (in separate `BUILD` directories) to see that the hooks report.

Flashing and on-chip debugging need a probe tool such as STM32CubeProgrammer or OpenOCD; follow
that tool's documentation. A GDB server from the probe replaces QEMU's: adjust the address in
`debug.gdb` and `.vscode/launch.json`.
