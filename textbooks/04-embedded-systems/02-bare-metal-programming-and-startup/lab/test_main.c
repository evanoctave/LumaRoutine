/* test_main.c - acceptance test for the lab. READ IT, DO NOT EDIT IT.
 *
 * It runs on QEMU's lm3s6965evb machine (TI Stellaris LM3S6965, Cortex-M3) on top of YOUR
 * lab.ld and startup.c, and checks from the inside that the C runtime environment is correct.
 *
 * QEMU's RAM is all zeros at power-on, so a missing .bss loop would go unnoticed on a first
 * boot. The test therefore starts the program TWICE:
 *
 *   entry 1  check the memory layout, .data, .bss and exception routing; then overwrite the
 *            whole of .data and .bss with garbage and restart exactly the way the core starts
 *            a program: load MSP from vector 0 and jump to vector 1.
 *   entry 2  .data must hold its initial values again, .bss must be zero again, and the
 *            .noinit variable must still hold what entry 1 left in it. Finally an interrupt
 *            nobody handles must arrive in Default_Handler.
 *
 * Which entry is running is remembered in a hardware register that no startup code touches:
 * the SysTick reload register (SysTick itself stays disabled).
 */
#include <stdint.h>
#include "semihost.h"
#include "lab.h"

/* ---- target facts (the memory map you must describe in lab.ld) ------------------------------ */
#define FLASH_BASE 0x00000000u
#define FLASH_SIZE 0x00040000u              /* 256 KiB */
#define RAM_BASE   0x20000000u
#define RAM_SIZE   0x00010000u              /* 64 KiB */

/* ---- symbols your linker script must define -------------------------------------------------
 * Declared as byte arrays on purpose. Had they been declared `extern uint32_t _sdata;`, the
 * compiler would be entitled to assume that &_sdata is a multiple of 4 and would delete the
 * alignment check below as "always true". A byte array promises nothing about alignment. */
extern uint8_t _estack[], _sidata[], _sdata[], _edata[], _sbss[], _ebss[];

/* ---- core registers (ARMv7-M; same addresses as in third_party/cmsis/core/core_cm3.h) -------- */
#define SCB_ICSR   (*(volatile uint32_t *)0xE000ED04u)   /* Interrupt Control and State */
#define SYST_RVR   (*(volatile uint32_t *)0xE000E014u)   /* SysTick reload value (24 bits) */
#define NVIC_ISER0 (*(volatile uint32_t *)0xE000E100u)   /* interrupt set-enable 0..31 */
#define NVIC_ISPR0 (*(volatile uint32_t *)0xE000E200u)   /* interrupt set-pending 0..31 */
#define ICSR_PENDSVSET (1u << 28)
#define ICSR_PENDSTSET (1u << 26)

/* ---- objects under test ---------------------------------------------------------------------
 * The 3-byte objects at both ends of each group make sure that .data and .bss do not happen to
 * end on a 4-byte boundary by luck, whichever order the toolchain emits them in. */
uint8_t         t_first[3]  = { 0xA1u, 0xA2u, 0xA3u };   /* .data */
uint32_t        t_word      = 0x600DF00Du;               /* .data */
uint8_t         t_bytes[5]  = { 1u, 2u, 3u, 4u, 5u };    /* .data, size not a multiple of 4 */
uint16_t        t_half      = 0xBEEFu;                   /* .data */
const char     *t_text      = "text lives in flash";     /* .data pointer to .rodata */
uint8_t         t_zero_first[3];                         /* .bss */
uint32_t        t_zero_word;                             /* .bss */
uint8_t         t_zero_buf[301];                         /* .bss, size not a multiple of 4 */
const uint32_t  t_const[3]  = { 11u, 22u, 33u };         /* .rodata */
extern uint8_t  t_last[3];                               /* .data, defined at the end of the file */
extern uint8_t  t_zero_last[3];                          /* .bss,  defined at the end of the file */

__attribute__((section(".noinit"))) uint32_t t_keep;     /* must survive a restart untouched */

#ifdef HOG_BYTES
uint8_t t_hog[HOG_BYTES];                                /* used by `make check-stack-guard` */
#endif

static volatile uint32_t g_seen;            /* bit n set: handler n ran with the right IPSR */
static volatile uint32_t g_expect_irq7;

/* ---- small output helpers (semihosting; no C library here) ---------------------------------- */
static void put(const char *s) { semihost_write0(s); }

static void put_hex(uint32_t v)
{
    char text[11];
    text[0] = '0';
    text[1] = 'x';
    for (int i = 0; i < 8; i++) {
        text[2 + i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 0xFu];
    }
    text[10] = '\0';
    put(text);
}

static int fail(const char *what, uint32_t value)
{
    put("FAIL: ");
    put(what);
    put(" (");
    put_hex(value);
    put(")\n");
    return 1;
}

