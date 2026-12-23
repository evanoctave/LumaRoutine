/*
 * Exercise 12 - the corrected program. The only change is the element count passed to
 * average(): sizeof gives bytes, the function wants elements.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static uint16_t samples[10] = {512, 498, 505, 520, 515, 501, 499, 508, 511, 503};

static unsigned average(const uint16_t *s, size_t n)
{
    unsigned long sum = 0;

    if (n == 0) {
        return 0; /* the original would have divided by zero */
    }
    for (size_t i = 0; i < n; i++) {
        sum += s[i];
    }
    return (unsigned)(sum / n);
}

int main(void)
{
    unsigned avg = average(samples, ARRAY_LEN(samples));

    printf("average = %u\n", avg);
    puts(avg == 507 ? "ex12: PASS" : "ex12: FAIL");
    return avg == 507 ? 0 : 1;
}
