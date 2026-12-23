/* qemu/main.c -- regprobe: poke real (emulated) registers and print what they do.
 *
 * Runs on QEMU's STM32F405 model (-M netduinoplus2) through the kit in
 * firmware-labs/common/qemu-stm32f4. Every line it prints is a register behaviour discussed
 * in the chapter; main() returns the number of failed checks, which becomes QEMU's exit
 * status (`make test`).
 *
 * What QEMU 8.2 cannot show (RCC clock gating, rc_w1 flags in EXTI, GPIO) is covered by the
 * host model in ../host/. Not run on a physical board.
 */
#include <stdint.h>

#include "stm32f446xx.h" /* vendor device header; pulls in the real core_cm4.h on the target */

#include "../bitband.h"
#include "../reg_io.h"
#include "../usart_min.h"

#define POLL_FOREVER 0xFFFFFFFFu

static uint32_t g_failed;
static volatile uint32_t g_isr_runs;
static volatile uint32_t g_ram_word;

/* ---- output through the code under test -------------------------------------------------- */
static void put(const char *s)
{
    while (*s != '\0') {
        if (*s == '\n') {
            (void)usart_min_putc(USART2, '\r', POLL_FOREVER);
        }
        (void)usart_min_putc(USART2, *s++, POLL_FOREVER);
    }
}

static void put_hex32(uint32_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[11] = "0x00000000";
    for (uint32_t i = 0u; i < 8u; i++) {
        text[9u - i] = digits[(v >> (4u * i)) & 0xFu];
    }
    put(text);
}

static void check(const char *what, uint32_t got, uint32_t expected)
{
    put(what);
    put(" = ");
    put_hex32(got);
    if (got == expected) {
        put("  ok\n");
    } else {
        put("  FAIL, expected ");
        put_hex32(expected);
        put("\n");
        g_failed++;
    }
}

static void info(const char *what, uint32_t value)
{
    put(what);
    put(" = ");
    put_hex32(value);
    put("\n");
}

/* ---- the "other context" for the race: SysTick exception, pended by software ------------- */
void SysTick_Handler(void)
{
    g_isr_runs++;
    reg_set_bits(&USART2->CR1, USART_CR1_RXNEIE); /* a perfectly reasonable RMW in an ISR */
}

/* A read-modify-write with the interrupt forced to arrive between the read and the write.
 * On real hardware the interrupt picks that moment by itself, once in a few million runs. */
static void rmw_with_interrupt_in_the_gap(volatile uint32_t *reg, uint32_t bits)
{
    uint32_t value = reg_read(reg);          /* read                                      */
    SCB->ICSR = SCB_ICSR_PENDSTSET_Msk;      /* <- the interrupt request arrives here     */
    __ISB();                                 /*    and is taken before the next statement */
    value |= bits;                           /* modify (a stale copy)                     */
    reg_write(reg, value);                   /* write: the ISR's change is overwritten    */
}

static void section_reset_values_and_fields(void)
{
    const uint32_t sr_rc_w0 = USART_SR_CTS | USART_SR_LBD | USART_SR_TC | USART_SR_RXNE;
    uint32_t sr_reset, sr_cleared, sr_after_tx, sr_strict;

    put("-- 1. reset values, field writes --\n");
    info("RCC->APB1ENR after clock_on (QEMU does not model RCC)", reg_read(&RCC->APB1ENR));
    check("USART2->BRR", reg_read(&USART2->BRR), 0x0000008Bu);
    check("USART2->CR1 (UE|TE)", reg_read(&USART2->CR1), USART_CR1_UE | USART_CR1_TE);

    usart_min_set_stop_bits(USART2, USART_MIN_STOP_2);
    check("USART2->CR2 after STOP=2", reg_read(&USART2->CR2), 0x00002000u);
    usart_min_set_stop_bits(USART2, USART_MIN_STOP_1);
    check("USART2->CR2 after STOP=1", reg_read(&USART2->CR2), 0x00000000u);

    put("-- 2. rc_w0 flag: SR.TC --\n");
    sr_reset = reg_read(&USART2->SR);
    usart_min_clear_tc(USART2);
    sr_cleared = reg_read(&USART2->SR);
    (void)usart_min_putc(USART2, '*', POLL_FOREVER); /* hardware sets TC again after a frame */
    sr_after_tx = reg_read(&USART2->SR);
    /* The strict form of the same clear: 1 only in the other rc_w0 flags, 0 in reserved bits.
     * Correct by the reference manual; QEMU 8.2's USART model answers differently, so this
     * line is printed as information and is not a pass/fail check. */
    reg_write(&USART2->SR, sr_rc_w0 & ~USART_SR_TC);
    sr_strict = reg_read(&USART2->SR);
    reg_clear_flags_w0(&USART2->SR, USART_SR_CTS | USART_SR_LBD | USART_SR_RXNE); /* undo */
    put("\n");
    check("SR before (TXE|TC)", sr_reset, USART_SR_TXE | USART_SR_TC);
    check("SR after clear_tc (TXE)", sr_cleared, USART_SR_TXE);
    check("SR after sending '*'", sr_after_tx, USART_SR_TXE | USART_SR_TC);
    info("SR after writing 0x00000320 (strict TC clear; the manual says 0x00000080)", sr_strict);
}

