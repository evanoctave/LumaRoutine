/* Subscription filter rules: tokenizer, recursive-descent compiler, evaluator.
 * See include/filter.h for the grammar. */
#include "filter.h"

#include <limits.h>
#include <string.h>

/* ---------------------------------------------------------------- tokenizer */

typedef enum {
    TOK_END,
    TOK_NUMBER,
    TOK_FIELD,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_NOT,
    TOK_AND,
    TOK_OR,
    TOK_LT,
    TOK_LE,
    TOK_GT,
    TOK_GE,
    TOK_EQ,
    TOK_NE,
    TOK_BAD
} tok_kind_t;

typedef struct {
    tok_kind_t kind;
    int32_t    value;   /* TOK_NUMBER: literal, TOK_FIELD: field index */
    size_t     pos;     /* offset of the first character of the token */
} token_t;

typedef struct {
    const char     *src;
    size_t          pos;      /* next unread character */
    token_t         tok;      /* current (look-ahead) token */
    int             depth;    /* parentheses currently open */
    filter_t       *out;
    filter_status_t status;   /* first error, FILTER_OK while none */
    size_t          err_pos;
} parser_t;

static const char *const k_fields[] = { "temp", "hum", "batt", "rssi", "seq" };
#define FIELD_COUNT ((int)(sizeof k_fields / sizeof k_fields[0]))

static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

/* Record the first error only: later ones are consequences of it. */
static int fail(parser_t *p, filter_status_t st, size_t pos)
{
    if (p->status == FILTER_OK) {
        p->status = st;
        p->err_pos = pos;
    }
    return -1;
}

static void lex_number(parser_t *p, bool negative)
{
    /* Accumulate as a negative number so that INT32_MIN is representable. */
    int64_t acc = 0;
    size_t  start = p->tok.pos;
    while (is_digit(p->src[p->pos])) {
        acc = acc * 10 - (p->src[p->pos] - '0');
        if (acc < (int64_t)INT32_MIN) {
            p->tok.kind = TOK_BAD;
            (void)fail(p, FILTER_ERR_NUMBER, start);
            return;
        }
        p->pos++;
    }
    if (!negative) {
        if (acc == (int64_t)INT32_MIN) {
            p->tok.kind = TOK_BAD;
            (void)fail(p, FILTER_ERR_NUMBER, start);
            return;
        }
        acc = -acc;
    }
    p->tok.kind = TOK_NUMBER;
    p->tok.value = (int32_t)acc;
}

static void lex_field(parser_t *p)
{
    size_t start = p->pos;
    while (is_alpha(p->src[p->pos]) || is_digit(p->src[p->pos])) {
        p->pos++;
    }
    size_t len = p->pos - start;
    for (int i = 0; i < FIELD_COUNT; i++) {
        if (strlen(k_fields[i]) == len && memcmp(k_fields[i], p->src + start, len) == 0) {
            p->tok.kind = TOK_FIELD;
            p->tok.value = i;
            return;
        }
    }
    p->tok.kind = TOK_BAD;
    (void)fail(p, FILTER_ERR_UNKNOWN_FIELD, start);
}

/* Advance to the next token. Sets TOK_BAD (and the parser status) on a lexical error. */
static void next_token(parser_t *p)
{
    while (is_space(p->src[p->pos])) {
        p->pos++;
    }
    char c = p->src[p->pos];
    char d = (c != '\0') ? p->src[p->pos + 1] : '\0';
    p->tok.pos = p->pos;
    p->tok.value = 0;

    if (c == '\0') { p->tok.kind = TOK_END; return; }
    if (is_digit(c)) { lex_number(p, false); return; }
    if (c == '-' && is_digit(d)) { p->pos++; lex_number(p, true); return; }
    if (is_alpha(c)) { lex_field(p); return; }

    switch (c) {
    case '(': p->tok.kind = TOK_LPAREN; p->pos += 1; return;
    case ')': p->tok.kind = TOK_RPAREN; p->pos += 1; return;
    case '&': if (d == '&') { p->tok.kind = TOK_AND; p->pos += 2; return; } break;
    case '|': if (d == '|') { p->tok.kind = TOK_OR;  p->pos += 2; return; } break;
    case '<':
        if (d == '=') { p->tok.kind = TOK_LE; p->pos += 2; } else { p->tok.kind = TOK_LT; p->pos += 1; }
        return;
    case '>':
        if (d == '=') { p->tok.kind = TOK_GE; p->pos += 2; } else { p->tok.kind = TOK_GT; p->pos += 1; }
        return;
    case '=': if (d == '=') { p->tok.kind = TOK_EQ; p->pos += 2; return; } break;
    case '!':
        if (d == '=') { p->tok.kind = TOK_NE; p->pos += 2; } else { p->tok.kind = TOK_NOT; p->pos += 1; }
        return;
    default: break;
    }
    p->tok.kind = TOK_BAD;
    (void)fail(p, FILTER_ERR_SYNTAX, p->pos);
}

