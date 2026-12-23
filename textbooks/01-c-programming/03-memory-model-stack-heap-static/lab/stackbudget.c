/*
 * stackbudget.c - LAB SKELETON. Every function below is a stub that compiles but is wrong.
 * Replace each TODO(lab) with your implementation of the contract in stackbudget.h.
 *
 * Constraints (they are checked by review, not by the compiler):
 *   - no malloc, no variable-length arrays, no file-scope or static-local variables;
 *   - the stack your own code needs must have a bound that you can state in bytes.
 */
#include "stackbudget.h"

void sb_init(sb_graph_t *g)
{
    /* TODO(lab) */
    (void)g;
}

sb_status_t sb_add_function(sb_graph_t *g, const char *name, uint32_t frame_bytes,
                            sb_kind_t kind)
{
    /* TODO(lab) */
    (void)g;
    (void)name;
    (void)frame_bytes;
    (void)kind;
    return SB_ERR_ARG;
}

sb_status_t sb_add_call(sb_graph_t *g, const char *caller, const char *callee)
{
    /* TODO(lab) */
    (void)g;
    (void)caller;
    (void)callee;
    return SB_ERR_ARG;
}

sb_status_t sb_parse_su_line(const char *line, char *name, size_t name_cap, uint32_t *bytes,
                             sb_kind_t *kind)
{
    /* TODO(lab) */
    (void)line;
    (void)name;
    (void)name_cap;
    (void)bytes;
    (void)kind;
    return SB_ERR_ARG;
}

sb_status_t sb_worst_case(const sb_graph_t *g, const char *entry, uint32_t *bytes_out)
{
    /* TODO(lab) */
    (void)g;
    (void)entry;
    (void)bytes_out;
    return SB_ERR_ARG;
}
