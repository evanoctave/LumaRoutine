/* Address-space model of the STM32F446RE. See memmap.h.
 *
 * Sources for the numbers:
 *   - architectural regions: Armv7-M Architecture Reference Manual, "The system address map";
 *   - peripheral bases, bus bases, RCC enable bits: third_party/cmsis/device-stm32f4/
 *     stm32f446xx.h (checked mechanically by tools/verify_against_cmsis.py);
 *   - core peripheral bases: third_party/cmsis/core/core_cm4.h (checked the same way);
 *   - rows marked "RM" below are from RM0390 as the author remembers it and are NOT in the
 *     CMSIS header, so the script cannot check them. Confirm them in RM0390 "Memory map".
 */
#include "memmap.h"

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static const mm_arch_region_t k_arch[] = {
    { "Code",            0x00000000u, 0x1FFFFFFFu, false, "program code and constant data; vector table at reset" },
    { "SRAM",            0x20000000u, 0x3FFFFFFFu, false, "read-write data; code may run here; bit-band at +0x02000000" },
    { "Peripheral",      0x40000000u, 0x5FFFFFFFu, true,  "vendor peripherals; bit-band at +0x02000000" },
    { "External RAM",    0x60000000u, 0x9FFFFFFFu, false, "off-chip memory" },
    { "External device", 0xA0000000u, 0xDFFFFFFFu, true,  "off-chip peripherals" },
    { "Private peripheral bus", 0xE0000000u, 0xE00FFFFFu, true, "core peripherals: NVIC, SysTick, SCB, MPU, FPU, debug" },
    { "Vendor-specific", 0xE0100000u, 0xFFFFFFFFu, true,  "reserved for the chip vendor" },
};

static const mm_device_region_t k_device[] = {
    { "boot alias",    0x00000000u, 0x0007FFFFu, "mirror of main flash, system memory or SRAM, chosen by BOOT pins / SYSCFG_MEMRMP" },
    { "main flash",    0x08000000u, 0x0807FFFFu, "512 KiB program flash (FLASH_BASE..FLASH_END)" },
    { "system memory", 0x1FFF0000u, 0x1FFF77FFu, "ST factory bootloader ROM (RM)" },
    { "OTP area",      0x1FFF7800u, 0x1FFF7A0Fu, "528 bytes one-time-programmable (FLASH_OTP_BASE..FLASH_OTP_END)" },
    { "unique ID",     0x1FFF7A10u, 0x1FFF7A1Bu, "96-bit unique device ID (UID_BASE)" },
    { "flash size",    0x1FFF7A22u, 0x1FFF7A23u, "16-bit flash size in KiB (FLASHSIZE_BASE)" },
    { "option bytes",  0x1FFFC000u, 0x1FFFC00Fu, "read protection, BOR level, watchdog mode, write protection (RM)" },
    { "SRAM1",         0x20000000u, 0x2001BFFFu, "112 KiB main RAM (SRAM1_BASE)" },
    { "SRAM2",         0x2001C000u, 0x2001FFFFu, "16 KiB auxiliary RAM (SRAM2_BASE), contiguous with SRAM1" },
    { "SRAM bit-band alias", 0x22000000u, 0x223FFFFFu, "one 32-bit word per bit of SRAM1+SRAM2 (SRAM1_BB_BASE)" },
    { "peripheral bit-band alias", 0x42000000u, 0x43FFFFFFu, "one 32-bit word per bit of 0x40000000-0x400FFFFF (PERIPH_BB_BASE)" },
    { "external memory", 0x60000000u, 0x9FFFFFFFu, "FMC / QUADSPI memory windows; needs pins the 64-pin package mostly lacks" },
    { "external memory", 0xC0000000u, 0xDFFFFFFFu, "FMC SDRAM windows (RM)" },
};

#define P_APB1(n, base, enbit)   { #n, (base), 0x400u, MM_BUS_APB1, "APB1ENR", (enbit), #n "EN", NULL }
#define P_APB2(n, base, enbit)   { #n, (base), 0x400u, MM_BUS_APB2, "APB2ENR", (enbit), #n "EN", NULL }
#define P_AHB1(n, base, enbit)   { #n, (base), 0x400u, MM_BUS_AHB1, "AHB1ENR", (enbit), #n "EN", NULL }
#define P_NOGATE(n, base, size, bus) { #n, (base), (size), (bus), NULL, -1, NULL, NULL }

