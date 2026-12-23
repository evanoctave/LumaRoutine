/*
 * link.ld - memory layout for the QEMU machine lm3s6965evb (Arm Cortex-M3).
 *
 *   FLASH  256 KiB at 0x00000000   non-volatile, execute-in-place, read-only at run time
 *   RAM     64 KiB at 0x20000000   volatile, contents undefined at power-on
 *
 * Every output section has two addresses:
 *   VMA (run address)   where the program expects the bytes to be while it runs
 *   LMA (load address)  where the bytes are stored in the image that is programmed
 * They differ only for .data: it must be writable (so it runs in RAM) but must also survive
 * power-off (so its initial values are stored in flash). "> RAM AT > FLASH" says exactly
 * that, and the startup code performs the copy.
 *
 * This is a teaching layout. Chapter tb-4-02 develops linker scripts and startup properly.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

_stack_size = 1024;   /* deliberately small so that the overflow demo is easy to trigger */

SECTIONS
{
    .text :
    {
        KEEP(*(.isr_vector))      /* vector table first: word 0 = initial SP, word 1 = reset */
        *(.text*)
        . = ALIGN(4);
    } > FLASH

    .rodata :
    {
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    _sidata = LOADADDR(.data);    /* where the initial values of .data sit in flash */

    .data :
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        _sbss = .;
        *(EXCLUDE_FILE(*neighbour.o) .bss*)
        *(COMMON)
        *neighbour.o(.bss*)       /* demo only: placed last, directly below the stack */
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* The stack is the next thing in RAM. It grows DOWN from _estack towards _sstack, and
     * what lies below _sstack is .bss. Nothing in the hardware marks that boundary. */
    .stack (NOLOAD) :
    {
        . = ALIGN(8);
        _sstack = .;
        . = . + _stack_size;
        _estack = .;
    } > RAM
}
