/* paint.ld - SOLUTION to exercise 8: a stack region with explicit bounds.
 *
 * RAM, bottom to top:  .data | .bss | (unused) | stack: [_sstack, _estack)
 * The stack gets a fixed size and symbols at both ends, so that startup code can fill it with a
 * pattern and the application can later measure how deep it ever went.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}

_stack_size = 2K;
_estack     = ORIGIN(RAM) + LENGTH(RAM);
_sstack     = _estack - _stack_size;        /* lowest address the stack may use */

SECTIONS
{
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT> FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

ASSERT(_ebss <= _sstack, ".data + .bss overlap the stack region")
