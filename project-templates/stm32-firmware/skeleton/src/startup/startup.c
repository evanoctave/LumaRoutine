/* Reset path and vector table for the STM32F446.
 * The interrupt names below are those of IRQn_Type in stm32f446xx.h; the table is indexed with
 * the enum values, so a misspelt name does not compile. Define <NAME>_IRQHandler anywhere to
 * replace the weak default. */
#include <stdint.h>

#include "stm32f4xx.h"
#ifdef QEMU_SMOKE
#include "semihost.h"
#endif

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK_DEFAULT;
void HardFault_Handler(void) WEAK_DEFAULT;
void MemManage_Handler(void) WEAK_DEFAULT;
void BusFault_Handler(void) WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void) WEAK_DEFAULT;
void DebugMon_Handler(void) WEAK_DEFAULT;
void PendSV_Handler(void) WEAK_DEFAULT;
void SysTick_Handler(void) WEAK_DEFAULT;

/* clang-format off */
#define IRQ_LIST(X) \
    X(WWDG) X(PVD) X(TAMP_STAMP) X(RTC_WKUP) X(FLASH) X(RCC) X(EXTI0) X(EXTI1) X(EXTI2) X(EXTI3) \
    X(EXTI4) X(DMA1_Stream0) X(DMA1_Stream1) X(DMA1_Stream2) X(DMA1_Stream3) X(DMA1_Stream4) \
    X(DMA1_Stream5) X(DMA1_Stream6) X(ADC) X(CAN1_TX) X(CAN1_RX0) X(CAN1_RX1) X(CAN1_SCE) \
    X(EXTI9_5) X(TIM1_BRK_TIM9) X(TIM1_UP_TIM10) X(TIM1_TRG_COM_TIM11) X(TIM1_CC) X(TIM2) \
    X(TIM3) X(TIM4) X(I2C1_EV) X(I2C1_ER) X(I2C2_EV) X(I2C2_ER) X(SPI1) X(SPI2) X(USART1) \
    X(USART2) X(USART3) X(EXTI15_10) X(RTC_Alarm) X(OTG_FS_WKUP) X(TIM8_BRK_TIM12) \
    X(TIM8_UP_TIM13) X(TIM8_TRG_COM_TIM14) X(TIM8_CC) X(DMA1_Stream7) X(FMC) X(SDIO) X(TIM5) \
    X(SPI3) X(UART4) X(UART5) X(TIM6_DAC) X(TIM7) X(DMA2_Stream0) X(DMA2_Stream1) \
    X(DMA2_Stream2) X(DMA2_Stream3) X(DMA2_Stream4) X(CAN2_TX) X(CAN2_RX0) X(CAN2_RX1) \
    X(CAN2_SCE) X(OTG_FS) X(DMA2_Stream5) X(DMA2_Stream6) X(DMA2_Stream7) X(USART6) X(I2C3_EV) \
    X(I2C3_ER) X(OTG_HS_EP1_OUT) X(OTG_HS_EP1_IN) X(OTG_HS_WKUP) X(OTG_HS) X(DCMI) X(FPU) \
    X(SPI4) X(SAI1) X(SAI2) X(QUADSPI) X(CEC) X(SPDIF_RX) X(FMPI2C1_EV) X(FMPI2C1_ER)
/* clang-format on */

#define DECLARE_HANDLER(name) void name##_IRQHandler(void) WEAK_DEFAULT;
IRQ_LIST(DECLARE_HANDLER)

typedef void (*vector_t)(void);

#define VECTOR_ENTRY(name) [16 + (int)name##_IRQn] = name##_IRQHandler,
#define VECTOR_COUNT (16 + 97)

/* Unlisted slots are reserved by the architecture or by the device and stay zero. */
extern const vector_t g_vectors[VECTOR_COUNT];
__attribute__((section(".isr_vector"), used)) const vector_t g_vectors[VECTOR_COUNT] = {
    [0] = (vector_t)(uintptr_t)&_estack, /* initial stack pointer, not a function */
    [1] = Reset_Handler,
    [2] = NMI_Handler,
    [3] = HardFault_Handler,
    [4] = MemManage_Handler,
    [5] = BusFault_Handler,
    [6] = UsageFault_Handler,
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    IRQ_LIST(VECTOR_ENTRY)};

void Reset_Handler(void) {
    const uint32_t *src = &_sidata;
    // cppcheck-suppress comparePointers
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    // cppcheck-suppress comparePointers
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0u;
    }
    (void)main();
    for (;;) {
    }
}

/* Stops here on an unhandled exception; with a debugger, halt and read IPSR (in xPSR). */
void Default_Handler(void) {
#ifdef QEMU_SMOKE
    semihost_write0("unhandled exception\n");
    semihost_exit(70);
#endif
    for (;;) {
    }
}