/* Sorted by base address; windows must not overlap (test_memmap.c checks both). */
static const mm_periph_t k_periph[] = {
    /* ---- APB1 (PCLK1): 0x40000000 ---- */
    P_APB1(TIM2,    0x40000000u, 0),
    P_APB1(TIM3,    0x40000400u, 1),
    P_APB1(TIM4,    0x40000800u, 2),
    P_APB1(TIM5,    0x40000C00u, 3),
    P_APB1(TIM6,    0x40001000u, 4),
    P_APB1(TIM7,    0x40001400u, 5),
    P_APB1(TIM12,   0x40001800u, 6),
    P_APB1(TIM13,   0x40001C00u, 7),
    P_APB1(TIM14,   0x40002000u, 8),
    P_NOGATE(RTC,   0x40002800u, 0x400u, MM_BUS_APB1),   /* clocked from the backup domain (RCC_BDCR) */
    P_APB1(WWDG,    0x40002C00u, 11),
    P_NOGATE(IWDG,  0x40003000u, 0x400u, MM_BUS_APB1),   /* runs from LSI, cannot be gated          */
    P_APB1(SPI2,    0x40003800u, 14),
    P_APB1(SPI3,    0x40003C00u, 15),
    P_APB1(SPDIFRX, 0x40004000u, 16),
    P_APB1(USART2,  0x40004400u, 17),
    P_APB1(USART3,  0x40004800u, 18),
    P_APB1(UART4,   0x40004C00u, 19),
    P_APB1(UART5,   0x40005000u, 20),
    P_APB1(I2C1,    0x40005400u, 21),
    P_APB1(I2C2,    0x40005800u, 22),
    P_APB1(I2C3,    0x40005C00u, 23),
    P_APB1(FMPI2C1, 0x40006000u, 24),
    P_APB1(CAN1,    0x40006400u, 25),
    P_APB1(CAN2,    0x40006800u, 26),
    P_APB1(CEC,     0x40006C00u, 27),
    P_APB1(PWR,     0x40007000u, 28),
    P_APB1(DAC,     0x40007400u, 29),
    /* ---- APB2 (PCLK2): 0x40010000 ---- */
    P_APB2(TIM1,    0x40010000u, 0),
    P_APB2(TIM8,    0x40010400u, 1),
    P_APB2(USART1,  0x40011000u, 4),
    P_APB2(USART6,  0x40011400u, 5),
    { "ADC1", 0x40012000u, 0x100u, MM_BUS_APB2, "APB2ENR", 8,  "ADC1EN", NULL },
    { "ADC2", 0x40012100u, 0x100u, MM_BUS_APB2, "APB2ENR", 9,  "ADC2EN", NULL },
    { "ADC3", 0x40012200u, 0x100u, MM_BUS_APB2, "APB2ENR", 10, "ADC3EN", NULL },
    { "ADC123_COMMON", 0x40012300u, 0x100u, MM_BUS_APB2, NULL, -1, NULL, NULL },
    P_APB2(SDIO,    0x40012C00u, 11),
    P_APB2(SPI1,    0x40013000u, 12),
    P_APB2(SPI4,    0x40013400u, 13),
    P_APB2(SYSCFG,  0x40013800u, 14),
    P_NOGATE(EXTI,  0x40013C00u, 0x400u, MM_BUS_APB2),
    P_APB2(TIM9,    0x40014000u, 16),
    P_APB2(TIM10,   0x40014400u, 17),
    P_APB2(TIM11,   0x40014800u, 18),
    P_APB2(SAI1,    0x40015800u, 22),
    P_APB2(SAI2,    0x40015C00u, 23),
    /* ---- AHB1 (HCLK): 0x40020000 ---- */
    P_AHB1(GPIOA,   0x40020000u, 0),
    P_AHB1(GPIOB,   0x40020400u, 1),
    P_AHB1(GPIOC,   0x40020800u, 2),
    P_AHB1(GPIOD,   0x40020C00u, 3),
    P_AHB1(GPIOE,   0x40021000u, 4),
    P_AHB1(GPIOF,   0x40021400u, 5),
    P_AHB1(GPIOG,   0x40021800u, 6),
    P_AHB1(GPIOH,   0x40021C00u, 7),
    P_AHB1(CRC,     0x40023000u, 12),
    P_NOGATE(RCC,   0x40023800u, 0x400u, MM_BUS_AHB1),   /* the gatekeeper is never gated           */
    { "FLASH",  0x40023C00u, 0x400u,  MM_BUS_AHB1, NULL, -1, NULL, "FLASH_R_BASE" },
    { "BKPSRAM", 0x40024000u, 0x1000u, MM_BUS_AHB1, "AHB1ENR", 18, "BKPSRAMEN", NULL },
    P_AHB1(DMA1,    0x40026000u, 21),
    P_AHB1(DMA2,    0x40026400u, 22),
    { "USB_OTG_HS", 0x40040000u, 0x40000u, MM_BUS_AHB1, "AHB1ENR", 29, "OTGHSEN", "USB_OTG_HS_PERIPH_BASE" },
    /* ---- AHB2 (HCLK): 0x50000000 ---- */
    { "USB_OTG_FS", 0x50000000u, 0x40000u, MM_BUS_AHB2, "AHB2ENR", 7, "OTGFSEN", "USB_OTG_FS_PERIPH_BASE" },
    { "DCMI",       0x50050000u, 0x400u,   MM_BUS_AHB2, "AHB2ENR", 0, "DCMIEN",  NULL },
    /* ---- AHB3 (HCLK): control registers of the external-memory controllers ---- */
    { "FMC",        0xA0000000u, 0x1000u,  MM_BUS_AHB3, "AHB3ENR", 0, "FMCEN",  "FMC_R_BASE" },
    { "QUADSPI",    0xA0001000u, 0x1000u,  MM_BUS_AHB3, "AHB3ENR", 1, "QSPIEN", "QSPI_R_BASE" },
    /* ---- Private peripheral bus: inside the Cortex-M4 itself, always clocked ---- */
    P_NOGATE(ITM,      0xE0000000u, 0x1000u, MM_BUS_PPB),
    P_NOGATE(DWT,      0xE0001000u, 0x1000u, MM_BUS_PPB),
    { "FPB",       0xE0002000u, 0x1000u, MM_BUS_PPB, NULL, -1, NULL, "-" },   /* Armv7-M ARM; no CMSIS macro */
    { "SCnSCB",    0xE000E000u, 0x10u,   MM_BUS_PPB, NULL, -1, NULL, "SCS_BASE" },
    P_NOGATE(SysTick,  0xE000E010u, 0x10u,   MM_BUS_PPB),
    P_NOGATE(NVIC,     0xE000E100u, 0xC00u,  MM_BUS_PPB),
    P_NOGATE(SCB,      0xE000ED00u, 0x90u,   MM_BUS_PPB),
    P_NOGATE(MPU,      0xE000ED90u, 0x2Cu,   MM_BUS_PPB),
    P_NOGATE(CoreDebug, 0xE000EDF0u, 0x10u,  MM_BUS_PPB),
    P_NOGATE(FPU,      0xE000EF30u, 0x1Cu,   MM_BUS_PPB),
    P_NOGATE(TPI,      0xE0040000u, 0x1000u, MM_BUS_PPB),
    { "ETM",       0xE0041000u, 0x1000u, MM_BUS_PPB, NULL, -1, NULL, "-" },   /* Armv7-M ARM; no CMSIS macro */
    P_NOGATE(DBGMCU,   0xE0042000u, 0x400u,  MM_BUS_PPB),                     /* ST's debug-control block   */
    { "ROM table", 0xE00FF000u, 0x1000u, MM_BUS_PPB, NULL, -1, NULL, "-" },   /* Armv7-M ARM; no CMSIS macro */
};

