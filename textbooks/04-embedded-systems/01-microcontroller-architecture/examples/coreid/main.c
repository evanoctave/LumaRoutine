/* coreid: ask a Cortex-M microcontroller what it is, using nothing but fixed addresses.
 *
 * Everything this program reads lives at an address fixed by the Armv7-M architecture (the
 * System Control Space at 0xE000E000) or by the STM32F4 memory map (flash at 0x08000000,
 * aliased at 0x00000000). That is the point of the example: no vendor library, no discovery
 * protocol, no device tree - the map is the interface.
 *
 * Register names, offsets and field positions follow third_party/cmsis/core/core_cm4.h
 * (SCB_Type, SCnSCB_Type, MPU_Type, FPU_Type, SysTick_Type, NVIC_Type). They are spelled out
 * as plain addresses so that every number in the output can be traced to a line of this file.
 *
 * Run target: QEMU 8.2 `-M netduinoplus2` (an STM32F405 model). The values printed are the
 * EMULATOR's answers; a real STM32F446RE answers differently in the places the chapter marks.
 * Build with -DREAL_BOARD to add the three STM32-specific identity reads that QEMU does not
 * model (compiled in this repository, never run on hardware).
 */
#include <stdint.h>
#include "uart_console.h"

/* ---- Armv7-M System Control Space (core_cm4.h: SCS_BASE = 0xE000E000) ------------------- */
#define SCnSCB_ICTR   REG32(0xE000E004u)   /* Interrupt Controller Type                      */
#define NVIC_IPR0     (*(volatile uint8_t *)0xE000E400u)   /* priority byte of IRQ 0         */
#define SCB_CPUID     REG32(0xE000ED00u)   /* SCB_BASE + 0x00                                */
#define SCB_VTOR      REG32(0xE000ED08u)   /* SCB_BASE + 0x08  vector table offset           */
#define SCB_AIRCR     REG32(0xE000ED0Cu)   /* SCB_BASE + 0x0C                                */
#define SCB_CPACR     REG32(0xE000ED88u)   /* SCB_BASE + 0x88  coprocessor access control    */
#define MPU_TYPE      REG32(0xE000ED90u)   /* MPU_BASE + 0x00                                */
#define FPU_MVFR0     REG32(0xE000EF40u)   /* FPU_BASE + 0x10  media and FP feature reg 0    */

#define SCB_CPUID_IMPLEMENTER(x)  (((x) >> 24) & 0xFFu)
#define SCB_CPUID_VARIANT(x)      (((x) >> 20) & 0xFu)
#define SCB_CPUID_ARCHITECTURE(x) (((x) >> 16) & 0xFu)
#define SCB_CPUID_PARTNO(x)       (((x) >> 4) & 0xFFFu)
#define SCB_CPUID_REVISION(x)     ((x) & 0xFu)
#define SCB_AIRCR_ENDIANESS       (1u << 15)
#define MPU_TYPE_DREGION(x)       (((x) >> 8) & 0xFFu)
#define FPU_MVFR0_SINGLE(x)       (((x) >> 4) & 0xFu)
#define FPU_MVFR0_DOUBLE(x)       (((x) >> 8) & 0xFu)

/* ---- STM32F4 memory map (stm32f446xx.h: FLASH_BASE, SRAM1_BASE) ------------------------- */
#define FLASH_BASE_ADDR 0x08000000u
#define BOOT_ALIAS_ADDR 0x00000000u

#ifdef REAL_BOARD
/* STM32F446-specific identity. Not modelled by QEMU's netduinoplus2 machine. */
#define DBGMCU_IDCODE   REG32(0xE0042000u)                  /* DBGMCU_BASE: DEV_ID[11:0], REV_ID[31:16] */
#define FLASHSIZE_KB    (*(volatile uint16_t *)0x1FFF7A22u) /* FLASHSIZE_BASE */
#define UID_WORD(n)     REG32(0x1FFF7A10u + 4u * (n))       /* UID_BASE, 96 bits */
#endif

static const char k_banner[] = "coreid";   /* const + static storage -> .rodata -> flash    */
static uint32_t   g_counter = 1u;          /* initialised, writable  -> .data  -> RAM       */

/* Read a 32-bit word at an arbitrary address. Address 0 is a perfectly good address on a
 * microcontroller (the vector table lives there) but it is also C's null pointer, and a
 * compiler that can PROVE a pointer is null may treat the dereference as undefined behaviour
 * and delete or trap it. Passing the address through a volatile object hides the constant. */
static uint32_t peek32(uint32_t addr)
{
    volatile uint32_t laundered = addr;
    return *(volatile uint32_t *)(uintptr_t)laundered;
}

static void line(const char *label, uint32_t value)
{
    console_puts(label);
    console_put_hex32(value);
    console_puts("\n");
}

static void field(const char *label, uint32_t value, const char *meaning)
{
    console_puts(label);
    console_put_hex32(value);
    console_puts("  ");
    console_puts(meaning);
    console_puts("\n");
}

static const char *partno_name(uint32_t partno)
{
    switch (partno) {
    case 0xC20u: return "Cortex-M0";
    case 0xC60u: return "Cortex-M0+";
    case 0xC23u: return "Cortex-M3";
    case 0xC24u: return "Cortex-M4";
    case 0xC27u: return "Cortex-M7";
    default:     return "unknown part";
    }
}

