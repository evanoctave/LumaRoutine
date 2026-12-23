/* minimal.ld - linker script written from first principles for the chapter's worked example.
 *
 * Target: STM32F446RE (512 KiB flash at 0x0800_0000, 128 KiB SRAM at 0x2000_0000). QEMU's
 * netduinoplus2 machine (STM32F405: 1 MiB flash, same base addresses) is a superset, so an
 * image linked with this script runs there as well.
 *
 * A linker script answers three questions:
 *   1. MEMORY   - which address ranges exist, and what may be put there?
 *   2. SECTIONS - which input sections (from .o files) go into which output section, in which
 *                 order, and where is each output section stored (LMA) and used (VMA)?
 *   3. Symbols  - which addresses does the C code need to know (stack top, .data/.bss bounds)?
 */

ENTRY(Reset_Handler)            /* recorded in the ELF header; used by debuggers and by --gc-sections
                                   as a root. The CPU itself never reads it: it reads vector[1]. */

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}

/* Cortex-M stacks are full-descending: the first push stores at _estack - 4. */
_estack        = ORIGIN(RAM) + LENGTH(RAM);
_stack_reserve = 0x400;         /* the link fails if less than 1 KiB is left for the stack */

SECTIONS
{
    /* ---- flash ----------------------------------------------------------------------------- */

    /* The core reads word 0 (initial MSP) and word 1 (reset vector) from the start of flash, so
     * this output section must come first. KEEP: nothing references the table by name, so
     * --gc-sections would otherwise throw it away. */
    .isr_vector :
    {
        _svectors = .;
        KEEP(*(.isr_vector))
        _evectors = .;
    } > FLASH

    .text :
    {
        *(.text .text.*)        /* .text.<name> appears with -ffunction-sections */
    } > FLASH

    .rodata :
    {
        *(.rodata .rodata.*)    /* const objects and string literals: used in place, never copied */
        . = ALIGN(4);           /* so that the next thing in flash (.data's image) is word-aligned */
    } > FLASH

    /* Unwind index emitted by some libgcc routines. Harmless, but it must be placed somewhere. */
    .ARM.exidx :
    {
        *(.ARM.exidx .ARM.exidx.*)
        . = ALIGN(4);
    } > FLASH

    /* ---- RAM ------------------------------------------------------------------------------- */

    /* Initialised variables. VMA (where the code expects them) is in RAM; LMA (where the bytes
     * are stored in the image) is in flash, directly after everything above. Reset_Handler copies
     * [_sidata, _sidata + (_edata - _sdata)) to [_sdata, _edata). */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);           /* the copy loop moves whole words */
        _edata = .;
    } > RAM AT> FLASH

    _sidata = LOADADDR(.data);

    /* Zero-initialised variables. NOLOAD: the section occupies address space but contributes no
     * bytes to the image. Reset_Handler writes the zeros. */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss .bss.*)
        *(COMMON)               /* tentative definitions when compiling with -fcommon */
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Not part of the image; keep the output free of compiler version strings. */
    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

/* Checks that turn silent corruption into a link error. */
ASSERT(_svectors == ORIGIN(FLASH), "vector table is not at the start of flash")
ASSERT(_evectors - _svectors >= 8, "vector table is missing (was .isr_vector garbage-collected?)")
ASSERT(_estack % 8 == 0, "initial stack pointer must be 8-byte aligned (AAPCS)")
ASSERT(_ebss + _stack_reserve <= _estack, "RAM is full: less than _stack_reserve left for the stack")
