/* SysTick as a periodic time base, with a wrap-safe timeout and WFI instead of spinning. */
#include "board.h"

/* Start close to the 32-bit limit so that the counter wraps during the demonstration. */
static volatile uint32_t g_ms = 0xFFFFFFF0u;
static volatile uint32_t g_vectactive;

void SysTick_Handler(void)
{
    g_ms++;                                  /* only writer: this handler */
    g_vectactive = SCB->ICSR & SCB_ICSR_VECTACTIVE_Msk;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = g_ms;
    while ((uint32_t)(g_ms - start) < ms) {  /* unsigned difference survives the wrap */
        __WFI();                             /* sleep until any interrupt is pending */
    }
}

int main(void)
{
    /* 16 000 core clocks = 1 ms at the STM32F446 reset clock (16 MHz HSI). */
    if (SysTick_Config(16000u) != 0u) {
        return 1;
    }
    show_hex("SysTick priority byte   = ", SCB->SHP[11]);
    for (int i = 0; i < 4; i++) {
        uint32_t before = g_ms;
        delay_ms(10u);
        uint32_t after = g_ms;
        put_str("tick "); put_hex(before); put_str(" -> "); put_hex(after);
        show_u32("  elapsed ms = ", after - before);
        if (after - before < 10u) {
            return 1;
        }
    }
    show_u32("exception number in ISR = ", g_vectactive);
    return (g_vectactive == 15u) ? 0 : 1;
}
