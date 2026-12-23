/** @file sim_sensor.h
 *  Host simulation of a current-sense amplifier read by a 12-bit ADC.
 *  Output = VDDA/2 + current * 0.25 V/A, plus the errors listed below.
 */
#ifndef SIM_SENSOR_H
#define SIM_SENSOR_H

#include <stdint.h>

typedef struct {
    double vdda;        /**< supply and ADC reference, volts */
    double current_a;   /**< true current */
    double offset_v;    /**< amplifier output offset */
    double gain;        /**< amplifier gain factor, 1.0 = nominal */
    double noise_lsb;   /**< rms noise at the ADC */
    unsigned spike_every; /**< corrupt every n-th sample; 0 = never */
    unsigned count;
    uint64_t rng;
} sim_sensor;

void sim_init(sim_sensor *s, uint64_t seed);
/** Fill @p out with @p n consecutive sensor conversions. */
void sim_block(sim_sensor *s, uint16_t *out, unsigned n);
/** One conversion of the 1.21 V internal reference. */
uint16_t sim_vrefint(sim_sensor *s);
/** The value recorded "at the factory" with a 3.3 V supply. */
uint16_t sim_vrefint_cal(void);

#endif
