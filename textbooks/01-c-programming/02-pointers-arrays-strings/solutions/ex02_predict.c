/* Exercise 2 - the program from the exercise, unchanged, so the prediction can be checked. */
#include <stdio.h>
#include <string.h>

int main(void)
{
    char  s[] = "FIRMWARE";
    char *p   = s + 2;

    printf("%c %c %c\n", *p, p[-1], *(p + 3));
    printf("%zu %zu\n", sizeof s, strlen(p));

    p[3] = '\0';
    printf("%s %s %zu\n", s, p, strlen(s));
    printf("%td\n", &s[sizeof s - 1] - p);

    char *q = s + strlen(s);
    while (q != s) {
        --q;
        putchar(*q);
    }
    putchar('\n');
    return 0;
}
