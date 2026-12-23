/* Linker script shared by Engineering OS bare-metal examples.
 *
 * Memory map matches BOTH targets used in this repository:
 *   - STM32F446RE (NUCLEO-F446RE): 512 KiB flash @ 0x0800_0000, 128 KiB SRAM @ 0x2000_0000
 *   - QEMU `netduinoplus2` / `olimex-stm32-h405` (STM32F405 model): 1 MiB flash, >=128 KiB SRAM
 * so an image linked with this script fits either one.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);      /* initial main stack pointer: top of RAM, full-descending */
_min_stack_size = 0x800;                  /* link fails if less than this is left for the stack */

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))              /* vector table must be first in flash */
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    .ARM.exidx : { *(.ARM.exidx*) } > FLASH

    _sidata = LOADADDR(.data);            /* where .data's initial values live in flash */

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH                    /* runs in RAM, stored in flash */

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    ._stack_check (NOLOAD) :
    {
        . = ALIGN(8);
        . = . + _min_stack_size;
    } > RAM

    /DISCARD/ : { *(.comment) *(.note*) }
}
