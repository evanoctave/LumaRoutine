/**
 * @file ex07_report_source_buggy.c
 * @brief DELIBERATELY BROKEN: the program whose AddressSanitizer report is printed in
 *        exercise 7. Read it only after answering the exercise.
 *
 * Not part of `make test`. (With free() called directly in the loop, gcc 13 -Wall rejects
 * this at compile time: -Wuse-after-free. The helper function hides it from the compiler,
 * as a function in another file would.)
 * Reproduce the report with `make ex07-report` (expected to abort).
 */
#include <stdio.h>
#include <stdlib.h>

struct node {
    int value;
    struct node *next;
};

static struct node *list_push(struct node *head, int value)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        return head;
    }
    n->value = value;
    n->next = head;
    return n;
}

static void node_release(struct node *n)
{
    free(n);
}

static void list_destroy(struct node *head)
{
    for (struct node *n = head; n != NULL; n = n->next) { /* BUG: reads n->next ... */
        node_release(n);                                  /* ... after n was freed */
    }
}

int main(void)
{
    struct node *head = NULL;
    for (int i = 0; i < 3; i++) {
        head = list_push(head, i);
    }
    list_destroy(head);
    puts("done");
    return 0;
}
