/* ramfunc.ld - SOLUTION to exercise 11: an output section that runs from RAM.
 *
 * .ramfunc is treated exactly like .data: VMA in RAM, LMA in flash, copied by Reset_Handler.
 * It is a separate output section so that it appears on its own in the map file and in
 * `objdump -h`, and so that its cost in RAM can be read directly.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .ramfunc :
    {
        . = ALIGN(4);
        _sramfunc = .;
        *(.ramfunc .ramfunc.*)
        . = ALIGN(4);
        _eramfunc = .;
    } > RAM AT> FLASH
    _siramfunc = LOADADDR(.ramfunc);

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

ASSERT(_ebss + 0x400 <= _estack, "less than 1 KiB of RAM left for the stack")