static void section_side_effects(void)
{
    uint32_t previous, now, first, second, guard;

    put("-- 3. reserved bits, write side effects, read side effects (SysTick) --\n");
    SysTick->CTRL = 0u;
    SysTick->LOAD = 0xFFFFFFFFu;
    check("LOAD after writing 0xFFFFFFFF", SysTick->LOAD, 0x00FFFFFFu);
    SysTick->VAL = 0x00001234u;
    check("VAL after writing 0x1234", SysTick->VAL, 0x00000000u);

    SysTick->LOAD = 9999u;
    SysTick->VAL = 0u;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk; /* no interrupt */
    previous = SysTick->VAL;                 /* VAL has no read side effect: safe to poll */
    for (guard = 0u; guard < 100000000u; guard++) {
        now = SysTick->VAL;
        if (now > previous) {
            break;                           /* the down-counter wrapped: COUNTFLAG is set */
        }
        previous = now;
    }
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk; /* stop counting; the flag stays */
    first = SysTick->CTRL;
    second = SysTick->CTRL;
    check("CTRL, first read", first, SysTick_CTRL_COUNTFLAG_Msk | SysTick_CTRL_CLKSOURCE_Msk);
    check("CTRL, second read", second, SysTick_CTRL_CLKSOURCE_Msk);
}

static void section_width_and_bitband(void)
{
    volatile uint32_t *alias;
    uint32_t cr1_addr = (uint32_t)(uintptr_t)&USART2->CR1;

    put("-- 4. access width: NVIC priority bytes --\n");
    NVIC->IP[USART2_IRQn] = 0x40u; /* one byte-wide store to 0xE000E426 */
    check("32-bit read of 0xE000E424 (IRQ 36..39)", *(volatile uint32_t *)0xE000E424u,
          0x00400000u);
    NVIC->IP[USART2_IRQn] = 0x00u;

    put("-- 5. bit-banding --\n");
    g_ram_word = 0u;
    alias = (volatile uint32_t *)(uintptr_t)bitband_alias_addr((uint32_t)(uintptr_t)&g_ram_word, 7u);
    *alias = 1u;
    check("RAM word after alias write of bit 7", g_ram_word, 0x00000080u);

    check("alias address of USART2->CR1 bit 12", bitband_alias_addr(cr1_addr, USART_CR1_M_Pos),
          0x420881B0u);
    alias = (volatile uint32_t *)(uintptr_t)bitband_alias_addr(cr1_addr, USART_CR1_M_Pos);
    *alias = 1u;
    check("CR1 after alias write 1 (M set)", reg_read(&USART2->CR1),
          USART_CR1_UE | USART_CR1_M | USART_CR1_TE);
    *alias = 0u;
    check("CR1 after alias write 0", reg_read(&USART2->CR1), USART_CR1_UE | USART_CR1_TE);
    alias = (volatile uint32_t *)(uintptr_t)bitband_alias_addr(cr1_addr, USART_CR1_UE_Pos);
    check("alias read of CR1 bit 13 (UE)", *alias, 1u);
}

static void section_rmw_race(void)
{
    uint32_t primask, runs_inside;

    put("-- 6. read-modify-write race, then a critical section --\n");
    rmw_with_interrupt_in_the_gap(&USART2->CR1, USART_CR1_TCIE);
    check("ISR runs", g_isr_runs, 1u);
    check("CR1 (ISR's RXNEIE lost)", reg_read(&USART2->CR1),
          USART_CR1_UE | USART_CR1_TE | USART_CR1_TCIE);

    reg_clear_bits(&USART2->CR1, USART_CR1_TCIE | USART_CR1_RXNEIE);

    primask = __get_PRIMASK(); /* critical section: save, mask, ..., restore */
    __disable_irq();
    rmw_with_interrupt_in_the_gap(&USART2->CR1, USART_CR1_TCIE);
    runs_inside = g_isr_runs;  /* still 1: the request is pending, not taken */
    __set_PRIMASK(primask);
    __ISB();                   /* the pended SysTick runs here, after our write */
    check("ISR runs inside the critical section", runs_inside, 1u);
    check("ISR runs after it", g_isr_runs, 2u);
    check("CR1 (both bits kept)", reg_read(&USART2->CR1),
          USART_CR1_UE | USART_CR1_TE | USART_CR1_TCIE | USART_CR1_RXNEIE);

    reg_clear_bits(&USART2->CR1, USART_CR1_TCIE | USART_CR1_RXNEIE);
}

int main(void)
{
    usart_min_clock_on(RCC);
    usart_min_start(USART2, 0x8Bu); /* 115200 baud from 16 MHz; QEMU ignores the divider */

    put("regprobe: register behaviour on QEMU netduinoplus2 (STM32F405 model)\n");
    section_reset_values_and_fields();
    section_side_effects();
    section_width_and_bitband();
    section_rmw_race();

    put("failed checks = ");
    put_hex32(g_failed);
    put("\n");
    return (int)g_failed;
}
