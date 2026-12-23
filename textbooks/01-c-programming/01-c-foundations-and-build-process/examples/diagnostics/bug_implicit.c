/* examples/diagnostics/bug_implicit.c - DELIBERATELY WRONG. Never built by "make all".
 *
 * Purpose: show what happens when a function is called without a declaration in scope
 * ("make diagnostics"). C89 allowed this and assumed "int f()"; C99 removed the rule; GCC kept
 * accepting it with a warning until GCC 14 and Clang until Clang 16, which now reject it.
 */
int average(int a, int b)
{
    /* BUG: no #include <stdlib.h> and no prototype, so abs() is not declared here. */
    return abs(a + b) / 2;
}

/* BUG: "()" is not a prototype in C11, so this call with the wrong number of arguments
 * is not diagnosed by default. "(void)" would have made it a compile error. */
int read_sensor();

int poll(void)
{
    return read_sensor(3, 4);
}
