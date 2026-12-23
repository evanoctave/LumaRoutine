/**
 * @file ex02_predict_uninit.c
 * @brief Exercise 2 program, verbatim except that line B is split in two (see below).
 *
 * DELIBERATELY READS AN UNINITIALISED VALUE on line C - that is the point of the exercise.
 * It is therefore not part of `make test`; run it with `make run-ex02`.
 */
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int *v = calloc(4, sizeof *v);
    if (v == NULL) {
        return 1;
    }
    v[1] = 7;
    int *w = realloc(v, 8 * sizeof *w);
    if (w == NULL) {
        free(v);
        return 1;
    }
    w[4] = 9;
    printf("A: %d %d %d\n", w[0], w[1], w[4]);
    /* The exercise writes `sizeof w / sizeof w[0]`. gcc and clang both diagnose exactly
     * that expression (-Wsizeof-pointer-div), which -Werror turns into a build failure;
     * going through a variable computes the same value without tripping the warning. */
    size_t bytes_of_w = sizeof w;
    printf("B: %zu\n", bytes_of_w / sizeof w[0]);
    printf("C: %d\n", w[5]); /* indeterminate: realloc does not zero the bytes it adds */
    free(w);
    return 0;
}
