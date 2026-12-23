/**
 * @file filter.h
 * @brief Subscription filter rules for the telemetry gateway.
 *
 * A subscriber sends one rule as text, for example
 *
 *     temp > 300 && (hum < 200 || !(batt >= 3300))
 *
 * The gateway compiles it once into a small expression tree and then evaluates the tree
 * against every sample that arrives. Rules come from the network, so the compiler must
 * cope with any byte string: a rule is either compiled or refused with a status code.
 *
 * Grammar (whitespace is ignored between tokens):
 *
 *     or      := and  ( "||" and )*
 *     and     := not  ( "&&" not )*
 *     not     := "!" not | cmp
 *     cmp     := primary ( ("<" | "<=" | ">" | ">=" | "==" | "!=") primary )?
 *     primary := NUMBER | FIELD | "(" or ")"
 *
 * NUMBER is a decimal integer with an optional leading minus sign that fits in int32_t.
 * FIELD is one of: temp, hum, batt, rssi, seq.
 * Every expression has an integer value; comparisons and logic operators yield 0 or 1.
 * A rule matches a sample when its value is non-zero.
 *
 * No dynamic memory: the tree lives inside the caller's filter_t. Stack use is bounded too:
 * the node pool limits the tree, FILTER_MAX_DEPTH limits the nesting of parentheses.
 */
#ifndef GATEWAY_FILTER_H
#define GATEWAY_FILTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** Maximum number of tree nodes one rule may need. */
#define FILTER_MAX_NODES 64

/**
 * Maximum nesting of parentheses in one rule. Each open parenthesis costs one round of the
 * compiler's recursion (about 130 bytes of stack on x86-64 at -O1), so this constant, not
 * the length of the text, bounds the stack the compiler needs: 32 levels stay under 5 KiB.
 */
#define FILTER_MAX_DEPTH 32

/** One telemetry sample, already scaled to integers by the ingest stage. */
typedef struct {
    int32_t temp;   /**< temperature, 0.1 degC  */
    int32_t hum;    /**< relative humidity, 0.1 % */
    int32_t batt;   /**< battery, mV */
    int32_t rssi;   /**< link quality, dBm */
    int32_t seq;    /**< sequence number */
} sample_t;

typedef enum {
    FILTER_OK = 0,
    FILTER_ERR_SYNTAX,         /**< text does not follow the grammar */
    FILTER_ERR_UNKNOWN_FIELD,  /**< identifier is not a sample field */
    FILTER_ERR_NUMBER,         /**< literal does not fit in int32_t */
    FILTER_ERR_TOO_COMPLEX,    /**< rule needs more than FILTER_MAX_NODES nodes */
    FILTER_ERR_TOO_DEEP        /**< parentheses nested deeper than FILTER_MAX_DEPTH */
} filter_status_t;

typedef enum {
    NODE_NUMBER,
    NODE_FIELD,
    NODE_NOT,
    NODE_AND,
    NODE_OR,
    NODE_LT,
    NODE_LE,
    NODE_GT,
    NODE_GE,
    NODE_EQ,
    NODE_NE
} node_kind_t;

typedef struct {
    uint8_t kind;      /**< node_kind_t */
    int8_t  left;      /**< child index, -1 when unused */
    int8_t  right;     /**< child index, -1 when unused */
    int32_t value;     /**< NODE_NUMBER: literal; NODE_FIELD: field index */
} filter_node_t;

/** A compiled rule. Treat as opaque; valid only after filter_compile() returned FILTER_OK. */
typedef struct {
    filter_node_t nodes[FILTER_MAX_NODES];
    int           count;   /**< nodes in use */
    int           root;    /**< index of the root node, -1 when empty */
} filter_t;

/**
 * Compile @p text into @p out.
 *
 * @param out      receives the compiled rule; left empty (never matching) on failure
 * @param text     NUL-terminated rule text; may be arbitrarily long
 * @param err_pos  when not NULL and the result is not FILTER_OK: byte offset in @p text
 *                 where the problem was noticed
 * @return FILTER_OK or the reason the rule was refused
 */
filter_status_t filter_compile(filter_t *out, const char *text, size_t *err_pos);

/** Evaluate a compiled rule against one sample. An empty filter matches nothing. */
bool filter_match(const filter_t *f, const sample_t *s);

/** Human-readable name of a status code (never NULL). */
const char *filter_status_str(filter_status_t st);

#endif /* GATEWAY_FILTER_H */
