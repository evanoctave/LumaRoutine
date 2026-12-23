/* Interfaces of the implementation exercises of chapter 4.01 (exercises 6, 7 and 11). */
#ifndef TB401_EX_SOLUTIONS_H
#define TB401_EX_SOLUTIONS_H

#include <stdbool.h>
#include <stdint.h>

/** Exercise 6: name of the most specific reset cause recorded in an RCC->CSR value. */
const char *reset_cause(uint32_t csr);

/** Exercise 7: bit-band alias address of bit @p bit of the byte/word at @p addr, 0 if none. */
uint32_t bitband_alias(uint32_t addr, unsigned bit);

/** Exercise 11: a main-PLL configuration (divider VALUES, not register field encodings). */
typedef struct {
    uint32_t pllm;
    uint32_t plln;
    uint32_t pllp;      /**< 2, 4, 6 or 8 */
    uint32_t pllq;
    uint32_t vco_hz;    /**< resulting VCO output frequency */
} pll_cfg_t;

/**
 * Exercise 11: find PLL dividers that turn @p src_hz into exactly @p sysclk_hz.
 * @param need_48mhz  also require VCO / PLLQ == 48 MHz exactly
 * @return true and fill @p out if a legal configuration exists; false otherwise.
 */
bool pll_solve(uint32_t src_hz, uint32_t sysclk_hz, bool need_48mhz, pll_cfg_t *out);

#endif /* TB401_EX_SOLUTIONS_H */
