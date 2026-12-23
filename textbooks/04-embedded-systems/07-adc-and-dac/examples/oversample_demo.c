/* Measure effective bits gained by oversampling and decimation. */
#include "adc_model.h"
#include "convert.h"

#include <math.h>
#include <stdio.h>

#define TRIALS 4000
#define MAX_EXTRA 4u

/* RMS error over many random DC inputs, expressed as effective bits. */
static double measure(unsigned extra, double noise, double bow)
{
    static uint16_t block[1u << (2u * MAX_EXTRA)];
    adc_model adc;
    adc_model_init(&adc, 12, 3.3, 1234);
    adc.noise_rms_lsb = noise;
    adc.bow_lsb = bow;
    uint64_t rng = 99;
    double sum2 = 0.0;

    for (int t = 0; t < TRIALS; t++) {
        double v = 3.3 * (0.05 + 0.9 * adc_uniform(&rng));
        for (unsigned i = 0; i < 1u << (2u * extra); i++) {
            block[i] = (uint16_t)adc_convert(&adc, v);
        }
        double got = oversample_decimate(block, extra)
                     * adc_lsb(&adc) / (double)(1u << extra);
        sum2 += (got - v) * (got - v);
    }
    double rms = sqrt(sum2 / TRIALS);
    /* An ideal B-bit quantiser has rms error FS / (2^B * sqrt(12)). */
    return log2(3.3 / (rms * sqrt(12.0)));
}

int main(void)
{
    printf("Effective bits of a 12-bit converter after oversampling\n");
    printf("  samples  bits out  no noise  1 LSB noise  noise + 2 LSB bow\n");
    for (unsigned x = 0; x <= MAX_EXTRA; x++) {
        printf("  %7u  %8u  %8.2f  %11.2f  %17.2f\n", 1u << (2u * x), 12u + x,
               measure(x, 0.0, 0.0), measure(x, 1.0, 0.0),
               measure(x, 1.0, 2.0));
    }
    return 0;
}
