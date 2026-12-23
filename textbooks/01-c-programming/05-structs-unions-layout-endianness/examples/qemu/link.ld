/* Minimal image: valid for both -M microbit and -M mps2-an385 (flash at 0, RAM at 0x20000000).
 * No .data or .bss copy is done at reset, so the link fails if either is non-empty. */
ENTRY(reset_handler)
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 64K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 8K
}
SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } > FLASH
    .data : { *(.data*) } > RAM AT > FLASH
    .bss  : { *(.bss*) *(COMMON) } > RAM
    ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "startup does not initialise RAM")
    /DISCARD/ : { *(.ARM.exidx*) }
}
