/* Just the registers this demo uses. Offsets, bits and bases checked against
 * third_party/cmsis/device-stm32f4/stm32f446xx.h and third_party/cmsis/core/core_cm4.h. */
#ifndef DEMO_REGS_H
#define DEMO_REGS_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    volatile uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT, PSC, ARR,
                      RCR, CCR1, CCR2, CCR3, CCR4, BDTR, DCR, DMAR, OR;
} tim_regs_t;
_Static_assert(offsetof(tim_regs_t, ARR) == 0x2C, "ARR offset");
_Static_assert(offsetof(tim_regs_t, CCR1) == 0x34, "CCR1 offset");

#define TIM2 ((tim_regs_t *)0x40000000u)
#define TIM3 ((tim_regs_t *)0x40000400u)
#define TIM2_IRQN 28u

#define TIM_CR1_CEN        (1u << 0)
#define TIM_CR1_ARPE       (1u << 7)
#define TIM_DIER_UIE       (1u << 0)
#define TIM_SR_UIF         (1u << 0)
#define TIM_EGR_UG         (1u << 0)
#define TIM_CCMR1_OC1PE    (1u << 3)
#define TIM_CCMR1_OC1M_PWM1 (6u << 4)
#define TIM_CCER_CC1E      (1u << 0)
#define RCC_APB1ENR_TIM2EN (1u << 0)
#define RCC_APB1ENR_TIM3EN (1u << 1)

#define SYST_CSR   (*(volatile uint32_t *)0xE000E010u)
#define SYST_LOAD  (*(volatile uint32_t *)0xE000E014u)
#define SYST_VAL   (*(volatile uint32_t *)0xE000E018u)
#define SYST_CSR_ENABLE    (1u << 0)
#define SYST_CSR_TICKINT   (1u << 1)
#define SYST_CSR_CLKSOURCE (1u << 2)
#define NVIC_ISER0 (*(volatile uint32_t *)0xE000E100u)

void pwm_servo_demo(void);

#endif /* DEMO_REGS_H */
