/**
 * @file link.h
 * @brief Command link: turns received lines into a queue of commands for the control loop.
 *
 * The UART receive task calls link_receive_line() for every complete line. The control loop
 * calls link_next_command() once per cycle and applies what it gets. The queue is bounded:
 * when the control loop falls behind, the oldest pending command is discarded (a newer
 * setpoint always supersedes an older one).
 */
#ifndef KILN_LINK_H
#define KILN_LINK_H

#include <stddef.h>

#include "cmd.h"

typedef struct cmd_link cmd_link_t;

/** Create a link whose queue holds at most @p queue_depth commands. NULL on failure. */
cmd_link_t *link_create(size_t queue_depth);

/** Destroy the link and every command still queued. link_destroy(NULL) does nothing. */
void link_destroy(cmd_link_t *link);

/**
 * Feed one received line. A valid command is queued; anything else is counted and dropped.
 * @return the status cmd_parse() gave for the line.
 */
cmd_status_t link_receive_line(cmd_link_t *link, const char *line);

/**
 * Take the oldest pending command.
 * @return the command (the caller must cmd_free() it), or NULL when the queue is empty.
 */
kiln_cmd_t *link_next_command(cmd_link_t *link);

/** Commands waiting in the queue. */
size_t link_pending(const cmd_link_t *link);

/** How many lines ended with @p status since the link was created. */
unsigned long link_count(const cmd_link_t *link, cmd_status_t status);

/** Commands discarded because the queue was full. */
unsigned long link_overruns(const cmd_link_t *link);

#endif /* KILN_LINK_H */
