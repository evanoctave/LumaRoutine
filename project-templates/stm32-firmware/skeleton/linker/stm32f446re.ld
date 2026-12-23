/* STM32F446RE: 512 KiB flash and 128 KiB SRAM (confirm in the STM32F446 datasheet). QEMU's
 * netduinoplus2 (STM32F405) has these regions at the same addresses, so one script serves both.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM); /* full-descending stack starts at the top of RAM */
_min_stack_size = 0x800;             /* the link fails if less than this is left */

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector)) /* booting from flash, this is also visible at address 0 */
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.exidx : { *(.ARM.exidx*) } > FLASH

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH /* runs in RAM, initial values stored in flash */
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    .stack_reserve (NOLOAD) :
    {
        . = ALIGN(8);
        . = . + _min_stack_size;
    } > RAM
}
