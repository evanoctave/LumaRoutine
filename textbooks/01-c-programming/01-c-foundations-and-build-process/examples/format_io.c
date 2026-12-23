/* examples/format_io.c - printf conversions that match their arguments, and input parsing
 * that checks what it was given. Deterministic: it parses fixed strings, not the keyboard.
 */
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Parse a decimal long from text, rejecting empty input, trailing junk and out-of-range
 * values. This is the robust alternative to scanf("%ld"): strtol reports every failure. */
static int parse_long(const char *text, long *out)
{
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (end == text) {
        return -1; /* no digits at all */
    }
    if (*end != '\0') {
        return -2; /* something follows the number */
    }
    if (errno == ERANGE) {
        return -3; /* does not fit in long; strtol returned LONG_MIN or LONG_MAX */
    }
    *out = value;
    return 0;
}

int main(void)
{
    printf("-- printf: the conversion must match the promoted argument type --\n");
    int i = -42;
    unsigned u = 42;
    long l = -1234567890L;
    long long ll = 9007199254740993LL;
    size_t n = sizeof(long long);
    double d = 3.14159;
    printf("int        %%d   : %d\n", i);
    printf("unsigned   %%u   : %u   hex %%x: %x   padded %%08X: %08X\n", u, u, u);
    printf("long       %%ld  : %ld\n", l);
    printf("long long  %%lld : %lld\n", ll);
    printf("size_t     %%zu  : %zu\n", n);
    printf("double     %%f   : %f   %%.2f: %.2f   %%e: %e\n", d, d, d);
    printf("char       %%c   : %c   string %%s: %s   percent: %%\n", 'A', "text");
    printf("width      [%%5d]: [%5d]   left [%%-5d]: [%-5d]\n", i, i);

    printf("-- fixed-width types: use the <inttypes.h> macros --\n");
    uint8_t reg = 0xA5;
    int16_t temp_centi = -1250;
    uint32_t ticks = 4000000000u;
    uint64_t total_bytes = 1099511627776u; /* 2^40 */
    printf("uint8_t    PRIu8  : %" PRIu8 "   as hex PRIX8: 0x%02" PRIX8 "\n", reg, reg);
    printf("int16_t    PRId16 : %" PRId16 "\n", temp_centi);
    printf("uint32_t   PRIu32 : %" PRIu32 "\n", ticks);
    printf("uint64_t   PRIu64 : %" PRIu64 "\n", total_bytes);
    printf("PRIu32 expands to the string \"%s\" and PRIu64 to \"%s\" on this platform\n", PRIu32,
           PRIu64);

    printf("-- sscanf: always check the return value --\n");
    unsigned id;
    int value;
    char unit[4]; /* room for 3 characters + the terminating zero */
    int got = sscanf("17 -250 mVolt", "%u %d %3s", &id, &value, unit);
    printf("\"17 -250 mVolt\" -> %d items: id=%u value=%d unit=\"%s\" (%%3s stopped after 3)\n",
           got, id, value, unit);
    got = sscanf("17 volts", "%u %d", &id, &value);
    printf("\"17 volts\"      -> %d item(s): the second conversion failed, value was NOT written\n",
           got);
    uint16_t word;
    got = sscanf("65535", "%" SCNu16, &word);
    printf("\"65535\" with SCNu16 -> %d item, word=%" PRIu16 "\n", got, word);

    printf("-- strtol: the checked way to parse numbers --\n");
    long parsed = 0;
    printf("parse_long(\"1200\")   = %d", parse_long("1200", &parsed));
    printf(" (value %ld)\n", parsed);
    printf("parse_long(\"12x\")    = %d (trailing junk)\n", parse_long("12x", &parsed));
    printf("parse_long(\"\")       = %d (no digits)\n", parse_long("", &parsed));
    printf("parse_long(\"99999999999999999999\") = %d (out of range)\n",
           parse_long("99999999999999999999", &parsed));
    return 0;
}
