/* examples/control_flow.c - switch (grouping and fall-through), pass-by-value, recursion. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Grouped case labels: several values share one body. Nothing "falls" here, because there is
 * no code between the labels. */
static unsigned days_in_month(unsigned month, bool leap_year)
{
    switch (month) {
    case 4:
    case 6:
    case 9:
    case 11:
        return 30;
    case 2:
        return leap_year ? 29u : 28u;
    default: /* also catches invalid month numbers; a real API would reject them */
        return 31;
    }
}

/* Deliberate fall-through: entering at stage N runs stage N and every later stage.
 * A case label is only an entry point; without 'break' execution simply continues. */
static void power_up_from(unsigned stage)
{
    switch (stage) {
    case 0:
        printf("  enable 3V3 rail\n");
        /* fall through */
    case 1:
        printf("  release sensor reset\n");
        /* fall through */
    case 2:
        printf("  start sampling\n");
        break;
    default:
        printf("  unknown stage %u: nothing done\n", stage);
        break;
    }
}

/* Arguments are passed by value: 'level' is a new object initialised with a COPY of the
 * caller's value, so this assignment is invisible to the caller. */
static void try_to_clear(int level)
{
    level = 0;
    (void)level; /* tell the compiler the dead store is intentional */
}

/* To let a function change the caller's object, pass the object's address (a pointer, itself
 * passed by value). Chapter 1.02 covers pointers properly. */
static void really_clear(int *level)
{
    *level = 0;
}

/* Recursion: every call gets its own copy of a, b and of the return address, in a new stack
 * frame. The depth is bounded (Euclid's algorithm shrinks b each call), which is the property
 * you must be able to prove before recursing on a microcontroller with a small stack. */
static uint32_t gcd(uint32_t a, uint32_t b, unsigned *depth)
{
    (*depth)++;
    if (b == 0) {
        return a;
    }
    return gcd(b, a % b, depth);
}

/* The same computation as a loop: constant stack use. */
static uint32_t gcd_iterative(uint32_t a, uint32_t b)
{
    while (b != 0) {
        uint32_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

int main(void)
{
    printf("switch with grouped labels\n");
    printf("  February 2028 has %u days, April has %u, July has %u\n",
           days_in_month(2, true), days_in_month(4, false), days_in_month(7, false));

    printf("switch with deliberate fall-through, entering at stage 1\n");
    power_up_from(1);

    printf("pass by value\n");
    int level = 7;
    try_to_clear(level);
    printf("  after try_to_clear(level):  level = %d\n", level);
    really_clear(&level);
    printf("  after really_clear(&level): level = %d\n", level);

    printf("loops\n");
    unsigned sum = 0;
    for (unsigned i = 1; i <= 10; i++) {
        if (i % 2 == 0) {
            continue; /* skip even numbers: jump to the i++ */
        }
        if (i > 7) {
            break; /* leave the loop entirely */
        }
        sum += i; /* 1 + 3 + 5 + 7 */
    }
    printf("  sum of odd numbers up to 7 = %u\n", sum);
    unsigned tries = 0;
    do { /* a do-while body always runs at least once */
        tries++;
    } while (tries < 3);
    printf("  do-while ran %u times\n", tries);

    printf("recursion\n");
    unsigned depth = 0;
    uint32_t g = gcd(1071, 462, &depth);
    printf("  gcd(1071, 462) = %u using %u nested calls; iterative version gives %u\n",
           (unsigned)g, depth, (unsigned)gcd_iterative(1071, 462));
    return 0;
}
