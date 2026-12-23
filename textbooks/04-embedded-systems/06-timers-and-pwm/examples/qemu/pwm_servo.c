/* 50 Hz servo PWM on TIM3 channel 1, pin PA6 (alternate function 2).
 *
 * Numbers assume the NUCLEO-F446RE reset clock (16 MHz timer clock). Under QEMU the registers
 * can be written and read back, but there is no pin and no waveform to observe.
 */
#include "regs.h"
#include "uart_console.h"

#define SERVO_PSC 15u                 /* 16 MHz / 16 = 1 MHz: CCR is in microseconds */
#define SERVO_ARR 19999u              /* 20000 us = 50 Hz                            */

static void servo_init(uint32_t pulse_us)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC_APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC_APB1ENR;

    GPIOA_MODER = (GPIOA_MODER & ~(3u << 12)) | (2u << 12);     /* PA6 alternate function */
    GPIOA_AFRL  = (GPIOA_AFRL & ~(0xFu << 24)) | (2u << 24);    /* AF2 = TIM3_CH1         */

    TIM3->PSC   = SERVO_PSC;
    TIM3->ARR   = SERVO_ARR;
    TIM3->CCR1  = pulse_us;
    TIM3->CCMR1 = TIM_CCMR1_OC1M_PWM1 | TIM_CCMR1_OC1PE;        /* PWM mode 1, preload    */
    TIM3->CCER  = TIM_CCER_CC1E;                                /* drive the pin          */
    TIM3->EGR   = TIM_EGR_UG;                                   /* load all shadows       */
    TIM3->CR1   = TIM_CR1_ARPE | TIM_CR1_CEN;
}

static void show(const char *name, uint32_t v)
{
    console_puts(name);
    console_put_u32(v);
}

void pwm_servo_demo(void)
{
    servo_init(1500u);
    show("servo registers: PSC=", TIM3->PSC);
    show(" ARR=", TIM3->ARR);
    show(" CCR1=", TIM3->CCR1);
    console_puts(" CCMR1=");
    console_put_hex32(TIM3->CCMR1);
    console_puts(" (waveform not observable in QEMU)\n");
}
