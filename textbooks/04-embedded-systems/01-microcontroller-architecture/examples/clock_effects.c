/* clock_effects: why "which clock feeds this peripheral, and at what frequency?" is the first
 * question for every UART and timer.
 *
 * HOST MODEL of two formulas from RM0390:
 *   USART, oversampling by 16:  baud = f_CK / (16 * USARTDIV), and the BRR register holds
 *                               USARTDIV as a 12.4 fixed-point number, so BRR = f_CK / baud
 *                               rounded to the nearest integer, and actual baud = f_CK / BRR.
 *   Timer:                      counter clock = f_TIMxCLK / (PSC + 1).
 * It computes numbers; it does not emulate a USART or a timer. QEMU cannot show this either:
 * its USART model ignores BRR entirely (see firmware-labs/common/qemu-stm32f4/README.md).
 */
#include <stdint.h>
#include <stdio.h>

/* BRR for oversampling by 16: round(f_ck / baud). Caller guarantees baud != 0. */
static uint32_t usart_brr(uint32_t fck_hz, uint32_t baud)
{
    return (fck_hz + baud / 2u) / baud;
}

static double percent_error(double actual, double wanted)
{
    return 100.0 * (actual - wanted) / wanted;
}

static void brr_table(void)
{
    static const uint32_t fck[]  = { 16000000u, 42000000u, 45000000u, 84000000u, 90000000u };
    static const uint32_t baud[] = { 9600u, 115200u, 921600u };

    printf("USART divider for each peripheral clock (oversampling by 16)\n");
    printf("%12s %8s %8s %12s %8s\n", "f_CK (Hz)", "target", "BRR", "actual", "error");
    for (size_t i = 0; i < sizeof fck / sizeof fck[0]; i++) {
        for (size_t j = 0; j < sizeof baud / sizeof baud[0]; j++) {
            uint32_t brr = usart_brr(fck[i], baud[j]);
            double actual = (double)fck[i] / (double)brr;
            printf("%12lu %8lu   0x%04lX %12.1f %+7.2f%%\n", (unsigned long)fck[i],
                   (unsigned long)baud[j], (unsigned long)brr, actual,
                   percent_error(actual, (double)baud[j]));
        }
    }
}

/* The classic bug: BRR was computed for the 16 MHz reset clock, then the clock tree was
 * reconfigured and nobody recomputed it. */
static void stale_brr(void)
{
    const uint32_t brr = usart_brr(16000000u, 115200u);
    static const uint32_t now[] = { 16000000u, 42000000u, 45000000u };

    printf("\nBRR = 0x%04lX was computed for 16 MHz / 115200 baud. Same BRR after a clock change:\n",
           (unsigned long)brr);
    for (size_t i = 0; i < sizeof now / sizeof now[0]; i++) {
        double actual = (double)now[i] / (double)brr;
        printf("  PCLK1 = %8lu Hz -> %9.1f baud (%+7.1f%%, %.2fx)\n", (unsigned long)now[i],
               actual, percent_error(actual, 115200.0), actual / 115200.0);
    }
}

/* Same story for a timer: PSC chosen for a 1 kHz counter clock at reset. */
static void stale_prescaler(void)
{
    const uint32_t psc = 16000u - 1u;
    struct { const char *config; uint32_t pclk1_hz; uint32_t apb1_div; } cases[] = {
        { "reset: HSI 16 MHz, APB1 /1",          16000000u, 1u },
        { "PLL 168 MHz, APB1 /4",                42000000u, 4u },
        { "PLL 180 MHz, APB1 /4",                45000000u, 4u },
    };

    printf("\nTIM2 with PSC = %lu (meant to give 1000 Hz):\n", (unsigned long)psc);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        /* RM0390 "Clocks": a timer on an APB bus whose prescaler is not 1 is clocked at
         * twice the bus frequency (with RCC_DCKCFGR.TIMPRE = 0, the reset value). */
        uint32_t timclk = (cases[i].apb1_div == 1u) ? cases[i].pclk1_hz : 2u * cases[i].pclk1_hz;
        printf("  %-28s PCLK1 = %8lu Hz, TIM2CLK = %8lu Hz -> %8.1f Hz\n", cases[i].config,
               (unsigned long)cases[i].pclk1_hz, (unsigned long)timclk,
               (double)timclk / (double)(psc + 1u));
    }
}

int main(void)
{
    brr_table();
    stale_brr();
    stale_prescaler();
    return 0;
}