/* ------------------------------------------------------------------- parser */

/* Take a node from the pool; -1 (and FILTER_ERR_TOO_COMPLEX) when the pool is exhausted. */
static int node_new(parser_t *p, node_kind_t kind, int32_t value)
{
    filter_t *f = p->out;
    if (f->count >= FILTER_MAX_NODES) {
        return fail(p, FILTER_ERR_TOO_COMPLEX, p->tok.pos);
    }
    int idx = f->count++;
    f->nodes[idx].kind = (uint8_t)kind;
    f->nodes[idx].left = -1;
    f->nodes[idx].right = -1;
    f->nodes[idx].value = value;
    return idx;
}

static int node_binary(parser_t *p, node_kind_t kind, int left, int right)
{
    int idx = node_new(p, kind, 0);
    if (idx >= 0) {
        p->out->nodes[idx].left = (int8_t)left;
        p->out->nodes[idx].right = (int8_t)right;
    }
    return idx;
}

static int parse_or(parser_t *p);

static int parse_primary(parser_t *p)
{
    switch (p->tok.kind) {
    case TOK_NUMBER: {
        int idx = node_new(p, NODE_NUMBER, p->tok.value);
        next_token(p);
        return idx;
    }
    case TOK_FIELD: {
        int idx = node_new(p, NODE_FIELD, p->tok.value);
        next_token(p);
        return idx;
    }
    case TOK_LPAREN: {
        size_t open_pos = p->tok.pos;
        /* A parenthesis is the one construct that recurses without taking a node from the
         * pool, so the pool does not limit it. The text comes from the network: without
         * this check the recursion depth, and with it the stack, is chosen by the sender. */
        if (p->depth >= FILTER_MAX_DEPTH) {
            return fail(p, FILTER_ERR_TOO_DEEP, open_pos);
        }
        p->depth++;
        next_token(p);
        int inner = parse_or(p);
        p->depth--;
        if (inner < 0) {
            return -1;
        }
        if (p->tok.kind != TOK_RPAREN) {
            return fail(p, FILTER_ERR_SYNTAX, open_pos);
        }
        next_token(p);
        return inner;
    }
    default:
        return fail(p, FILTER_ERR_SYNTAX, p->tok.pos);
    }
}

static bool relop_kind(tok_kind_t t, node_kind_t *out)
{
    switch (t) {
    case TOK_LT: *out = NODE_LT; return true;
    case TOK_LE: *out = NODE_LE; return true;
    case TOK_GT: *out = NODE_GT; return true;
    case TOK_GE: *out = NODE_GE; return true;
    case TOK_EQ: *out = NODE_EQ; return true;
    case TOK_NE: *out = NODE_NE; return true;
    default: return false;
    }
}

static int parse_cmp(parser_t *p)
{
    int left = parse_primary(p);
    if (left < 0) {
        return -1;
    }
    node_kind_t kind;
    if (!relop_kind(p->tok.kind, &kind)) {
        return left;
    }
    next_token(p);
    int right = parse_primary(p);
    if (right < 0) {
        return -1;
    }
    return node_binary(p, kind, left, right);
}

