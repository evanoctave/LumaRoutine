/* lab.ld - STARTER. This links, and that is all it does: `make test` fails on it.
 *
 * Target: TI Stellaris LM3S6965 as modelled by QEMU's lm3s6965evb machine
 *   flash : 256 KiB at 0x0000_0000
 *   SRAM  :  64 KiB at 0x2000_0000
 *
 * Your job (see ../lab.md for the requirements): turn this into a real linker script.
 */

ENTRY(Reset_Handler)

MEMORY
{
    /* TODO(lab): these are the STM32F446RE numbers from the chapter. This is a different chip. */
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}

/* TODO(lab): placeholders so that the starter links. Replace each with the real definition
 * (most belong inside SECTIONS) and delete the placeholder. */
_estack = 0;
_sidata = 0;
_sdata  = 0;
_edata  = 0;
_sbss   = 0;
_ebss   = 0;

SECTIONS
{
    /* TODO(lab): no thought has gone into order, load addresses, alignment, KEEP, .noinit or
     * the stack. */
    .text : { *(.text*) *(.rodata*) *(.isr_vector) } > FLASH
    .data : { *(.data*) }                            > RAM
    .bss  : { *(.bss*) *(COMMON) }                   > RAM
}
