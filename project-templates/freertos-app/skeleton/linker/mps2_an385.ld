/* Memory map: Arm Application Note AN385. Under QEMU "FLASH" is simply RAM at address 0,
 * loaded from the ELF file; the layout still matches what a real microcontroller needs. */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
    RAM   (rw)  : ORIGIN = 0x20000000, LENGTH = 4M
}

/* Initial main stack pointer, used before the scheduler starts and by exception handlers. */
_estack = ORIGIN(RAM) + LENGTH(RAM);
_main_stack_size = 4K;

/* Separate load segments, so that nothing is both writable and executable. */
PHDRS
{
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
    bss  PT_LOAD FLAGS(6);
}

SECTIONS
{
    .text :
    {
        KEEP(*(.isr_vector))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH :text

    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH :text

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH :data
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM :bss

    ASSERT(_ebss <= _estack - _main_stack_size, "RAM is full: no room left for the main stack")
}
