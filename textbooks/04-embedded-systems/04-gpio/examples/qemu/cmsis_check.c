/* Compile-time proof that examples/gpio_regs.h agrees with the vendor's CMSIS device header.
 * This file produces no code: every line is a _Static_assert. If ST's header and ours ever
 * disagree about an offset, an address or a bit position, the firmware does not build.
 * (Built only by the cross-compiler: the CMSIS core header contains Arm inline assembly.)
 */
#include <stddef.h>

#include "stm32f446xx.h"   /* third_party/cmsis/device-stm32f4 */

#include "gpio_regs.h"

/* register block layout */
_Static_assert(sizeof(gpio_regs_t) == sizeof(GPIO_TypeDef), "block size");
_Static_assert(offsetof(gpio_regs_t, MODER)   == offsetof(GPIO_TypeDef, MODER),   "MODER");
_Static_assert(offsetof(gpio_regs_t, OTYPER)  == offsetof(GPIO_TypeDef, OTYPER),  "OTYPER");
_Static_assert(offsetof(gpio_regs_t, OSPEEDR) == offsetof(GPIO_TypeDef, OSPEEDR), "OSPEEDR");
_Static_assert(offsetof(gpio_regs_t, PUPDR)   == offsetof(GPIO_TypeDef, PUPDR),   "PUPDR");
_Static_assert(offsetof(gpio_regs_t, IDR)     == offsetof(GPIO_TypeDef, IDR),     "IDR");
_Static_assert(offsetof(gpio_regs_t, ODR)     == offsetof(GPIO_TypeDef, ODR),     "ODR");
_Static_assert(offsetof(gpio_regs_t, BSRR)    == offsetof(GPIO_TypeDef, BSRR),    "BSRR");
_Static_assert(offsetof(gpio_regs_t, LCKR)    == offsetof(GPIO_TypeDef, LCKR),    "LCKR");
_Static_assert(offsetof(gpio_regs_t, AFR)     == offsetof(GPIO_TypeDef, AFR),     "AFR");

/* addresses */
_Static_assert(GPIOA_BASE_ADDR == GPIOA_BASE, "GPIOA base");
_Static_assert(GPIOB_BASE_ADDR == GPIOB_BASE, "GPIOB base");
_Static_assert(GPIOC_BASE_ADDR == GPIOC_BASE, "GPIOC base");
_Static_assert(GPIOA_BASE_ADDR + 7u * GPIO_PORT_STRIDE == GPIOH_BASE, "port stride");
_Static_assert(RCC_AHB1ENR_ADDR == RCC_BASE + offsetof(RCC_TypeDef, AHB1ENR), "RCC_AHB1ENR address");

/* clock enable bits */
_Static_assert(RCC_AHB1ENR_GPIOEN(0u) == RCC_AHB1ENR_GPIOAEN, "GPIOAEN");
_Static_assert(RCC_AHB1ENR_GPIOEN(2u) == RCC_AHB1ENR_GPIOCEN, "GPIOCEN");
_Static_assert(RCC_AHB1ENR_GPIOEN(7u) == RCC_AHB1ENR_GPIOHEN, "GPIOHEN");

/* field positions and encodings used in the chapter (pin 5 and pin 13 as samples) */
_Static_assert(2u * 5u == GPIO_MODER_MODER5_Pos, "MODER: 2 bits per pin");
_Static_assert((GPIO_MODER_OUTPUT << (2u * 5u)) == GPIO_MODER_MODER5_0, "MODER 01 = output");
_Static_assert((GPIO_MODER_ALTERNATE << (2u * 5u)) == GPIO_MODER_MODER5_1, "MODER 10 = alternate");
_Static_assert((GPIO_MODER_ANALOG << (2u * 13u)) == GPIO_MODER_MODER13, "MODER 11 = analog");
_Static_assert((1u << 5) == GPIO_OTYPER_OT5, "OTYPER: 1 bit per pin");
_Static_assert((0x3u << (2u * 5u)) == GPIO_OSPEEDR_OSPEED5, "OSPEEDR: 2 bits per pin");
_Static_assert((GPIO_PUPDR_UP << (2u * 5u)) == GPIO_PUPDR_PUPD5_0, "PUPDR 01 = pull-up");
_Static_assert((GPIO_PUPDR_DOWN << (2u * 13u)) == GPIO_PUPDR_PUPD13_1, "PUPDR 10 = pull-down");
_Static_assert((1u << 13) == GPIO_IDR_ID13, "IDR: 1 bit per pin");
_Static_assert((1u << 5) == GPIO_ODR_OD5, "ODR: 1 bit per pin");
_Static_assert(GPIO_BSRR_SET(5u) == GPIO_BSRR_BS5, "BSRR set half");
_Static_assert(GPIO_BSRR_RESET(5u) == GPIO_BSRR_BR5, "BSRR reset half");
_Static_assert(GPIO_BSRR_RESET(13u) == GPIO_BSRR_BR13, "BSRR reset half, pin 13");
_Static_assert(GPIO_LCKR_KEY == GPIO_LCKR_LCKK, "LCKR key bit");
_Static_assert((0xFu << (4u * 5u)) == GPIO_AFRL_AFSEL5, "AFRL: 4 bits per pin");
_Static_assert((0xFu << (4u * (13u & 7u))) == GPIO_AFRH_AFSEL13, "AFRH: pin 13 uses field 5");

/* ISO C forbids an empty translation unit. */
typedef int cmsis_check_translation_unit_is_not_empty;
