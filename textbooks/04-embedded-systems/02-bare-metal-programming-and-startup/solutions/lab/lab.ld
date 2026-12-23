/* lab.ld - REFERENCE SOLUTION for the chapter lab. Try the lab before you read this.
 *
 * Target: TI Stellaris LM3S6965 as modelled by QEMU's lm3s6965evb machine
 *   flash : 256 KiB at 0x0000_0000
 *   SRAM  :  64 KiB at 0x2000_0000
 *
 * RAM, bottom to top:  .data | .bss | .noinit | (free: stack grows down into it) | _estack
 */

ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rw) : ORIGIN = 0x20000000, LENGTH = 64K
}

_estack    = ORIGIN(RAM) + LENGTH(RAM);
_min_stack = 1K;

SECTIONS
{
    /* First in flash: on this chip that is address 0, where the core looks after reset.
     * KEEP because nothing refers to g_vectors by name and the build uses --gc-sections. */
    .isr_vector :
    {
        _svectors = .;
        KEEP(*(.isr_vector))
        _evectors = .;
    } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);                   /* .data's load image follows: keep it word-aligned */
    } > FLASH

    .ARM.exidx :
    {
        *(.ARM.exidx .ARM.exidx.*)
        . = ALIGN(4);
    } > FLASH

    /* Runs in RAM (VMA), stored in flash (LMA): "> RAM AT> FLASH". */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);                   /* t_bytes[5] and friends: pad so whole words can be copied */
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

    /* Deliberately AFTER _ebss and outside every start/end pair: startup never writes here, so
     * the contents survive anything short of losing power. */
    .noinit (NOLOAD) :
    {
        . = ALIGN(4);
        *(.noinit .noinit.*)
        . = ALIGN(4);
        _enoinit = .;
    } > RAM

    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

ASSERT(_svectors == ORIGIN(FLASH), "vector table is not at the start of flash")
ASSERT(_evectors - _svectors >= 16 * 4, "vector table has fewer than the 16 system entries")
ASSERT(_enoinit + _min_stack <= _estack, "less than 1 KiB of RAM left for the stack")
