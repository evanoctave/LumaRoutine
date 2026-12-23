/*
 * Exercise 4 - every declaration from the exercise, compiled, with a use that would not
 * compile if the declaration meant something else.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct entry {
    const char *key;
    int         value;
};

/* --- part A: the eight declarations to read ------------------------------------------- */
static const uint8_t *rx;        /* (a) pointer to const uint8_t                          */
static uint8_t        tx_byte;
static uint8_t *const tx = &tx_byte; /* (b) const pointer to uint8_t                      */
static char          *names[8];  /* (c) array of 8 pointers to char                       */
static char         (*line)[80]; /* (d) pointer to array of 80 char                       */
static int (*cmp)(const void *, const void *); /* (e) pointer to function                 */
static void (*handlers[4])(int); /* (f) array of 4 pointers to function(int) -> void      */
static const char *const *args;  /* (g) pointer to const pointer to const char            */
static int *(*f(int n))[3];      /* (h) function(int) -> pointer to array of 3 ptr to int */

/* --- part B: the four declarations to write ------------------------------------------- */
static const struct entry *table[16];                 /* (i) */
static bool (*match)(const char *, size_t);           /* (j) */
static bool (*lookup_raw(int which))(const char *, size_t); /* (k) without typedef */
typedef bool (*match_fn)(const char *, size_t);
static match_fn lookup(int which);                    /* (k) with typedef    */
static uint32_t fake_register;
static volatile uint32_t *const reg = &fake_register; /* (l) */

/* --- definitions that give the declarations something to do --------------------------- */
static int  one = 1, two = 2, three = 3;
static int *triple[3] = {&one, &two, &three};

static int *(*f(int n))[3]
{
    (void)n;
    return &triple;
}

static int compare_ints(const void *a, const void *b)
{
    const int *x = a;
    const int *y = b;
    return (*x > *y) - (*x < *y);
}

static int last_signal;
static void remember(int sig)
{
    last_signal = sig;
}

static bool is_empty(const char *s, size_t n)
{
    (void)s;
    return n == 0;
}

static bool starts_upper(const char *s, size_t n)
{
    return n > 0 && s[0] >= 'A' && s[0] <= 'Z';
}

static bool (*lookup_raw(int which))(const char *, size_t)
{
    return which == 0 ? is_empty : starts_upper;
}

static match_fn lookup(int which)
{
    return lookup_raw(which);
}

int main(void)
{
    static const uint8_t      frame[2]  = {0xAA, 0x55};
    static char               buffer[80] = "eighty columns";
    static char               word[]    = "word";
    static const char *const  argv_like[] = {"prog", "-v", NULL};
    static const struct entry e0        = {"zero", 0};
    int                       nums[]    = {3, 1, 2};

    rx          = frame;        /* (a) may be re-aimed; *rx = 0 would not compile      */
    *tx         = rx[1];        /* (b) may write through; tx = NULL would not compile  */
    names[0]    = word;         /* (c) */
    line        = &buffer;      /* (d) needs the address of a whole char[80]           */
    cmp         = compare_ints; /* (e) */
    handlers[2] = remember;     /* (f) */
    args        = argv_like;    /* (g) */
    table[0]    = &e0;          /* (i) */
    match       = lookup(1);    /* (j), (k) */
    *reg        = 0x1234u;      /* (l) */

    qsort(nums, 3, sizeof nums[0], cmp);
    handlers[2](15);

    printf("tx_byte=0x%02X names[0]=%s sizeof *line=%zu nums=%d,%d,%d last_signal=%d\n",
           (unsigned)tx_byte, names[0], sizeof *line, nums[0], nums[1], nums[2], last_signal);
    printf("args[1]=%s *(*f(0))[2]=%d table[0]->key=%s match(\"Abc\")=%d reg=0x%X\n", args[1],
           *(*f(0))[2], table[0]->key, match("Abc", 3), (unsigned)*reg);

    int ok = tx_byte == 0x55 && strcmp(names[0], "word") == 0 && sizeof *line == 80 &&
             nums[0] == 1 && nums[2] == 3 && last_signal == 15 && strcmp(args[1], "-v") == 0 &&
             *(*f(0))[2] == 3 && match("Abc", 3) && !lookup_raw(0)("x", 1) && *reg == 0x1234u;
    puts(ok ? "ex04: PASS" : "ex04: FAIL");
    return ok ? 0 : 1;
}
