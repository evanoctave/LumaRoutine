/**
 * @file facts.h
 * @brief Lab 4.01, Part A - fourteen facts about the STM32F446RE and the NUCLEO-F446RE.
 *
 * REFERENCE SOLUTION - each value with the header definition it comes from. Try the lab first.
 *
 * Every value below was checked against third_party/cmsis/device-stm32f4/stm32f446xx.h or
 * third_party/cmsis/core/core_cm4.h. The board facts they rest on (LD2 on PA5, B1 on PC13,
 * virtual COM port on USART2) are from UM1724 and are not physically validated.
 */
#ifndef TB401_LAB_FACTS_H
#define TB401_LAB_FACTS_H

#define LAB_TODO 0xDEADBEEFu

/* F01: base address of USART2, the USART wired to the ST-LINK virtual COM port. */
#define FACT_USART2_BASE            0x40004400u   /* USART2_BASE = APB1PERIPH_BASE + 0x4400 */

/* F02: absolute address of the RCC register that holds USART2's clock-enable bit. */
#define FACT_USART2_ENR_ADDR        0x40023840u   /* RCC_BASE (0x40023800) + offset of APB1ENR (0x40) */

/* F03: bit NUMBER (0..31) of USART2's clock-enable bit in that register. */
#define FACT_USART2_EN_BIT          17u   /* RCC_APB1ENR_USART2EN_Pos */

/* F04: absolute address of the output data register of the GPIO port that drives LED LD2 (PA5). */
#define FACT_LD2_ODR_ADDR           0x40020014u   /* GPIOA_BASE (0x40020000) + offset of ODR (0x14) */

/* F05: absolute address of the input data register of the port the user button B1 (PC13) is on. */
#define FACT_B1_IDR_ADDR            0x40020810u   /* GPIOC_BASE (0x40020800) + offset of IDR (0x10) */

/* F06: bit NUMBER of the clock-enable bit for that button's GPIO port (in RCC->AHB1ENR). */
#define FACT_B1_PORT_EN_BIT         2u   /* RCC_AHB1ENR_GPIOCEN_Pos */

/* F07: interrupt number (the IRQn_Type value) of the EXTI interrupt that serves pin 13. */
#define FACT_B1_EXTI_IRQN           40u   /* EXTI15_10_IRQn: lines 10..15 share one interrupt */

/* F08: absolute address, in main flash, of the vector-table entry for the USART2 interrupt.
 *      (The table starts at the first word of flash; 16 system entries come first.) */
#define FACT_USART2_VECTOR_ADDR     0x080000D8u   /* FLASH_BASE + 4 * (16 + USART2_IRQn) = 0x08000000 + 4 * 54 */

/* F09: value the linker must place in the first word of flash so that a full-descending
 *      stack starts at the very top of the 128 KiB of contiguous SRAM. */
#define FACT_INITIAL_SP             0x20020000u   /* SRAM1_BASE + 112 KiB + 16 KiB: one past the last byte of SRAM2 */

/* F10: address of the LAST byte of main flash on the STM32F446RE. */
#define FACT_FLASH_LAST_BYTE        0x0807FFFFu   /* FLASH_END */

/* F11: absolute address of the SCB CPUID register. */
#define FACT_CPUID_ADDR             0xE000ED00u   /* SCB_BASE (SCS_BASE + 0x0D00) + offset of CPUID (0) */

/* F12: number of interrupt priority bits the STM32F446's NVIC implements. */
#define FACT_NVIC_PRIO_BITS         4u   /* __NVIC_PRIO_BITS */

/* F13: the bus SPI1 is on, encoded 1 = APB1, 2 = APB2, 3 = AHB1, 4 = AHB2. */
#define FACT_SPI1_BUS               2u   /* SPI1_BASE = APB2PERIPH_BASE + 0x3000 */

/* F14: the highest interrupt number (IRQn_Type value) the STM32F446 defines. */
#define FACT_HIGHEST_IRQN           96u   /* FMPI2C1_ER_IRQn, the last entry of IRQn_Type */

#endif /* TB401_LAB_FACTS_H */
