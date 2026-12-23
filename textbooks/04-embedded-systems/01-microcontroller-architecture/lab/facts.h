/**
 * @file facts.h
 * @brief Lab 4.01, Part A - fourteen facts about the STM32F446RE and the NUCLEO-F446RE.
 *
 * Replace every LAB_TODO with the value you looked up. Sources, in the order you should try
 * them: third_party/cmsis/device-stm32f4/stm32f446xx.h, third_party/cmsis/core/core_cm4.h,
 * then RM0390 / DS10693 / UM1724 if you have the PDFs. Compute nothing in your head that the
 * header can tell you; write the hexadecimal value the way the header derives it.
 *
 * `make test` checks each value against a stored digest, so the test file does not give the
 * answers away. A wrong value tells you WHICH fact is wrong, not what the right one is.
 */
#ifndef TB401_LAB_FACTS_H
#define TB401_LAB_FACTS_H

#define LAB_TODO 0xDEADBEEFu

/* F01: base address of USART2, the USART wired to the ST-LINK virtual COM port. */
#define FACT_USART2_BASE            LAB_TODO

/* F02: absolute address of the RCC register that holds USART2's clock-enable bit. */
#define FACT_USART2_ENR_ADDR        LAB_TODO

/* F03: bit NUMBER (0..31) of USART2's clock-enable bit in that register. */
#define FACT_USART2_EN_BIT          LAB_TODO

/* F04: absolute address of the output data register of the GPIO port that drives LED LD2 (PA5). */
#define FACT_LD2_ODR_ADDR           LAB_TODO

/* F05: absolute address of the input data register of the port the user button B1 (PC13) is on. */
#define FACT_B1_IDR_ADDR            LAB_TODO

/* F06: bit NUMBER of the clock-enable bit for that button's GPIO port (in RCC->AHB1ENR). */
#define FACT_B1_PORT_EN_BIT         LAB_TODO

/* F07: interrupt number (the IRQn_Type value) of the EXTI interrupt that serves pin 13. */
#define FACT_B1_EXTI_IRQN           LAB_TODO

/* F08: absolute address, in main flash, of the vector-table entry for the USART2 interrupt.
 *      (The table starts at the first word of flash; 16 system entries come first.) */
#define FACT_USART2_VECTOR_ADDR     LAB_TODO

/* F09: value the linker must place in the first word of flash so that a full-descending
 *      stack starts at the very top of the 128 KiB of contiguous SRAM. */
#define FACT_INITIAL_SP             LAB_TODO

/* F10: address of the LAST byte of main flash on the STM32F446RE. */
#define FACT_FLASH_LAST_BYTE        LAB_TODO

/* F11: absolute address of the SCB CPUID register. */
#define FACT_CPUID_ADDR             LAB_TODO

/* F12: number of interrupt priority bits the STM32F446's NVIC implements. */
#define FACT_NVIC_PRIO_BITS         LAB_TODO

/* F13: the bus SPI1 is on, encoded 1 = APB1, 2 = APB2, 3 = AHB1, 4 = AHB2. */
#define FACT_SPI1_BUS               LAB_TODO

/* F14: the highest interrupt number (IRQn_Type value) the STM32F446 defines. */
#define FACT_HIGHEST_IRQN           LAB_TODO

#endif /* TB401_LAB_FACTS_H */
