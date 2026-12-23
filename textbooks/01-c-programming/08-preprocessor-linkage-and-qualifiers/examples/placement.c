/* Where do objects land? `make placement` cross-compiles and lists sections. */
#include <stdint.h>

const uint16_t sine_const[4] = {0, 707, 1000, 707};
uint16_t sine_mutable[4] = {0, 707, 1000, 707};
uint16_t scratch[4];
const char *names_ptr_to_const[2] = {"adc", "uart"};       /* array is writable */
const char *const names_const_ptr[2] = {"adc", "uart"};    /* array is not      */
