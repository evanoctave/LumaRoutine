/* solutions/ex03_types.c - exercise 3: let the compiler answer the questions.
 *
 * Host build: prints the answers for the machine it runs on.
 * Cross build ("make arm-check"): compiled only, with -DEXPECT_ILP32, so the _Static_asserts
 * prove the ILP32 column of the answer table for arm-none-eabi-gcc without running anything.
 */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

#define TYPE_NAME(x) _Generic((x),                                    \
    int: "int", unsigned int: "unsigned int",                         \
    long: "long", unsigned long: "unsigned long",                     \
    long long: "long long", unsigned long long: "unsigned long long", \
    float: "float", double: "double", default: "other")

#ifdef EXPECT_ILP32
_Static_assert(sizeof(long) == 4, "(a) long is 32 bits on ILP32");
_Static_assert(sizeof('A') == 4, "(b) a character constant is an int");
_Static_assert(_Generic(2147483648, long long: 1, default: 0), "(c) long long on ILP32");
_Static_assert(CHAR_MIN == 0, "(h) plain char is unsigned in the Arm EABI");
_Static_assert(_Generic((uint32_t)0, unsigned long: 1, default: 0),
               "uint32_t is unsigned long with arm-none-eabi-gcc");
#endif

/* These hold on every platform with 8-bit bytes and 32-bit int. */
_Static_assert((uint8_t)(250 + 10) == 4, "(d) 260 converted to uint8_t is 260 - 256");
_Static_assert((uint8_t)250 + (uint8_t)10 == 260, "(e) operands are promoted to int first");
/* (f) is written with the conversion the compiler performs made explicit; the original
 * "-1 < 1u" is rejected by -Wsign-compare under -Werror, which is the lesson. */
_Static_assert(((unsigned)-1 < 1u) == 0, "(f) -1 becomes UINT_MAX, and UINT_MAX < 1 is false");
_Static_assert(sizeof(3.0f * 2) == sizeof(float), "(g) float * int is float");
_Static_assert(sizeof(3.0f * 2.0) == sizeof(double), "(g) float * double is double");

/* (h) "c == 200" compares after promoting c to int. Spelling the promotion out keeps the
 * compiler from rejecting the always-false comparison it sees where char is signed. */
static int equals_200(char c)
{
    int promoted = c;
    return promoted == 200;
}

int main(void)
{
    char c = (char)200; /* where char is signed, this conversion is implementation-defined */

    printf("(a) sizeof(long)              = %zu\n", sizeof(long));
    printf("(b) sizeof('A')               = %zu\n", sizeof('A'));
    printf("(c) 2147483648 has type       %s\n", TYPE_NAME(2147483648));
    printf("(d) (uint8_t)(250 + 10)       = %d\n", (uint8_t)(250 + 10));
    printf("(e) (uint8_t)250 + (uint8_t)10 = %d\n", (uint8_t)250 + (uint8_t)10);
    printf("(f) -1 < 1u                   = %d\n", (unsigned)-1 < 1u);
    printf("(g) sizeof(3.0f * 2) = %zu, sizeof(3.0f * 2.0) = %zu\n", sizeof(3.0f * 2),
           sizeof(3.0f * 2.0));
    printf("(h) char c = 200; c == 200 is %d (plain char is %s here)\n", equals_200(c),
           CHAR_MIN < 0 ? "signed" : "unsigned");
    return 0;
}
