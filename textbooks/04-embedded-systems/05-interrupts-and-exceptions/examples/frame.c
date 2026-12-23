/* Look at what the hardware pushed: capture the eight-word exception frame and EXC_RETURN. */
#include "board.h"

static volatile uint32_t g_frame[8];
static volatile uint32_t g_frame_addr, g_exc_return, g_ipsr;

/* Called (by a branch, not a call) from the naked handler below. */
__attribute__((used)) void capture_frame(const uint32_t *frame, uint32_t exc_return)
{
    for (int i = 0; i < 8; i++) {
        g_frame[i] = frame[i];
    }
    g_frame_addr = (uint32_t)(uintptr_t)frame;
    g_exc_return = exc_return;
    g_ipsr = __get_IPSR();
}

/* naked: no compiler prologue, so SP still points at the hardware frame and LR still holds
 * EXC_RETURN. EXC_RETURN bit 2 says which stack received the frame. */
__attribute__((naked)) void TIM2_IRQHandler(void)
{
    __asm__ volatile (
        "tst   lr, #4          \n"
        "ite   eq              \n"
        "mrseq r0, msp         \n"
        "mrsne r0, psp         \n"
        "mov   r1, lr          \n"
        "b     capture_frame   \n"   /* its `bx lr` performs the exception return */
    );
}

/* Load recognisable values into the caller-saved registers, then pend TIM2 with one STR.
 * SP is first rounded down to 8 bytes and then lowered by `skew` (0 or 4). */
__attribute__((noinline)) static uint32_t pend_with_known_registers(uint32_t skew)
{
    uint32_t sp_before, sp_at_pend;
    __asm__ volatile (
        "mov  %[old], sp           \n"
        "bic  %[at], %[old], #7    \n"
        "sub  %[at], %[at], %[skew]\n"
        "mov  sp, %[at]            \n"
        "movs r0, #0x11            \n"
        "movs r1, #0x22            \n"
        "movs r2, #0x33            \n"
        "movs r3, #0x44            \n"
        "mov  r12, #0x55           \n"
        "str  %[bit], [%[ispr]]    \n"   /* the interrupt is taken here ... */
        "dsb                       \n"
        "isb                       \n"   /* ... or at the latest here */
        "mov  sp, %[old]           \n"
        : [old] "=&r" (sp_before), [at] "=&r" (sp_at_pend)
        : [skew] "r" (skew), [bit] "r" (1u << TIM2_IRQn), [ispr] "r" (&NVIC->ISPR[0])
        : "r0", "r1", "r2", "r3", "r12", "lr", "cc", "memory");
    return sp_at_pend;
}

static int run(uint32_t skew)
{
    static const char *const names[8] = { "r0  ", "r1  ", "r2  ", "r3  ",
                                          "r12 ", "lr  ", "pc  ", "xPSR" };
    uint32_t sp = pend_with_known_registers(skew);

    show_hex("SP when pended   = ", sp);
    show_hex("frame address    = ", g_frame_addr);
    for (int i = 0; i < 8; i++) {
        put_str("  ["); put_u32((uint32_t)i * 4u); put_str(i < 3 ? "]  " : "] ");
        put_str(names[i]); show_hex(" = ", g_frame[i]);
    }
    show_hex("EXC_RETURN       = ", g_exc_return);
    show_u32("IPSR in handler  = ", g_ipsr);
    show_u32("bytes consumed   = ", sp - g_frame_addr);

    uint32_t padded = (g_frame[7] >> 9) & 1u;       /* stacked xPSR bit 9 */
    int ok = g_frame[0] == 0x11u && g_frame[3] == 0x44u && g_frame[4] == 0x55u
             && (g_frame_addr % 8u) == 0u
             && sp - g_frame_addr == 32u + 4u * padded;
    return ok ? 0 : 1;
}

int main(void)
{
    NVIC_EnableIRQ(TIM2_IRQn);
    put_str("--- SP on an 8-byte boundary\n");
    int rc = run(0u);
    put_str("--- SP 4 bytes off an 8-byte boundary\n");
    rc |= run(4u);
    return rc;
}
