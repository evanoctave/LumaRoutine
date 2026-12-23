/* Worked example: temperature -> divider -> ADC model -> integer firmware path.
 * The sensor side uses floating point because it stands in for physics. */
#include "adc_model.h"
#include "convert.h"
#include "thermistor.h"

#include <math.h>
#include <stdio.h>

#define R_FIXED 10000.0
#define R25 10000.0
#define BETA 3950.0

static double ntc_ohms(double celsius)
{
    return R25 * exp(BETA * (1.0 / (celsius + 273.15) - 1.0 / 298.15));
}

int main(void)
{
    int32_t lut[NTC_LUT_LEN];
    ntc_lut_build(lut, R_FIXED, R25, BETA);

    printf("End to end: 12-bit ADC, 1.5 LSB noise, 16x oversampling\n");
    printf("  true C  VDDA  code14   LUT [mC]  error [mC]  "
           "if VDDA assumed 3.3 V [C]\n");
    const double temps[] = {-10.0, 25.0, 60.0, 95.0};
    const double vdda[] = {3.30, 3.15};
    for (int t = 0; t < 4; t++) {
        for (int s = 0; s < 2; s++) {
            adc_model adc;
            adc_model_init(&adc, 12, vdda[s], 5);
            adc.noise_rms_lsb = 1.5;
            double r = ntc_ohms(temps[t]);
            double volts = vdda[s] * r / (r + R_FIXED);

            uint16_t block[16];
            for (int i = 0; i < 16; i++) {
                block[i] = (uint16_t)adc_convert(&adc, volts);
            }
            uint32_t code = oversample_decimate(block, 2); /* 14 bits */
            int32_t mc = ntc_lut_mc(lut, code, 14);

            /* The wrong way: absolute volts with an assumed supply. */
            double v_meas = code * vdda[s] / 16384.0;
            double r_bad = R_FIXED * v_meas / (3.3 - v_meas);
            printf("  %6.1f  %4.2f  %6u  %9ld  %10.0f  %25.2f\n", temps[t],
                   vdda[s], (unsigned)code, (long)mc,
                   mc - temps[t] * 1000.0, ntc_beta_c(r_bad, R25, BETA));
        }
    }

    /* Table error alone, over the range a product might specify. */
    double worst = 0.0, at = 0.0;
    for (uint32_t code = 1; code < 16384u; code++) {
        double exact = ntc_beta_c(ntc_resistance(code, 14, R_FIXED), R25, BETA);
        if (exact < -20.0 || exact > 100.0) {
            continue;
        }
        double e = fabs(ntc_lut_mc(lut, code, 14) / 1000.0 - exact);
        if (e > worst) {
            worst = e;
            at = exact;
        }
    }
    printf("\nWorst table error, -20..100 C: %.3f C (at %.1f C)\n", worst, at);

    printf("\nSensitivity at 14 bits (codes per degree)\n");
    for (double c = -20.0; c <= 100.0; c += 30.0) {
        double r0 = ntc_ohms(c), r1 = ntc_ohms(c + 1.0);
        double d = 16384.0 * (r0 / (r0 + R_FIXED) - r1 / (r1 + R_FIXED));
        printf("  %6.1f C  R = %7.0f ohm  %6.1f\n", c, r0, d);
    }

    /* Example Steinhart-Hart coefficients for a nominal 10 k part; real ones
     * come from the data for the part you buy. */
    printf("\nSteinhart-Hart example: 10000 ohm -> %.2f C, 1000 ohm -> %.2f C\n",
           ntc_steinhart_c(10000.0, 1.129241e-3, 2.341077e-4, 8.775468e-8),
           ntc_steinhart_c(1000.0, 1.129241e-3, 2.341077e-4, 8.775468e-8));
    return 0;
}