const mm_arch_region_t *mm_arch_region(uint32_t addr)
{
    for (size_t i = 0; i < ARRAY_LEN(k_arch); i++) {
        if (addr >= k_arch[i].first && addr <= k_arch[i].last) {
            return &k_arch[i];
        }
    }
    return &k_arch[ARRAY_LEN(k_arch) - 1u];   /* unreachable: the table tiles 0..0xFFFFFFFF */
}

const mm_device_region_t *mm_device_region(uint32_t addr)
{
    for (size_t i = 0; i < ARRAY_LEN(k_device); i++) {
        if (addr >= k_device[i].first && addr <= k_device[i].last) {
            return &k_device[i];
        }
    }
    return NULL;
}

const mm_periph_t *mm_peripheral(uint32_t addr)
{
    for (size_t i = 0; i < ARRAY_LEN(k_periph); i++) {
        /* (addr - base) < size is the overflow-safe form of base <= addr < base + size. */
        if (addr >= k_periph[i].base && (addr - k_periph[i].base) < k_periph[i].size) {
            return &k_periph[i];
        }
    }
    return NULL;
}

mm_bus_t mm_bus_of(uint32_t addr)
{
    /* Ranges from stm32f446xx.h: APB1PERIPH_BASE, APB2PERIPH_BASE, AHB1PERIPH_BASE,
     * AHB2PERIPH_BASE; AHB3 holds the FMC/QUADSPI control registers at FMC_R_BASE. */
    if (addr >= 0x40000000u && addr <= 0x4000FFFFu) { return MM_BUS_APB1; }
    if (addr >= 0x40010000u && addr <= 0x4001FFFFu) { return MM_BUS_APB2; }
    if (addr >= 0x40020000u && addr <= 0x4007FFFFu) { return MM_BUS_AHB1; }
    if (addr >= 0x50000000u && addr <= 0x5FFFFFFFu) { return MM_BUS_AHB2; }
    if (addr >= 0xA0000000u && addr <= 0xA0001FFFu) { return MM_BUS_AHB3; }
    if (addr >= 0xE0000000u && addr <= 0xE00FFFFFu) { return MM_BUS_PPB; }
    return MM_BUS_NONE;
}

const char *mm_bus_name(mm_bus_t bus)
{
    switch (bus) {
    case MM_BUS_APB1: return "APB1";
    case MM_BUS_APB2: return "APB2";
    case MM_BUS_AHB1: return "AHB1";
    case MM_BUS_AHB2: return "AHB2";
    case MM_BUS_AHB3: return "AHB3";
    case MM_BUS_PPB:  return "PPB";
    case MM_BUS_NONE: break;
    }
    return "-";
}

const mm_arch_region_t *mm_arch_table(size_t *count)
{
    *count = ARRAY_LEN(k_arch);
    return k_arch;
}

const mm_device_region_t *mm_device_table(size_t *count)
{
    *count = ARRAY_LEN(k_device);
    return k_device;
}

const mm_periph_t *mm_periph_table(size_t *count)
{
    *count = ARRAY_LEN(k_periph);
    return k_periph;
}
