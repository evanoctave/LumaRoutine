/* STM32F446: ADC1 channel 0 (PA0), one conversion per TIM2 update, at 1 kHz.
 * COMPILE-CHECKED ONLY (make stm32). Never run: QEMU does not model the RCC or
 * a useful analog input, and no board was used.
 * Assumes the reset clock tree: HSI 16 MHz, APB1 and APB2 prescalers = 1. */
#include "stm32f446xx.h"

volatile uint16_t adc_latest;
volatile uint32_t adc_overruns;

void adc1_start_1khz(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    (void)RCC->APB1ENR; /* let the enables take effect before first access */

    GPIOA->MODER |= GPIO_MODER_MODER0;    /* 11 = analog */
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPD0;    /* no pull resistor on the input */

    ADC123_COMMON->CCR &= ~ADC_CCR_ADCPRE; /* PCLK2/2 = 8 MHz */
    ADC1->CR1 = ADC_CR1_EOCIE | ADC_CR1_OVRIE; /* RES = 00: 12 bits */
    ADC1->SMPR2 = 2u << ADC_SMPR2_SMP0_Pos;    /* 010: 28 cycles */
    ADC1->SQR1 = 0u;                           /* L = 0: one conversion */
    ADC1->SQR3 = 0u << ADC_SQR3_SQ1_Pos;       /* first slot: channel 0 */
    ADC1->CR2 = (1u << ADC_CR2_EXTEN_Pos)      /* rising edge of trigger */
              | (6u << ADC_CR2_EXTSEL_Pos)     /* 0110: TIM2_TRGO */
              | ADC_CR2_EOCS;                  /* EOC per conversion */
    ADC1->CR2 |= ADC_CR2_ADON;
    for (volatile unsigned i = 0; i < 100u; i++) {
        /* crude wait for the converter's power-up (stabilisation) time */
    }
    NVIC_EnableIRQ(ADC_IRQn);

    TIM2->PSC = 16u - 1u;                  /* 1 MHz count rate */
    TIM2->ARR = 1000u - 1u;                /* update every 1 ms */
    TIM2->CR2 = 2u << TIM_CR2_MMS_Pos;     /* 010: update event is TRGO */
    TIM2->EGR = TIM_EGR_UG;                /* load PSC now */
    TIM2->CR1 = TIM_CR1_CEN;
}

void ADC_IRQHandler(void)
{
    uint32_t sr = ADC1->SR;

    if (sr & ADC_SR_OVR) {
        ADC1->SR = ~ADC_SR_OVR; /* rc_w0: writing 1 leaves other flags alone */
        adc_overruns++;
    }
    if (sr & ADC_SR_EOC) {
        adc_latest = (uint16_t)ADC1->DR; /* reading DR clears EOC */
    }
}
