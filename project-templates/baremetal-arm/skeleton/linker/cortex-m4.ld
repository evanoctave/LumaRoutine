/* Memory map of QEMU's mps2-an386 (Arm MPS2 board, AN386 Cortex-M4 image). Only part of each
 * region is claimed, so the image stays small enough to move to a microcontroller: change
 * MEMORY to your chip's flash and SRAM and check the sizes in its datasheet.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM); /* full-descending stack starts at the top of RAM */
_min_stack_size = 0x800;             /* the link fails if less than this is left */

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector)) /* the core reads the table from address 0 at reset */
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
