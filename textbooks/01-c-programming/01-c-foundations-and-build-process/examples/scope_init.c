/* examples/scope_init.c - scope, storage duration and what each kind of object starts as. */
#include <stdint.h>
#include <stdio.h>

/* File scope, static storage duration, external linkage: visible to other translation units,
 * exists for the whole run, and starts at zero because it has no initializer. */
uint32_t boot_count;

/* File scope, static storage duration, INTERNAL linkage: private to this file. */
static uint32_t error_total = 100;

struct config {
    uint32_t baud;
    uint8_t parity;
    uint8_t stop_bits;
};

/* A static local has block SCOPE (the name is usable only inside the function) but static
 * storage DURATION (the object exists, and keeps its value, for the whole run). Its
 * initializer is applied once, before the program starts, not on every call. */
static uint32_t next_id(void)
{
    static uint32_t last_id = 1000;
    last_id++;
    return last_id;
}

/* An automatic local is created on every call and destroyed on return. */
static uint32_t count_to(uint32_t limit)
{
    uint32_t n = 0; /* without "= 0" the value would be indeterminate: reading it is a bug */
    while (n < limit) {
        n++;
    }
    return n;
}

int main(void)
{
    printf("static storage without an initializer starts at zero: boot_count = %u\n",
           (unsigned)boot_count);
    printf("static storage with an initializer: error_total = %u\n", (unsigned)error_total);

    /* Three separate statements on purpose: the order in which the ARGUMENTS of one call are
     * evaluated is unspecified (see eval_order.c), so next_id() must not appear three times
     * in a single printf. */
    uint32_t id1 = next_id();
    uint32_t id2 = next_id();
    uint32_t id3 = next_id();
    printf("a static local keeps its value between calls: %u %u %u\n", (unsigned)id1,
           (unsigned)id2, (unsigned)id3);
    printf("an automatic local starts fresh on each call: %u %u\n",
           (unsigned)count_to(3), (unsigned)count_to(3));

    /* Block scope: 'i' exists only inside the loop; 'scale' only inside the braces. */
    uint32_t total = 0;
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t scale = 10;
        total += i * scale;
    }
    printf("block-scoped loop total = %u\n", (unsigned)total);

    /* Partial initializers: every element or member NOT mentioned is set to zero. */
    int32_t samples[5] = {7, 8};
    struct config cfg = {.baud = 115200};
    struct config blank = {0};
    printf("int32_t samples[5] = {7, 8}      -> %d %d %d %d %d\n", (int)samples[0],
           (int)samples[1], (int)samples[2], (int)samples[3], (int)samples[4]);
    printf("struct config cfg = {.baud = 115200} -> baud=%u parity=%u stop_bits=%u\n",
           (unsigned)cfg.baud, (unsigned)cfg.parity, (unsigned)cfg.stop_bits);
    printf("struct config blank = {0}        -> baud=%u parity=%u stop_bits=%u\n",
           (unsigned)blank.baud, (unsigned)blank.parity, (unsigned)blank.stop_bits);
    return 0;
}