static int parse_not(parser_t *p)
{
    if (p->tok.kind != TOK_NOT) {
        return parse_cmp(p);
    }
    /* Reserve the node first: a run of '!' is then limited by the node pool. */
    int idx = node_new(p, NODE_NOT, 0);
    if (idx < 0) {
        return -1;
    }
    next_token(p);
    int operand = parse_not(p);
    if (operand < 0) {
        return -1;
    }
    p->out->nodes[idx].left = (int8_t)operand;
    return idx;
}

static int parse_and(parser_t *p)
{
    int left = parse_not(p);
    while (left >= 0 && p->tok.kind == TOK_AND) {
        next_token(p);
        int right = parse_not(p);
        if (right < 0) {
            return -1;
        }
        left = node_binary(p, NODE_AND, left, right);
    }
    return left;
}

static int parse_or(parser_t *p)
{
    int left = parse_and(p);
    while (left >= 0 && p->tok.kind == TOK_OR) {
        next_token(p);
        int right = parse_and(p);
        if (right < 0) {
            return -1;
        }
        left = node_binary(p, NODE_OR, left, right);
    }
    return left;
}

filter_status_t filter_compile(filter_t *out, const char *text, size_t *err_pos)
{
    parser_t p;
    memset(&p, 0, sizeof p);
    p.src = text;
    p.out = out;
    p.status = FILTER_OK;
    out->count = 0;
    out->root = -1;

    next_token(&p);
    int root = parse_or(&p);
    if (root >= 0 && p.tok.kind != TOK_END) {
        /* Something is left over, e.g. "temp > 1 )" or "temp hum". */
        root = fail(&p, FILTER_ERR_SYNTAX, p.tok.pos);
    }
    if (root < 0 || p.status != FILTER_OK) {
        out->count = 0;
        out->root = -1;
        if (err_pos != NULL) {
            *err_pos = p.err_pos;
        }
        return (p.status != FILTER_OK) ? p.status : FILTER_ERR_SYNTAX;
    }
    out->root = root;
    return FILTER_OK;
}

/* ---------------------------------------------------------------- evaluator */

static int32_t field_value(const sample_t *s, int32_t index)
{
    switch (index) {
    case 0: return s->temp;
    case 1: return s->hum;
    case 2: return s->batt;
    case 3: return s->rssi;
    default: return s->seq;
    }
}

/* The tree has at most FILTER_MAX_NODES nodes, so this recursion is at most that deep. */
static int32_t eval(const filter_t *f, int idx, const sample_t *s)
{
    const filter_node_t *n = &f->nodes[idx];
    switch ((node_kind_t)n->kind) {
    case NODE_NUMBER: return n->value;
    case NODE_FIELD:  return field_value(s, n->value);
    case NODE_NOT:    return eval(f, n->left, s) == 0;
    case NODE_AND:    return eval(f, n->left, s) != 0 && eval(f, n->right, s) != 0;
    case NODE_OR:     return eval(f, n->left, s) != 0 || eval(f, n->right, s) != 0;
    case NODE_LT:     return eval(f, n->left, s) <  eval(f, n->right, s);
    case NODE_LE:     return eval(f, n->left, s) <= eval(f, n->right, s);
    case NODE_GT:     return eval(f, n->left, s) >  eval(f, n->right, s);
    case NODE_GE:     return eval(f, n->left, s) >= eval(f, n->right, s);
    case NODE_EQ:     return eval(f, n->left, s) == eval(f, n->right, s);
    case NODE_NE:     return eval(f, n->left, s) != eval(f, n->right, s);
    default:          return 0;
    }
}

bool filter_match(const filter_t *f, const sample_t *s)
{
    if (f->root < 0 || f->root >= f->count) {
        return false;
    }
    return eval(f, f->root, s) != 0;
}

const char *filter_status_str(filter_status_t st)
{
    switch (st) {
    case FILTER_OK:                return "ok";
    case FILTER_ERR_SYNTAX:        return "syntax error";
    case FILTER_ERR_UNKNOWN_FIELD: return "unknown field";
    case FILTER_ERR_NUMBER:        return "number out of range";
    case FILTER_ERR_TOO_COMPLEX:   return "rule too complex";
    case FILTER_ERR_TOO_DEEP:      return "parentheses nested too deeply";
    default:                       return "unknown status";
    }
}
