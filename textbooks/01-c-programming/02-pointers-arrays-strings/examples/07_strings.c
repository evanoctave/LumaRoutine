/*
 * 07_strings.c - strings are a convention (bytes up to the first NUL), and every string.h
 * hazard comes from a function trusting that convention or silently breaking it.
 */
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void show_bytes(const char *label, const char *buf, size_t n)
{
    printf("%-22s", label);
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)buf[i];
        if (ch == '\0') {
            printf(" \\0");
        } else if (ch >= 0x20 && ch < 0x7f) {
            printf("  %c", ch);
        } else {
            printf(" %02x", (unsigned)ch);
        }
    }
    printf("\n");
}

/* Bounded copy that always terminates and reports truncation.
 * Returns true when all of src fitted. */
static bool copy_string(char *dst, size_t dst_size, const char *src)
{
    int written = snprintf(dst, dst_size, "%s", src);

    /* snprintf returns the length it WANTED to write (excluding the NUL). */
    return written >= 0 && (size_t)written < dst_size;
}

/* strtol with every failure mode checked. */
static bool parse_long(const char *text, int base, long *out)
{
    char *end = NULL;

    errno      = 0;
    long value = strtol(text, &end, base);

    if (end == text) {
        return false; /* no digits at all: "", "abc", "  " */
    }
    if (*end != '\0') {
        return false; /* trailing junk: "12ab", "7 " */
    }
    if (errno == ERANGE) {
        return false; /* value clamped to LONG_MAX / LONG_MIN */
    }
    *out = value;
    return true;
}

/* What a naive forward byte copy does to overlapping ranges. memcpy is ALLOWED to behave
 * like this (and overlap is undefined behaviour for it); memmove is required not to. */
static void forward_copy(char *dst, const char *src, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        dst[i] = src[i];
    }
}

int main(void)
{
    /* --- literal, array, pointer ------------------------------------------------------- */
    char        arr[] = "hello";  /* 6 bytes of writable storage in this frame        */
    const char *lit   = "hello";  /* pointer to 6 bytes of static, read-only storage  */
    printf("sizeof arr=%zu  strlen(arr)=%zu  sizeof lit=%zu  strlen(lit)=%zu\n", sizeof arr,
           strlen(arr), sizeof lit, strlen(lit));
    arr[0] = 'J'; /* fine: arr is our own copy */
    printf("arr=\"%s\"  lit=\"%s\"\n", arr, lit);

    /* --- strncpy does not terminate when the source fills the destination ------------- */
    char field[8];
    memset(field, '#', sizeof field);
    strncpy(field, "abc", sizeof field); /* short source: pads the rest with NULs */
    show_bytes("strncpy \"abc\":", field, sizeof field);

    memset(field, '#', sizeof field);
    /* Deliberate truncation without a terminator. The source comes through a volatile
     * pointer so that the compiler cannot see its length: with a visible 10-character
     * literal, gcc rejects this very line (-Wstringop-truncation). Reading `field` as
     * a string after this call would run off the end (see bugs/bug_missing_nul.c). */
    const char *volatile long_name = "abcdefghij";
    strncpy(field, long_name, sizeof field);
    show_bytes("strncpy \"abcdefghij\":", field, sizeof field);

    /* --- snprintf: always terminated, truncation is detectable ------------------------ */
    char         small[8];
    volatile int id     = 1234567; /* volatile for the same reason (-Wformat-truncation) */
    int          wanted = snprintf(small, sizeof small, "id=%d", id);
    show_bytes("snprintf id=1234567:", small, sizeof small);
    printf("snprintf returned %d, buffer holds %zu chars -> truncated: %s\n", wanted,
           strlen(small), (size_t)wanted >= sizeof small ? "yes" : "no");

    char name[8];
    printf("copy_string(\"sensor\")       -> %d, name=\"%s\"\n",
           copy_string(name, sizeof name, "sensor"), name);
    printf("copy_string(\"thermocouple\") -> %d, name=\"%s\"\n",
           copy_string(name, sizeof name, "thermocouple"), name);

    /* --- strtol with error checking ---------------------------------------------------- */
    static const char *const inputs[] = {"115200", "-42", "0x1F", "", "12ab", "abc",
                                         "99999999999999999999", " 7"};
    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        long value = 0;
        if (parse_long(inputs[i], 0, &value)) {
            printf("parse_long(\"%s\") = %ld\n", inputs[i], value);
        } else {
            printf("parse_long(\"%s\") rejected\n", inputs[i]);
        }
    }
    printf("atoi(\"12ab\")=%d  atoi(\"abc\")=%d   (atoi cannot report either problem)\n",
           atoi("12ab"), atoi("abc"));

    /* --- overlap: memmove versus a forward copy ---------------------------------------- */
    char a[] = "0123456789";
    char b[] = "0123456789";
    memmove(a + 2, a, 6);      /* shift six bytes right by two, ranges overlap */
    forward_copy(b + 2, b, 6); /* same request, copied low-to-high */
    printf("memmove(a + 2, a, 6)      -> %s\n", a);
    printf("forward_copy(b + 2, b, 6) -> %s\n", b);

    return 0;
}
