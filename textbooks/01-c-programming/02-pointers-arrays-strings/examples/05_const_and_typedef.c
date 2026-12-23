/*
 * 05_const_and_typedef.c - const in the four positions, reading declarations, typedef.
 *
 * Lines marked "error:" do not compile; they are kept as comments with the diagnostic
 * gcc 13 prints so you can see which const forbids what.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* --- 1. const and pointers ------------------------------------------------------------ */

static void const_positions(void)
{
    char buf[8]   = "abc";
    char other[8] = "xyz";

    char *p1 = buf; /* pointer to char: both writable */
    p1[0]    = 'A';
    p1       = other;

    const char *p2 = buf; /* pointer to const char: cannot write THROUGH it */
    /* p2[0] = 'B';        error: assignment of read-only location '*p2' */
    p2 = other;           /* but the pointer itself can be re-aimed */

    char *const p3 = buf; /* const pointer to char: cannot RE-AIM it */
    p3[1]          = 'B';
    /* p3 = other;         error: assignment of read-only variable 'p3' */

    const char *const p4 = buf; /* const pointer to const char: neither */
    /* p4[0] = 'C';        error: assignment of read-only location '*p4' */
    /* p4 = other;         error: assignment of read-only variable 'p4' */

    printf("buf=\"%s\"  via p1=\"%s\"  p2=\"%s\"  p3=\"%s\"  p4=\"%s\"\n", buf, p1, p2, p3, p4);
}

/* --- 2. declarations read from the name outward ------------------------------------- */

static int   cells[4]     = {1, 2, 3, 4};
static int  *ptrs[4]      = {&cells[0], &cells[1], &cells[2], &cells[3]}; /* array of 4 pointers to int */
static int (*whole)[4]    = &cells;                                      /* pointer to array of 4 int   */

/* find: pointer to function (const char *, int) returning pointer to char.
 * strchr has exactly that type. */
static char *(*find)(const char *, int) = strchr;

/* --- 3. typedef: name the pieces ------------------------------------------------------ */

/* Without typedef: `pick` is a function taking an int and returning a pointer to a
 * function (const char *) returning size_t. */
static size_t (*pick_raw(int which))(const char *);

/* With typedef the same declaration reads left to right. */
typedef size_t (*measure_fn)(const char *);
static measure_fn pick(int which);

static size_t count_words(const char *s)
{
    size_t words   = 0;
    int    in_word = 0;

    for (; *s != '\0'; s++) {
        if (*s == ' ') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }
    return words;
}

static size_t (*pick_raw(int which))(const char *)
{
    return which == 0 ? strlen : count_words;
}

static measure_fn pick(int which)
{
    return pick_raw(which);
}

int main(void)
{
    const_positions();

    printf("*ptrs[2]=%d  (*whole)[2]=%d  sizeof ptrs=%zu  sizeof whole=%zu  sizeof *whole=%zu\n",
           *ptrs[2], (*whole)[2], sizeof ptrs, sizeof whole, sizeof *whole);

    const char *text = "read the name first";
    printf("find(text, 'n') -> \"%s\"\n", find(text, 'n'));
    printf("pick(0)(text)=%zu (strlen)   pick(1)(text)=%zu (words)\n", pick(0)(text),
           pick(1)(text));

    return 0;
}
