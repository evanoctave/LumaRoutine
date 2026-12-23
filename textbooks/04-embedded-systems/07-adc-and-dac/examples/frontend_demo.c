/* Front-end arithmetic: STM32F4 sample-time choice and PWM-DAC ripple. */
#include <math.h>
#include <stdio.h>

#define R_ADC 6000.0  /* sampling switch, datasheet maximum (ohm) */
#define C_ADC 7e-12   /* sampling capacitor, datasheet maximum (F) */
#define F_ADC 22.5e6  /* 90 MHz PCLK2 divided by 4 */

static const unsigned smp_cycles[8] = {3, 15, 28, 56, 84, 112, 144, 480};

static void sample_times(void)
{
    const double r_src[] = {50.0, 1e3, 10e3, 47e3, 100e3};

    printf("12-bit, fADC = %.1f MHz, settle to 1/2 LSB\n", F_ADC / 1e6);
    printf("  R_src [ohm]  t_min [ns]  cycles  SMP setting  total [us]\n");
    for (int i = 0; i < 5; i++) {
        double t = (r_src[i] + R_ADC) * C_ADC * 13.0 * log(2.0);
        double need = t * F_ADC;
        unsigned smp = 0;
        while (smp < 7u && smp_cycles[smp] < need) {
            smp++;
        }
        printf("  %11.0f  %10.0f  %6.1f  %u%u%u = %3u    %8.2f\n", r_src[i],
               t * 1e9, need, (smp >> 2) & 1u, (smp >> 1) & 1u, smp & 1u,
               smp_cycles[smp], (smp_cycles[smp] + 12u) / F_ADC * 1e6);
    }
}

/* Simulate an RC filter fed by PWM until steady, then take max - min. */
static double ripple_sim(double v, double duty, double f_pwm, double tau)
{
    const int steps = 2000;
    double dt = 1.0 / f_pwm / steps;
    double a = exp(-dt / tau);
    double y = v * duty, lo = v, hi = 0.0;
    int periods = (int)(10.0 * tau * f_pwm) + 1;

    for (int p = 0; p < periods; p++) {
        for (int s = 0; s < steps; s++) {
            double in = s < (int)(duty * steps) ? v : 0.0;
            y = in + (y - in) * a; /* exact step for a constant input */
            if (p == periods - 1) {
                lo = y < lo ? y : lo;
                hi = y > hi ? y : hi;
            }
        }
    }
    return hi - lo;
}

static void pwm_dac(void)
{
    const double f_pwm = 90e6 / 1024.0; /* 10-bit duty resolution */
    const double tau[] = {0.1e-3, 1e-3, 4.7e-3};

    printf("\nPWM DAC: 3.3 V, f_PWM = %.0f Hz, duty 50 %%\n", f_pwm);
    printf("  RC [ms]  ripple sim [mV]  V/(4 f RC) [mV]  settle 1/2 LSB [ms]\n");
    for (int i = 0; i < 3; i++) {
        printf("  %7.1f  %15.2f  %15.2f  %19.1f\n", tau[i] * 1e3,
               1e3 * ripple_sim(3.3, 0.5, f_pwm, tau[i]),
               1e3 * 3.3 / (4.0 * f_pwm * tau[i]),
               1e3 * tau[i] * 11.0 * log(2.0));
    }
}

int main(void)
{
    sample_times();
    pwm_dac();
    return 0;
}