/* How many priority bits does this NVIC implement? Unimplemented low bits read as zero, so
 * write all ones to one priority byte, read it back, restore it. */
static uint32_t nvic_priority_bits(void)
{
    uint8_t saved = NVIC_IPR0;
    NVIC_IPR0 = 0xFFu;
    uint8_t readback = NVIC_IPR0;
    NVIC_IPR0 = saved;
    uint32_t bits = 0u;
    while ((readback & 0x80u) != 0u) {
        bits++;
        readback = (uint8_t)(readback << 1);
    }
    return bits;
}

int main(void)
{
    uint32_t stack_marker = 0u;            /* automatic storage -> the stack -> top of RAM  */
    console_init();

    console_puts("== core identification (Armv7-M system control space) ==\n");
    uint32_t cpuid = SCB_CPUID;
    line("CPUID        = ", cpuid);
    field("  implementer  ", SCB_CPUID_IMPLEMENTER(cpuid),
          SCB_CPUID_IMPLEMENTER(cpuid) == 0x41u ? "'A' = Arm" : "not Arm");
    field("  architecture ", SCB_CPUID_ARCHITECTURE(cpuid),
          SCB_CPUID_ARCHITECTURE(cpuid) == 0xFu ? "Armv7-M" : "other");
    field("  part number  ", SCB_CPUID_PARTNO(cpuid), partno_name(SCB_CPUID_PARTNO(cpuid)));
    console_puts("  revision     r");
    console_put_u32(SCB_CPUID_VARIANT(cpuid));
    console_puts("p");
    console_put_u32(SCB_CPUID_REVISION(cpuid));
    console_puts("\n");

    console_puts("== optional core features ==\n");
    uint32_t ictr = SCnSCB_ICTR;
    console_puts("ICTR         = ");
    console_put_hex32(ictr);
    console_puts("  up to ");
    console_put_u32(32u * ((ictr & 0xFu) + 1u));
    console_puts(" external interrupt lines\n");
    console_puts("NVIC priority bits implemented: ");
    console_put_u32(nvic_priority_bits());
    console_puts("\n");
    uint32_t mpu = MPU_TYPE;
    console_puts("MPU_TYPE     = ");
    console_put_hex32(mpu);
    console_puts("  ");
    console_put_u32(MPU_TYPE_DREGION(mpu));
    console_puts(" MPU regions\n");
    uint32_t mvfr0 = FPU_MVFR0;
    field("MVFR0        = ", mvfr0,
          FPU_MVFR0_SINGLE(mvfr0) == 0u ? "no FPU"
          : (FPU_MVFR0_DOUBLE(mvfr0) == 0u ? "single-precision FPU only"
                                           : "single- and double-precision FPU"));
    field("CPACR        = ", SCB_CPACR,
          ((SCB_CPACR >> 20) & 0xFu) == 0xFu ? "FPU access enabled"
                                             : "FPU access disabled (the reset state)");
    field("AIRCR        = ", SCB_AIRCR,
          (SCB_AIRCR & SCB_AIRCR_ENDIANESS) != 0u ? "big-endian data" : "little-endian data");

    console_puts("== memory map in action ==\n");
    line("VTOR                 = ", SCB_VTOR);
    uint32_t sp_alias  = peek32(BOOT_ALIAS_ADDR);
    uint32_t sp_flash  = peek32(FLASH_BASE_ADDR);
    uint32_t pc_alias  = peek32(BOOT_ALIAS_ADDR + 4u);
    uint32_t pc_flash  = peek32(FLASH_BASE_ADDR + 4u);
    line("word at 0x00000000   = ", sp_alias);
    line("word at 0x08000000   = ", sp_flash);
    line("word at 0x00000004   = ", pc_alias);
    line("word at 0x08000004   = ", pc_flash);
    line("&main      (code)    = ", (uint32_t)(uintptr_t)&main);
    line("&k_banner  (.rodata) = ", (uint32_t)(uintptr_t)k_banner);
    line("&g_counter (.data)   = ", (uint32_t)(uintptr_t)&g_counter);
    line("&stack_marker        = ", (uint32_t)(uintptr_t)&stack_marker);

#ifdef REAL_BOARD
    console_puts("== STM32 device identity (real board only) ==\n");
    line("DBGMCU_IDCODE = ", DBGMCU_IDCODE);
    console_puts("flash size    = ");
    console_put_u32(FLASHSIZE_KB);
    console_puts(" KiB\n");
    line("UID[95:64]    = ", UID_WORD(2u));
    line("UID[63:32]    = ", UID_WORD(1u));
    line("UID[31:0]     = ", UID_WORD(0u));
#endif

    /* Self-check so that `make test` means something: an Arm Cortex-M4, flash visible through
     * both addresses, reset vector pointing into flash with the Thumb bit set, initial stack
     * pointer inside SRAM. */
    int ok = (SCB_CPUID_IMPLEMENTER(cpuid) == 0x41u)
          && (SCB_CPUID_PARTNO(cpuid) == 0xC24u)
          && (sp_alias == sp_flash) && (pc_alias == pc_flash)
          && ((pc_flash & 1u) == 1u)
          && ((pc_flash & 0xFFF00000u) == FLASH_BASE_ADDR)
          && ((sp_flash & 0xFFF00000u) == 0x20000000u);
    g_counter += stack_marker;             /* keep both objects alive in the image          */
    console_puts(ok ? "self-check: PASS\n" : "self-check: FAIL\n");
    return ok ? 0 : 1;
}
