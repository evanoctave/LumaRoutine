/**
 * @file mock_mmio.h
 * @brief Test-side controls of the register MODEL behind mmio_read32()/mmio_write32().
 *
 * The model covers RCC_AHB1ENR and the GPIO ports A..H of an STM32F446 at their real addresses.
 * It is a model written from RM0390, not silicon. What it models:
 *   - reset values (GPIOA and GPIOB have non-zero MODER/OSPEEDR/PUPDR at reset);
 *   - clock gating: while a port's enable bit in RCC_AHB1ENR is 0, writes to the port are
 *     discarded and reads return 0;
 *   - BSRR (set wins over reset, reads as 0), read-only IDR, ODR;
 *   - the level on each pad from mode, output type, latch, pull resistors and an external driver.
 * It also RECORDS what the code under test did, so tests can check order, not only end state.
 *
 * DO NOT EDIT (lab rule). Read it: it is the specification the tests enforce.
 */
#ifndef LAB_MOCK_MMIO_H
#define LAB_MOCK_MMIO_H

#include <stdint.h>

/** Power-on reset: registers at reset values, all clocks off, pads released, records cleared. */
void mock_reset(void);

/* ---- back door: look at or change state without going through the bus ------------------- */
uint32_t mock_ahb1enr(void);
void     mock_set_ahb1enr(uint32_t value);
/** Register of port 'A'..'H' at byte offset 0x00..0x24, regardless of clock gating. */
uint32_t mock_reg(char port, unsigned offset);
void     mock_set_reg(char port, unsigned offset, uint32_t value);

/* ---- the outside world ------------------------------------------------------------------- */
void mock_drive(char port, unsigned pin, int level);   /**< external circuit drives the pad hard */
void mock_release(char port, unsigned pin);            /**< external circuit lets go */
int  mock_pad(char port, unsigned pin);                /**< level on the pad now (0 or 1) */

/* ---- records ------------------------------------------------------------------------------ */
unsigned mock_write_count(void);            /**< every mmio_write32() call since mock_reset() */
unsigned mock_bad_address_count(void);      /**< accesses to addresses the model does not know */
unsigned mock_unclocked_access_count(void); /**< reads/writes of a port whose clock was off */
unsigned mock_odr_write_count(void);        /**< writes to any GPIOx_ODR */
unsigned mock_readonly_write_count(void);   /**< writes to any GPIOx_IDR */
unsigned mock_bsrr_write_count(void);       /**< writes to any GPIOx_BSRR */
/** Pins of `port` that the MCU has actively driven low / high at ANY moment since mock_reset(). */
uint16_t mock_ever_driven_low(char port);
uint16_t mock_ever_driven_high(char port);
/** AF number that was selected at the moment the pin entered alternate mode; -1 if it never did. */
int      mock_af_when_entering_alternate(char port, unsigned pin);

#endif /* LAB_MOCK_MMIO_H */
