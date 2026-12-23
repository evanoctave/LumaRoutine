/*
 * Linker script for the heap/stack demo on QEMU's lm3s6965evb machine
 * (TI Stellaris LM3S6965, Cortex-M3: 256 KiB flash at 0x00000000, 64 KiB RAM at 0x20000000).
 *
 * RAM is laid out the way almost every small-MCU project lays it out:
 *
 *   0x20000000  .data   initialised globals (copied from flash at startup)
 *               .bss    zero-initialised globals
 *   _end        heap starts here and grows UP   (moved by _sbrk)
 *               ... free RAM ...
 *   _stack_limit        lowest address the stack is allowed to reach
 *   _estack     initial stack pointer; the stack grows DOWN from here
 *
 * Nothing in the hardware separates heap and stack: the only guard is the comparison
 * that _sbrk makes against _stack_limit.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

_estack         = ORIGIN(RAM) + LENGTH(RAM);  /* 0x20010000 */
_min_stack_size = 0x800;                      /* 2 KiB reserved for the stack */
_stack_limit    = _estack - _min_stack_size;

SECTIONS
{
    .text :
    {
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss :
    {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    . = ALIGN(8);
    _end = .;           /* first byte after all static data: the heap begins here */

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
