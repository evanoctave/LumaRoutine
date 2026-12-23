/*
 * 04_layouts.c - 2-D arrays, pointers to arrays, arrays of pointers, pointer-to-pointer.
 *
 * Run with a few arguments to see argv:   ./04_layouts alpha beta
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#define ROWS 3
#define COLS 4

/* A 2-D array parameter: the first dimension decays, the rest are part of the element
 * type. `grid` is a pointer to rows of COLS ints. */
static long sum_grid(const int (*grid)[COLS], size_t rows)
{
    long total = 0;

    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < COLS; c++) {
            total += grid[r][c];
        }
    }
    return total;
}

/* Output parameter: the caller passes the address of its own pointer so that this
 * function can change where that pointer points. */
static bool find_char(const char *s, char wanted, const char **where)
{
    for (; *s != '\0'; s++) {
        if (*s == wanted) {
            *where = s;
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv)
{
    int grid[ROWS][COLS] = {
        {0, 1, 2, 3},
        {10, 11, 12, 13},
        {20, 21, 22, 23},
    };

    printf("sizeof grid=%zu  sizeof grid[0]=%zu  sizeof grid[0][0]=%zu\n", sizeof grid,
           sizeof grid[0], sizeof grid[0][0]);

    /* Row-major layout: byte offset of grid[r][c] from the start of the array. */
    for (size_t r = 0; r < ROWS; r++) {
        printf("row %zu offsets:", r);
        for (size_t c = 0; c < COLS; c++) {
            printf(" %2td", (const char *)&grid[r][c] - (const char *)grid);
        }
        printf("\n");
    }

    /* Pointer to a whole row. row + 1 skips COLS ints. */
    int (*row)[COLS] = grid;
    printf("row+1 is %td bytes after row;  (*(row + 2))[1] = %d;  row[2][1] = %d\n",
           (char *)(row + 1) - (char *)row, (*(row + 2))[1], row[2][1]);
    printf("sum_grid = %ld\n", sum_grid((const int (*)[COLS])grid, ROWS));

    /* Array of pointers versus 2-D char array: same text, different memory. */
    const char *names[]      = {"red", "green", "blue"};
    char        table[][6]   = {"red", "green", "blue"};
    printf("sizeof names=%zu (3 pointers)   sizeof table=%zu (3 rows of 6 chars)\n",
           sizeof names, sizeof table);
    printf("names[1]=%s  table[1]=%s  names[1][2]=%c  table[1][2]=%c\n", names[1], table[1],
           names[1][2], table[1][2]);

    /* Pointer-to-pointer as an output parameter. */
    const char *msg = "temp=21.5";
    const char *eq  = NULL;
    if (find_char(msg, '=', &eq)) {
        printf("'=' found at index %td, value text is \"%s\"\n", eq - msg, eq + 1);
    }

    /* argv: a pointer to the first element of an array of char *, ended by a null
     * pointer (C11 5.1.2.2.1: argv[argc] is a null pointer). */
    printf("argc=%d\n", argc);
    for (char **arg = argv + 1; *arg != NULL; arg++) {
        printf("  argv[%td] = \"%s\"\n", arg - argv, *arg);
    }

    return 0;
}
