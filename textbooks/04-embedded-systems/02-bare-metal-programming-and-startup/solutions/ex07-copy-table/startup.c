/* startup.c - SOLUTION to exercise 7: table-driven C runtime initialisation.
 * The vector table is reduced to the 16 system entries because this program enables no device
 * interrupt; see the chapter for why a product's table must cover every interrupt it can take. */
#include <stdint.h>
#include "semihost.h"

struct copy_record { const uint32_t *load; uint32_t *start; uint32_t *end; };
struct zero_record { uint32_t *start; uint32_t *end; };

/* Arrays of unknown length whose first element sits at the symbol's address. */
extern const struct copy_record __copy_table_start[], __copy_table_end[];
extern const struct zero_record __zero_table_start[], __zero_table_end[];
extern uint32_t _estack;

int  main(void);
void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void)        WEAK_DEFAULT;
void HardFault_Handler(void)  WEAK_DEFAULT;
void MemManage_Handler(void)  WEAK_DEFAULT;
void BusFault_Handler(void)   WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void)        WEAK_DEFAULT;
void DebugMon_Handler(void)   WEAK_DEFAULT;
void PendSV_Handler(void)     WEAK_DEFAULT;
void SysTick_Handler(void)    WEAK_DEFAULT;

typedef void (*vector_t)(void);

__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[16] = {
    (vector_t)(uintptr_t)&_estack, Reset_Handler, NMI_Handler, HardFault_Handler,
    MemManage_Handler, BusFault_Handler, UsageFault_Handler, 0,
    0, 0, 0, SVC_Handler,
    DebugMon_Handler, 0, PendSV_Handler, SysTick_Handler,
};

void Reset_Handler(void)
{
    for (const struct copy_record *r = __copy_table_start; r < __copy_table_end; r++) {
        const uint32_t *src = r->load;
        for (uint32_t *dst = r->start; dst < r->end; ) {
            *dst++ = *src++;
        }
    }
    for (const struct zero_record *r = __zero_table_start; r < __zero_table_end; r++) {
        for (uint32_t *dst = r->start; dst < r->end; ) {
            *dst++ = 0u;
        }
    }
    semihost_exit(main());
    for (;;) { }
}

void Default_Handler(void)
{
    semihost_write0("\n[startup] unexpected exception -> Default_Handler\n");
    semihost_exit(70);
    for (;;) { }
}
