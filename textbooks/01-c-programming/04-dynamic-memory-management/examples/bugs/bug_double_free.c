/**
 * @file bug_double_free.c
 * @brief DELIBERATELY BROKEN: two owners release the same block (double free).
 *
 * This file exists to show a tool report. Do not copy it. Build with: make bugs
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct message {
    char *text; /* who owns this? The comment does not say - that is the real bug. */
};

static void message_send(struct message *m)
{
    printf("sending: %s\n", m->text);
    free(m->text); /* the sender believes it owns the text once it is sent */
}

int main(void)
{
    struct message m;
    m.text = malloc(16);
    if (m.text == NULL) {
        return 1;
    }
    strcpy(m.text, "status ok");

    message_send(&m);
    free(m.text); /* BUG: main also believes it owns the text: second free of one block */
    return 0;
}
