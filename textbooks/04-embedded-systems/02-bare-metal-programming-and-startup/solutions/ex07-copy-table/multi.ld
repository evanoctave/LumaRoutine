/* multi.ld - SOLUTION to exercise 7: two RAM regions and linker-generated init tables.
 *
 * STM32F446RE RAM as two regions (base addresses from stm32f446xx.h: SRAM1_BASE, SRAM2_BASE):
 *   SRAM1 112 KiB at 0x2000_0000   .data, .bss, stack
 *   SRAM2  16 KiB at 0x2001_C000   .sram2_data, .sram2_bss
 * Reset_Handler no longer knows any section by name: it walks two tables that this script
 * writes into flash with LONG().
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
    SRAM1 (rw) : ORIGIN = 0x20000000, LENGTH = 112K
    SRAM2 (rw) : ORIGIN = 0x2001C000, LENGTH = 16K
}

_estack = ORIGIN(SRAM1) + LENGTH(SRAM1);

SECTIONS
{
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    /* One record per region to copy: { load address, run start, run end }.
     * One record per region to clear: { start, end }.
     * LONG(expr) stores a 32-bit value in the output section. The expressions refer to sections
     * defined further down; the linker resolves them after layout. KEEP is not needed: these
     * bytes are created by the script itself, not garbage-collected input sections. */
    .init_tables :
    {
        . = ALIGN(4);
        __copy_table_start = .;
        LONG(LOADADDR(.data))       LONG(ADDR(.data))       LONG(ADDR(.data) + SIZEOF(.data))
        LONG(LOADADDR(.sram2_data)) LONG(ADDR(.sram2_data)) LONG(ADDR(.sram2_data) + SIZEOF(.sram2_data))
        __copy_table_end = .;
        __zero_table_start = .;
        LONG(ADDR(.bss))       LONG(ADDR(.bss) + SIZEOF(.bss))
        LONG(ADDR(.sram2_bss)) LONG(ADDR(.sram2_bss) + SIZEOF(.sram2_bss))
        __zero_table_end = .;
    } > FLASH

    .data : ALIGN(4)
    {
        *(.data .data.*)
        . = ALIGN(4);
    } > SRAM1 AT> FLASH

    .bss (NOLOAD) : ALIGN(4)
    {
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
    } > SRAM1

    .sram2_data : ALIGN(4)
    {
        *(.sram2_data .sram2_data.*)
        . = ALIGN(4);
    } > SRAM2 AT> FLASH

    .sram2_bss (NOLOAD) : ALIGN(4)
    {
        *(.sram2_bss .sram2_bss.*)
        . = ALIGN(4);
    } > SRAM2

    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

ASSERT(ADDR(.bss) + SIZEOF(.bss) + 0x400 <= _estack, "less than 1 KiB left for the stack in SRAM1")
