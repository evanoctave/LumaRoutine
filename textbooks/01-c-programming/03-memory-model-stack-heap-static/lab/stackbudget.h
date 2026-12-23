/**
 * @file stackbudget.h
 * @brief Static worst-case stack depth from per-function frame sizes and a call graph.
 *
 * Input 1: frame sizes, as the compiler reports them with -fstack-usage (one line per
 *          function in a .su file).
 * Input 2: who calls whom, added edge by edge.
 * Output:  the largest sum of frame sizes along any call path that starts at an entry
 *          function, or a reason why no finite bound exists.
 *
 * Everything lives in a caller-provided, fixed-size sb_graph_t: no heap, no globals, no
 * variable-length arrays. The module is meant to be usable in firmware tooling and to have
 * a stack requirement of its own that you can state.
 *
 * This header is the contract. Do not change it; implement it in stackbudget.c.
 */
#ifndef STACKBUDGET_H
#define STACKBUDGET_H

#include <stddef.h>
#include <stdint.h>

#define SB_MAX_FUNCS 32u /**< capacity of the function table                     */
#define SB_MAX_EDGES 64u /**< capacity of the call table                         */
#define SB_NAME_MAX 32u  /**< bytes per stored name, including the terminator    */

/** The third column of a .su line. */
typedef enum {
    SB_STATIC = 0,         /**< "static": the frame size is a compile-time constant        */
    SB_DYNAMIC = 1,        /**< "dynamic": VLA or alloca, no bound known                   */
    SB_DYNAMIC_BOUNDED = 2 /**< "dynamic,bounded": varies, but never more than the number  */
} sb_kind_t;

typedef enum {
    SB_OK = 0,
    SB_ERR_ARG = -1,       /**< NULL pointer, empty name, or name too long to store       */
    SB_ERR_FULL = -2,      /**< function or call table is full                             */
    SB_ERR_DUPLICATE = -3, /**< a function with this name is already in the table          */
    SB_ERR_UNKNOWN = -4,   /**< a name that is not in the function table                   */
    SB_ERR_PARSE = -5,     /**< the line is not a valid .su line                           */
    SB_ERR_RECURSION = -6, /**< a call cycle is reachable from the entry function          */
    SB_ERR_UNBOUNDED = -7  /**< a function of kind SB_DYNAMIC is reachable from the entry  */
} sb_status_t;

typedef struct {
    char name[SB_NAME_MAX];
    uint32_t frame_bytes;
    sb_kind_t kind;
} sb_func_t;

typedef struct {
    uint8_t caller; /**< index into funcs[] */
    uint8_t callee; /**< index into funcs[] */
} sb_edge_t;

typedef struct {
    sb_func_t funcs[SB_MAX_FUNCS];
    size_t func_count;
    sb_edge_t edges[SB_MAX_EDGES];
    size_t edge_count;
} sb_graph_t;

/** Make @p g an empty graph. NULL: no effect. */
void sb_init(sb_graph_t *g);

/**
 * Add a function.
 * @return SB_OK; SB_ERR_ARG (NULL @p g or @p name, empty name, or strlen(name) >=
 *         SB_NAME_MAX); SB_ERR_DUPLICATE; SB_ERR_FULL. The graph is unchanged on error.
 */
sb_status_t sb_add_function(sb_graph_t *g, const char *name, uint32_t frame_bytes,
                            sb_kind_t kind);

/**
 * Record that @p caller calls @p callee (a function may call itself).
 * Adding the same call twice is allowed and has no additional effect.
 * @return SB_OK; SB_ERR_ARG (NULL argument); SB_ERR_UNKNOWN (either name is not in the
 *         table); SB_ERR_FULL. The graph is unchanged on error.
 */
sb_status_t sb_add_call(sb_graph_t *g, const char *caller, const char *callee);

/**
 * Parse one line of a .su file. Both layouts below are accepted (<TAB> is one '\t'):
 *
 *     file.c:LINE:COLUMN:function<TAB>BYTES<TAB>QUALIFIER      (gcc)
 *     file.c:LINE:function<TAB>BYTES<TAB>QUALIFIER             (clang)
 *
 * The function name is the text between the last ':' that precedes the first TAB and that
 * TAB; it must not be empty, and a line with no ':' before its first TAB is not a .su line.
 * BYTES is one or more decimal digits and must fit in uint32_t. QUALIFIER is exactly
 * "static", "dynamic" or "dynamic,bounded", optionally followed by one '\n' or "\r\n".
 *
 * @return SB_OK and *name, *bytes, *kind filled in; SB_ERR_ARG (NULL argument, or the
 *         name does not fit in @p name_cap bytes including its terminator); SB_ERR_PARSE
 *         for anything else. On error the outputs are unspecified.
 */
sb_status_t sb_parse_su_line(const char *line, char *name, size_t name_cap, uint32_t *bytes,
                             sb_kind_t *kind);

/**
 * Worst-case stack depth of @p entry: its own frame plus the worst case over its callees.
 *
 * Only functions reachable from @p entry matter. A reachable call cycle gives
 * SB_ERR_RECURSION and a reachable SB_DYNAMIC function gives SB_ERR_UNBOUNDED (if both
 * are reachable, either code may be returned). SB_DYNAMIC_BOUNDED counts with its stated
 * size. The sum saturates at UINT32_MAX instead of wrapping.
 *
 * @return SB_OK and *bytes_out set; SB_ERR_ARG (NULL argument); SB_ERR_UNKNOWN (@p entry
 *         is not in the table); SB_ERR_RECURSION; SB_ERR_UNBOUNDED. *bytes_out is only
 *         written on SB_OK.
 */
sb_status_t sb_worst_case(const sb_graph_t *g, const char *entry, uint32_t *bytes_out);

#endif /* STACKBUDGET_H */
