/**
 * @file link.c
 * @brief Command link between the UART receive task and the control loop.
 */
#include "link.h"

#include "memtrack.h"

struct cmd_link {
    kiln_cmd_t **slots; /* circular buffer of owned commands */
    size_t depth;
    size_t head; /* index of the oldest command */
    size_t count;
    unsigned long by_status[CMD_STATUS_COUNT];
    unsigned long overruns;
};

cmd_link_t *link_create(size_t queue_depth)
{
    if (queue_depth == 0) {
        return NULL;
    }
    cmd_link_t *link = mt_calloc(1, sizeof *link);
    if (link == NULL) {
        return NULL;
    }
    link->slots = mt_calloc(queue_depth, sizeof *link->slots);
    if (link->slots == NULL) {
        mt_free(link);
        return NULL;
    }
    link->depth = queue_depth;
    return link;
}

kiln_cmd_t *link_next_command(cmd_link_t *link)
{
    if (link->count == 0) {
        return NULL;
    }
    kiln_cmd_t *cmd = link->slots[link->head];
    link->slots[link->head] = NULL;
    link->head = (link->head + 1) % link->depth;
    link->count--;
    return cmd;
}

void link_destroy(cmd_link_t *link)
{
    if (link == NULL) {
        return;
    }
    kiln_cmd_t *cmd;
    while ((cmd = link_next_command(link)) != NULL) {
        cmd_free(cmd);
    }
    mt_free(link->slots);
    mt_free(link);
}

cmd_status_t link_receive_line(cmd_link_t *link, const char *line)
{
    kiln_cmd_t *cmd = NULL;
    cmd_status_t status = cmd_parse(line, &cmd);

    link->by_status[status]++;
    if (status != CMD_OK) {
        return status;
    }

    if (link->count == link->depth) {
        /* Control loop is behind: the oldest command is stale by now. */
        cmd_free(link_next_command(link));
        link->overruns++;
    }
    link->slots[(link->head + link->count) % link->depth] = cmd;
    link->count++;
    return CMD_OK;
}

size_t link_pending(const cmd_link_t *link)
{
    return link->count;
}

unsigned long link_count(const cmd_link_t *link, cmd_status_t status)
{
    return (unsigned)status < CMD_STATUS_COUNT ? link->by_status[status] : 0;
}

unsigned long link_overruns(const cmd_link_t *link)
{
    return link->overruns;
}
