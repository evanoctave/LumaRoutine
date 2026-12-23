/* Solution to exercise 6: decode RCC->CSR into the cause of the last reset.
 *
 * Bit positions are RCC_CSR_*_Pos in third_party/cmsis/device-stm32f4/stm32f446xx.h.
 * Host-testable: the function takes the register VALUE, it does not read the register.
 */
#include "ex_solutions.h"

#define CSR_BORRSTF  (1u << 25)
#define CSR_PINRSTF  (1u << 26)
#define CSR_PORRSTF  (1u << 27)
#define CSR_SFTRSTF  (1u << 28)
#define CSR_IWDGRSTF (1u << 29)
#define CSR_WWDGRSTF (1u << 30)
#define CSR_LPWRRSTF (1u << 31)

const char *reset_cause(uint32_t csr)
{
    /* Most specific first. Every internal reset source also pulls the NRST line low, so
     * PINRSTF accompanies all of them and must be tested LAST; a power-on reset sets
     * BORRSTF as well, so PORRSTF must be tested before BORRSTF. */
    if ((csr & CSR_LPWRRSTF) != 0u) { return "low-power"; }
    if ((csr & CSR_WWDGRSTF) != 0u) { return "window-watchdog"; }
    if ((csr & CSR_IWDGRSTF) != 0u) { return "independent-watchdog"; }
    if ((csr & CSR_SFTRSTF) != 0u)  { return "software"; }
    if ((csr & CSR_PORRSTF) != 0u)  { return "power-on"; }
    if ((csr & CSR_BORRSTF) != 0u)  { return "brown-out"; }
    if ((csr & CSR_PINRSTF) != 0u)  { return "pin"; }
    return "unknown";
}
