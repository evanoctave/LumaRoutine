/*
 * 03_array_decay.c - an array is not a pointer, but it turns into one almost everywhere.
 *
 * Exceptions (C11 6.3.2.1p3): operand of sizeof, operand of unary &, and a string literal
 * used to initialise a char array. Everywhere else `a` means `&a[0]`.
 */
#include <stddef.h>
#include <stdio.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* Report the type of an expression as text. _Generic picks a branch by type at compile
 * time; the controlling expression undergoes the usual conversions, so an array has
 * already decayed by the time the type is matched. */
#define TYPE_NAME(e)               \
    _Generic((e),                  \
        int: "int",                \
        int *: "int *",            \
        const int *: "const int *",\
        int (*)[4]: "int (*)[4]",  \
        default: "other")

/* The parameter is spelled like an array of 4 ints. The compiler rewrites it to `int *a`
 * (C11 6.7.6.3p7): the 4 is ignored, and sizeof a is the size of a pointer.
 * gcc and clang warn about exactly this (-Wsizeof-array-argument); the warning is
 * silenced here only so that the program can print the number. */
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsizeof-array-argument"
#endif
static size_t sizeof_inside_callee(int a[4])
{
    printf("  in callee: type of a is %s\n", TYPE_NAME(a));
    return sizeof a;
}
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

/* The honest signature: a pointer to the first element plus the element count. */
static long sum(const int *a, size_t n)
{
    long total = 0;

    for (size_t i = 0; i < n; i++) {
        total += a[i];
    }
    return total;
}

int main(void)
{
    int a[4] = {1, 2, 3, 4};

    printf("sizeof a       = %zu   (whole array: exception 1, no decay)\n", sizeof a);
    printf("sizeof &a[0]   = %zu   (a pointer)\n", sizeof &a[0]);
    printf("ARRAY_LEN(a)   = %zu\n", ARRAY_LEN(a));

    printf("type of a      (decayed) : %s\n", TYPE_NAME(a));
    printf("type of &a     (no decay): %s\n", TYPE_NAME(&a));
    printf("type of *a               : %s\n", TYPE_NAME(*a));

    /* Same address, different types, so "+ 1" moves by different amounts. */
    printf("a      = %p   a + 1  = %p   (+%td bytes)\n", (void *)a, (void *)(a + 1),
           (char *)(a + 1) - (char *)a);
    printf("&a     = %p   &a + 1 = %p   (+%td bytes)\n", (void *)&a, (void *)(&a + 1),
           (char *)(&a + 1) - (char *)&a);

    printf("calling sizeof_inside_callee(a):\n");
    size_t lie = sizeof_inside_callee(a);
    printf("  sizeof a in callee = %zu   (a pointer; the caller's array is %zu bytes)\n", lie,
           sizeof a);

    printf("sum(a, ARRAY_LEN(a)) = %ld\n", sum(a, ARRAY_LEN(a)));
    printf("sum(a + 1, 2)        = %ld   (any sub-range is just pointer + count)\n",
           sum(a + 1, 2));

    return 0;
}
