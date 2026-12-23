/*
 * bug_return_local.c - DELIBERATE BUG. This file is NOT part of `make all`.
 *
 * It returns the address of an automatic object in the most direct way, to show the
 * diagnostic that gcc (-Wreturn-local-addr) and clang (-Wreturn-stack-address) produce.
 * With -Werror the build stops, which is exactly what you want.
 *
 * See it:   make bug-return-local
 */
#include <stdio.h>

static const char *make_label(int id)
{
    char label[24];

    snprintf(label, sizeof label, "sensor-%d", id);
    return label; /* BUG: label's lifetime ends when this function returns */
}

int main(void)
{
    puts(make_label(3));
    return 0;
}
