/*
 * exercise_solutions.c - code for exercises 6, 8, 9 and 11, with tests.
 * See solutions.md for the reasoning.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- exercise 6: checked subtraction and multiplication ---------------- */

static bool checked_sub_i32(int32_t a, int32_t b, int32_t *out)
{
    if ((b < 0 && a > INT32_MAX + b) || (b > 0 && a < INT32_MIN + b)) {
        return false;
    }
    *out = a - b;
    return true;
}

static bool checked_mul_i32(int32_t a, int32_t b, int32_t *out)
{
    if (a > 0) {
        if (b > 0 ? a > INT32_MAX / b : b < INT32_MIN / a) {
            return false;
        }
    } else if (b > 0) {
        if (a < INT32_MIN / b) {
            return false;
        }
    } else if (a != 0 && b < INT32_MAX / a) {
        return false;
    }
    *out = a * b;
    return true;
}

/* ---- exercise 8: sequence-number comparison ---------------------------- */

/* True when a was issued before b, given that they are less than 2^31 apart. */
static bool seq_before(uint32_t a, uint32_t b)
{
    uint32_t distance = b - a; /* modulo 2^32 */
    return distance != 0 && distance < UINT32_C(0x80000000);
}

/* ---- exercise 9: bounds check without out-of-range pointers ------------ */

/* Precondition: p and end point into (or one past) the same array, p <= end. */
static bool has_bytes(const uint8_t *p, const uint8_t *end, size_t len)
{
    return len <= (size_t)(end - p);
}

/* ---- exercise 11: float on the wire, little-endian --------------------- */

_Static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32 bits");

static void store_float_le(unsigned char out[4], float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    for (unsigned i = 0; i < 4; i++) {
        out[i] = (unsigned char)(bits >> (8u * i));
    }
}

static float load_float_le(const unsigned char in[4])
{
    uint32_t bits = 0;
    float value;
    for (unsigned i = 0; i < 4; i++) {
        bits |= (uint32_t)in[i] << (8u * i);
    }
    memcpy(&value, &bits, sizeof value);
    return value;
}

/* ---- tests -------------------------------------------------------------- */

static int failures;

#define CHECK(cond)                                                \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("FAIL line %d: %s\n", __LINE__, #cond);         \
            failures++;                                            \
        }                                                          \
    } while (0)

int main(void)
{
    const int32_t edge[] = {INT32_MIN, INT32_MIN + 1, -65536, -46341, -46340,
                            -2, -1, 0, 1, 2, 46340, 46341, 65536,
                            INT32_MAX - 1, INT32_MAX};
    const size_t n = sizeof edge / sizeof edge[0];

    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            int64_t d = (int64_t)edge[i] - edge[j];
            int64_t m = (int64_t)edge[i] * edge[j];
            int32_t r = 0;
            bool ok = checked_sub_i32(edge[i], edge[j], &r);
            CHECK(ok == (d >= INT32_MIN && d <= INT32_MAX));
            CHECK(!ok || r == d);
            ok = checked_mul_i32(edge[i], edge[j], &r);
            CHECK(ok == (m >= INT32_MIN && m <= INT32_MAX));
            CHECK(!ok || r == m);
        }
    }

    CHECK(seq_before(1, 2));
    CHECK(!seq_before(2, 1));
    CHECK(!seq_before(7, 7));
    CHECK(seq_before(UINT32_MAX, 0));
    CHECK(seq_before(UINT32_MAX - 5, 10));
    CHECK(!seq_before(10, UINT32_MAX - 5));

    const uint8_t buf[8] = {0};
    CHECK(has_bytes(buf, buf + 8, 8));
    CHECK(!has_bytes(buf, buf + 8, 9));
    CHECK(!has_bytes(buf + 1, buf + 8, SIZE_MAX));
    CHECK(has_bytes(buf + 8, buf + 8, 0));

    unsigned char wire[4];
    store_float_le(wire, 1.0f);
    CHECK(wire[0] == 0x00 && wire[1] == 0x00 && wire[2] == 0x80 && wire[3] == 0x3F);
    CHECK(load_float_le(wire) == 1.0f);
    store_float_le(wire, -2.5f);
    CHECK(load_float_le(wire) == -2.5f);

    printf("exercise_solutions: %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
