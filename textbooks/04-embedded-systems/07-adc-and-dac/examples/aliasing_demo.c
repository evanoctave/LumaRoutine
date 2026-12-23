/* Sampling and quantisation experiments on the host ADC model. */
#include "adc_model.h"

#include <math.h>
#include <stdio.h>

#define PI 3.14159265358979323846

static void aliasing(void)
{
    const double fs = 1000.0;
    const double freqs[] = {100.0, 900.0, 1100.0};
    adc_model adc;
    adc_model_init(&adc, 12, 3.3, 1);

    printf("Aliasing: fs = %.0f Hz, 1.0 V cosine on a 1.65 V bias\n", fs);
    printf("  f [Hz]   codes for n = 0..7\n");
    for (int i = 0; i < 3; i++) {
        printf("  %6.0f  ", freqs[i]);
        for (int n = 0; n < 8; n++) {
            double v = 1.65 + cos(2.0 * PI * freqs[i] * n / fs);
            printf(" %4u", (unsigned)adc_convert(&adc, v));
        }
        printf("\n");
    }
}

static void rc_filter(void)
{
    const double fc = 100.0;
    const double freqs[] = {10.0, 50.0, 100.0, 950.0, 9950.0};

    printf("\nFirst-order RC low-pass, fc = %.0f Hz\n", fc);
    printf("  f [Hz]    gain    dB\n");
    for (int i = 0; i < 5; i++) {
        double g = 1.0 / sqrt(1.0 + (freqs[i] / fc) * (freqs[i] / fc));
        printf("  %6.0f  %6.4f  %6.1f\n", freqs[i], g, 20.0 * log10(g));
    }
}

static void quantisation(void)
{
    const unsigned bits[] = {8, 10, 12, 16};
    const int n = 200000;

    printf("\nQuantisation only, near-full-scale sine\n");
    printf("  bits  SNR [dB]  6.02N+1.76  ENOB\n");
    for (int b = 0; b < 4; b++) {
        adc_model adc;
        adc_model_init(&adc, bits[b], 3.3, 1);
        double amp = 0.5 * 3.3 - 2.0 * adc_lsb(&adc);
        double sig = 0.0, err = 0.0;
        for (int i = 0; i < n; i++) {
            /* An irrational step visits all phases and many codes. */
            double s = amp * sin(2.0 * PI * sqrt(2.0) / 100.0 * i);
            uint32_t code = adc_convert(&adc, 1.65 + s);
            double e = code * adc_lsb(&adc) - (1.65 + s);
            sig += s * s;
            err += e * e;
        }
        double snr = 10.0 * log10(sig / err);
        printf("  %4u  %8.2f  %10.2f  %5.2f\n", bits[b], snr,
               6.02 * bits[b] + 1.76, (snr - 1.76) / 6.02);
    }
}

static void jitter(void)
{
    const double f = 1000.0, sigma[] = {0.0, 10e-9, 100e-9, 1e-6, 10e-6};
    const int n = 100000;
    uint64_t rng = 7;

    printf("\nTiming jitter on a full-scale %.0f Hz sine, 12-bit\n", f);
    printf("  jitter rms [ns]  SNR [dB]  ENOB\n");
    for (int k = 0; k < 5; k++) {
        adc_model adc;
        adc_model_init(&adc, 12, 3.3, 1);
        double sig = 0.0, err = 0.0;
        for (int i = 0; i < n; i++) {
            double t = i * 1.41421356e-5;
            /* uniform deviate with the requested rms value */
            double dt = (adc_uniform(&rng) - 0.5) * sigma[k] * sqrt(12.0);
            double ideal = 1.6 * sin(2.0 * PI * f * t);
            double seen = 1.6 * sin(2.0 * PI * f * (t + dt));
            double e = adc_convert(&adc, 1.65 + seen) * adc_lsb(&adc)
                       - (1.65 + ideal);
            sig += ideal * ideal;
            err += e * e;
        }
        double snr = 10.0 * log10(sig / err);
        printf("  %15.0f  %8.2f  %5.2f\n", sigma[k] * 1e9, snr,
               (snr - 1.76) / 6.02);
    }
}

int main(void)
{
    aliasing();
    rc_filter();
    quantisation();
    jitter();
    return 0;
}