static uint32_t read_ipsr(void)
{
    uint32_t ipsr;
    __asm__ volatile ("mrs %0, ipsr" : "=r"(ipsr));
    return ipsr & 0x1FFu;
}

static uint32_t addr(const void *p) { return (uint32_t)(uintptr_t)p; }

static int in_range(uint32_t a, uint32_t lo, uint32_t hi) { return a >= lo && a < hi; }

/* ---- handlers the test installs simply by defining them --------------------------------------
 * Your startup.c must declare these four names as weak aliases of Default_Handler and put each
 * in the right vector table slot. The linker then prefers these strong definitions. */
static void seen(uint32_t bit, uint32_t expected_ipsr)
{
    if (read_ipsr() == expected_ipsr) {
        g_seen |= bit;
    }
}
void SVC_Handler(void)      { seen(1u, 11u); }
void PendSV_Handler(void)   { seen(2u, 14u); }
void SysTick_Handler(void)  { seen(4u, 15u); }
void UART0_IRQHandler(void) { seen(8u, 16u + 5u); }      /* UART0 is IRQ 5 on this machine */

void lab_unhandled(void)
{
    uint32_t ipsr = read_ipsr();
    if (g_expect_irq7 != 0u && ipsr == 16u + 7u) {
        put("[lab] IRQ 7 arrived in Default_Handler (IPSR = 23)\nPASS\n");
        semihost_exit(0);
    } else {
        (void)fail("unexpected exception reached Default_Handler, IPSR", ipsr);
        put("      3 = HardFault: usually a wrong or missing vector table entry\n");
        semihost_exit(1);
    }
    for (;;) { }
}

/* ---- the checks ------------------------------------------------------------------------------ */
static int check_layout(void)
{
    int bad = 0;
    const uint32_t *volatile vt = (const uint32_t *)FLASH_BASE;   /* volatile: keep the compiler
                                                                     from reasoning about address 0 */
    uint32_t sdata = addr(_sdata), edata = addr(_edata);
    uint32_t sbss = addr(_sbss), ebss = addr(_ebss);
    uint32_t sidata = addr(_sidata), estack = addr(_estack);
    uint32_t ram_end = RAM_BASE + RAM_SIZE;

    if (estack != ram_end)                       { bad += fail("_estack is not the top of RAM", estack); }
    if (vt[0] != estack)                         { bad += fail("vector 0 is not _estack", vt[0]); }
    if ((vt[1] & 1u) == 0u)                      { bad += fail("vector 1 has no Thumb bit", vt[1]); }
    if (!in_range(vt[1], FLASH_BASE, FLASH_BASE + FLASH_SIZE))
                                                 { bad += fail("vector 1 is not in flash", vt[1]); }
    if (!in_range(sdata, RAM_BASE, ram_end) || edata < sdata || edata > ram_end)
                                                 { bad += fail("[_sdata,_edata) is not in RAM", sdata); }
    if (!in_range(sbss, RAM_BASE, ram_end) || ebss < sbss || ebss > ram_end)
                                                 { bad += fail("[_sbss,_ebss) is not in RAM", sbss); }
    if (((sdata | edata | sbss | ebss | sidata) & 3u) != 0u)
                                                 { bad += fail("a section boundary is not 4-byte aligned",
                                                               sdata | edata | sbss | ebss | sidata); }
    if (!in_range(sidata, FLASH_BASE, FLASH_BASE + FLASH_SIZE))
                                                 { bad += fail("_sidata is not in flash", sidata); }
    if (!in_range(addr(&t_word), sdata, edata))  { bad += fail("t_word is not inside [_sdata,_edata)", addr(&t_word)); }
    if (!in_range(addr(t_first), sdata, edata))  { bad += fail("t_first is not inside [_sdata,_edata)", addr(t_first)); }
    if (!in_range(addr(t_last), sdata, edata))   { bad += fail("t_last is not inside [_sdata,_edata)", addr(t_last)); }
    if (!in_range(addr(&t_zero_word), sbss, ebss))
                                                 { bad += fail("t_zero_word is not inside [_sbss,_ebss)", addr(&t_zero_word)); }
    if (!in_range(addr(t_zero_buf), sbss, ebss)) { bad += fail("t_zero_buf is not inside [_sbss,_ebss)", addr(t_zero_buf)); }
    if (!in_range(addr(t_zero_first), sbss, ebss) || !in_range(addr(t_zero_last), sbss, ebss))
                                                 { bad += fail("t_zero_first/t_zero_last are not inside [_sbss,_ebss)", addr(t_zero_last)); }
    if (!in_range(addr(t_const), FLASH_BASE, FLASH_BASE + FLASH_SIZE))
                                                 { bad += fail("t_const (.rodata) is not in flash", addr(t_const)); }
    if (!in_range(addr(&t_keep), RAM_BASE, ram_end))
                                                 { bad += fail("t_keep (.noinit) is not in RAM", addr(&t_keep)); }
    if (in_range(addr(&t_keep), sdata, edata) || in_range(addr(&t_keep), sbss, ebss))
                                                 { bad += fail("t_keep (.noinit) lies inside .data or .bss bounds", addr(&t_keep)); }
    return bad;
}

