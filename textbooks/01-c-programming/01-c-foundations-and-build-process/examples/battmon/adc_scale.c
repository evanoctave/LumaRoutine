/* examples/battmon/adc_scale.c - definitions for adc_scale.h */
#include "adc_scale.h"

#define BATT_EMPTY_MV 3300u
#define BATT_FULL_MV  4200u

/* The one definition of the counter. No initializer + static storage duration means it starts
 * at zero, so the linker can place it in .bss (nm shows it as 'B'). */
uint32_t adc_conversions;

/* 'static' gives this function internal linkage: no other translation unit can call it, and
 * another file may define its own div_round without a clash (nm shows it as lowercase 't'). */
static uint32_t div_round(uint32_t num, uint32_t den)
{
    return (num + den / 2u) / den; /* adding half the divisor turns truncation into rounding */
}

uint32_t adc_counts_to_mv(uint16_t counts, uint32_t vref_mv)
{
    if (counts > ADC_FULL_SCALE) {
        counts = ADC_FULL_SCALE;
    }
    adc_conversions++;

    /* 4095 * 3300 = 13 513 500 does not fit in 16 bits, so the product must be computed in
     * 32 bits. vref_mv is already uint32_t, which would widen counts anyway; the cast states
     * the intent and keeps this line correct if vref_mv is ever narrowed to uint16_t. */
    return div_round((uint32_t)counts * vref_mv, ADC_FULL_SCALE);
}

uint8_t battery_percent(uint32_t cell_mv)
{
    if (cell_mv <= BATT_EMPTY_MV) {
        return 0u;
    }
    if (cell_mv >= BATT_FULL_MV) {
        return 100u;
    }
    /* At most 899 * 100 = 89 900, so no overflow; the result is below 100 and fits uint8_t. */
    return (uint8_t)((cell_mv - BATT_EMPTY_MV) * 100u / (BATT_FULL_MV - BATT_EMPTY_MV));
}