static int check_data(void)
{
    int bad = 0;
    if (t_word != 0x600DF00Du)                   { bad += fail(".data: t_word has the wrong value", t_word); }
    for (uint32_t i = 0; i < sizeof t_bytes; i++) {
        if (t_bytes[i] != i + 1u)                { bad += fail(".data: t_bytes has the wrong value at index", i); break; }
    }
    if (t_half != 0xBEEFu)                       { bad += fail(".data: t_half has the wrong value", t_half); }
    if (t_first[2] != 0xA3u || t_last[2] != 0xB3u)
                                                 { bad += fail(".data: t_first/t_last have the wrong value", t_last[2]); }
    if (!in_range(addr(t_text), FLASH_BASE, FLASH_BASE + FLASH_SIZE) || t_text[0] != 't')
                                                 { bad += fail(".data: t_text does not point at its string", addr(t_text)); }
    /* Stronger: every byte of .data in RAM equals the image stored at _sidata. */
    const uint8_t *image = _sidata;
    for (const uint8_t *p = _sdata; p < _edata; p++, image++) {
        if (*p != *image)                        { bad += fail(".data differs from its load image at", addr(p)); break; }
    }
    return bad;
}

static int check_bss(void)
{
    for (const uint8_t *p = _sbss; p < _ebss; p++) {
        if (*p != 0u)                            { return fail(".bss is not zero at", addr(p)); }
    }
    return 0;
}

static int check_exceptions(void)
{
    __asm__ volatile ("svc 0");
    SCB_ICSR = ICSR_PENDSVSET;
    SCB_ICSR = ICSR_PENDSTSET;
    NVIC_ISER0 = 1u << 5;
    NVIC_ISPR0 = 1u << 5;
    __asm__ volatile ("dsb\n\tisb");
    if (g_seen != 0xFu) {
        (void)fail("exception routing: bits SVC=1 PendSV=2 SysTick=4 UART0=8, seen", g_seen);
        return 1;
    }
    return 0;
}

/* Overwrite .data and .bss, then start again the way the core does after reset. Everything this
 * function needs is in registers or on the stack, because it destroys every static variable. */
__attribute__((noreturn)) static void poison_and_restart(void)
{
    const uint32_t *volatile vt = (const uint32_t *)FLASH_BASE;
    for (uint8_t *p = _sdata; p < _edata; p++) { *p = 0x5Au; }
    for (uint8_t *p = _sbss;  p < _ebss;  p++) { *p = 0xA5u; }
    uint32_t sp = vt[0];
    uint32_t pc = vt[1];
    __asm__ volatile ("msr msp, %0\n\tbx %1" : : "r"(sp), "r"(pc));
    for (;;) { }
}

int main(void)
{
    int bad = 0;

    if (SYST_RVR == 0u) {                                /* ---------------- entry 1 ---------- */
#ifdef HOG_BYTES
        t_hog[0] = 1u;                                   /* keep the array from being discarded */
#endif
        bad += check_layout();
        if (bad == 0) { bad += check_data(); }
        if (bad == 0) { bad += check_bss(); }
        if (bad == 0) { bad += check_exceptions(); }
        if (bad != 0) {
            put("[lab] entry 1 failed\n");
            semihost_exit(1);
        }
        put("[lab] entry 1: layout, .data, .bss and exception routing are correct\n");
        put("[lab] overwriting .data and .bss, restarting through the vector table\n");
        t_keep = 0x4B454550u;                            /* "KEEP" */
        SYST_RVR = 1u;
        poison_and_restart();
    }

    /* ------------------------------------------------------------ entry 2 --------------------- */
    bad += check_bss();                                  /* before any static is written */
    bad += check_data();
    if (t_keep != 0x4B454550u) { bad += fail(".noinit: t_keep did not survive the restart", t_keep); }
    if (bad != 0) {
        put("[lab] entry 2 failed\n");
        semihost_exit(1);
    }
    put("[lab] entry 2: .data restored, .bss zeroed again, .noinit preserved\n");

    g_expect_irq7 = 1u;
    NVIC_ISER0 = 1u << 7;
    NVIC_ISPR0 = 1u << 7;                                /* nobody handles IRQ 7 */
    __asm__ volatile ("dsb\n\tisb");
    (void)fail("IRQ 7 did not reach Default_Handler -> lab_unhandled()", 7u);
    semihost_exit(1);
    for (;;) { }
}

uint8_t t_last[3] = { 0xB1u, 0xB2u, 0xB3u };
uint8_t t_zero_last[3];
