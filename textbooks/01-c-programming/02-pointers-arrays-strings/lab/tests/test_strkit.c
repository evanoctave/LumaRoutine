/*
 * test_strkit.c - acceptance tests for Lab 1.02. You should not need to edit this file.
 *
 * Inputs that the specification calls "not NUL-terminated" are placed in arrays that are
 * exactly as long as the text. Under `make SAN=1 test` a read of one byte too many is an
 * AddressSanitizer report, so run the tests that way before you call the lab done.
 */
#include "strkit.h"

#include <string.h>

#include "utest.h"

/* An unterminated char array `name` holding exactly the characters of `text`. */
#define EXACT(name, text)        \
    char name[sizeof(text) - 1]; \
    memcpy(name, text, sizeof(name))

/* ------------------------------------------------------------------------------ sk_copy */

TEST(copy_fits)
{
    char dst[8];

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(3, sk_copy(dst, sizeof dst, "abc"));
    EXPECT_EQ_STR("abc", dst);
    EXPECT_EQ_INT('#', dst[4]); /* no padding after the terminator */
    EXPECT_EQ_INT('#', dst[7]);
}

TEST(copy_exact_fit_uses_the_last_byte_for_the_terminator)
{
    char dst[8];

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(7, sk_copy(dst, sizeof dst, "1234567"));
    EXPECT_EQ_STR("1234567", dst);
    EXPECT_EQ_INT('\0', dst[7]);
}

TEST(copy_truncates_terminates_and_reports_full_length)
{
    char dst[8];

    memset(dst, '#', sizeof dst);
    size_t r = sk_copy(dst, sizeof dst, "12345678"); /* one too long */
    EXPECT_EQ_UINT(8, r);
    EXPECT_TRUE(r >= sizeof dst);
    EXPECT_EQ_INT('\0', dst[7]);
    EXPECT_EQ_MEM("1234567", dst, 8);

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(26, sk_copy(dst, sizeof dst, "abcdefghijklmnopqrstuvwxyz"));
    EXPECT_EQ_MEM("abcdefg", dst, 8);
}

TEST(copy_respects_a_size_smaller_than_the_array)
{
    char dst[8];

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(5, sk_copy(dst, 4, "hello"));
    EXPECT_EQ_MEM("hel\0####", dst, 8);

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(5, sk_copy(dst, 1, "hello"));
    EXPECT_EQ_MEM("\0#######", dst, 8);
}

TEST(copy_with_size_zero_writes_nothing)
{
    char dst[4];

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(5, sk_copy(dst, 0, "hello"));
    EXPECT_EQ_MEM("####", dst, 4);
    EXPECT_EQ_UINT(5, sk_copy(NULL, 0, "hello"));
}

TEST(copy_empty_source)
{
    char dst[4];

    memset(dst, '#', sizeof dst);
    EXPECT_EQ_UINT(0, sk_copy(dst, sizeof dst, ""));
    EXPECT_EQ_MEM("\0###", dst, 4);
}

/* ------------------------------------------------------------------------- sk_parse_u32 */

static sk_status_t parse(const char *text, size_t len, uint32_t *out)
{
    /* Copy into an exactly-sized block so that an overread is detectable. */
    char   block[64];
    char  *exact = block + (sizeof block - len);

    if (len > 0) {
        memcpy(exact, text, len);
    }
    return sk_parse_u32(len > 0 ? exact : block + sizeof block, len, out);
}
#define PARSE(text, out) parse((text), sizeof(text) - 1, (out))

TEST(parse_decimal)
{
    uint32_t v = 99;

    EXPECT_EQ_INT(SK_OK, PARSE("0", &v));
    EXPECT_EQ_UINT(0, v);
    EXPECT_EQ_INT(SK_OK, PARSE("7", &v));
    EXPECT_EQ_UINT(7, v);
    EXPECT_EQ_INT(SK_OK, PARSE("115200", &v));
    EXPECT_EQ_UINT(115200, v);
    EXPECT_EQ_INT(SK_OK, PARSE("007", &v));
    EXPECT_EQ_UINT(7, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0000000000000000000012", &v)); /* long but small */
    EXPECT_EQ_UINT(12, v);
}

TEST(parse_hex)
{
    uint32_t v = 99;

    EXPECT_EQ_INT(SK_OK, PARSE("0x0", &v));
    EXPECT_EQ_UINT(0, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0x1f", &v));
    EXPECT_EQ_UINT(0x1f, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0X1F", &v));
    EXPECT_EQ_UINT(0x1f, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0xDeadBeef", &v));
    EXPECT_EQ_UINT(0xDEADBEEFu, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0x00000000000000000ab", &v));
    EXPECT_EQ_UINT(0xab, v);
}

TEST(parse_limits)
{
    uint32_t v = 99;

    EXPECT_EQ_INT(SK_OK, PARSE("4294967295", &v));
    EXPECT_EQ_UINT(UINT32_MAX, v);
    EXPECT_EQ_INT(SK_OK, PARSE("0xFFFFFFFF", &v));
    EXPECT_EQ_UINT(UINT32_MAX, v);

    v = 99;
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("4294967296", &v));
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("4294967300", &v));
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("9999999999", &v));
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("0x100000000", &v));
    /* Large enough to wrap a 64-bit accumulator too. */
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("99999999999999999999999999", &v));
    EXPECT_EQ_INT(SK_ERR_RANGE, PARSE("0xFFFFFFFFFFFFFFFFFFFF", &v));
    EXPECT_EQ_UINT(99, v); /* untouched by every failure */
}

TEST(parse_rejects_malformed_text)
{
    uint32_t v = 99;

    EXPECT_EQ_INT(SK_ERR_EMPTY, PARSE("", &v));
    EXPECT_EQ_INT(SK_ERR_EMPTY, PARSE("0x", &v));
    EXPECT_EQ_INT(SK_ERR_EMPTY, PARSE("0X", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("12a", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("a12", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("-1", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("+1", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE(" 1", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("1 ", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("1\n", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("x10", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("0x1G", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("0xx1", &v));
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("1f", &v)); /* hex digits need the 0x prefix */
    EXPECT_EQ_INT(SK_ERR_CHAR, PARSE("12\0" "34", &v)); /* embedded NUL is not a digit */
    EXPECT_EQ_UINT(99, v);
}

TEST(parse_uses_len_not_a_terminator)
{
    /* The digits continue in memory after the part we ask for. */
    static const char run[] = "123456";
    uint32_t          v     = 0;

    EXPECT_EQ_INT(SK_OK, sk_parse_u32(run, 3, &v));
    EXPECT_EQ_UINT(123, v);
    EXPECT_EQ_INT(SK_OK, sk_parse_u32(run + 2, 2, &v));
    EXPECT_EQ_UINT(34, v);
}

TEST(parse_checks_arguments)
{
    uint32_t v = 99;

    EXPECT_EQ_INT(SK_ERR_ARG, sk_parse_u32("1", 1, NULL));
    EXPECT_EQ_INT(SK_ERR_ARG, sk_parse_u32(NULL, 3, &v));
    EXPECT_EQ_INT(SK_ERR_EMPTY, sk_parse_u32(NULL, 0, &v));
    EXPECT_EQ_UINT(99, v);
}

/* ---------------------------------------------------------------------------- sk_lookup */

static const char *const commands[] = {"on", "off", "one", "status", "", "on"};
#define N_COMMANDS (sizeof commands / sizeof commands[0])

TEST(lookup_finds_exact_matches_only)
{
    EXACT(on, "on");
    EXACT(off, "off");
    EXACT(one, "one");
    EXACT(status, "status");

    EXPECT_EQ_INT(0, sk_lookup(commands, N_COMMANDS, on, sizeof on)); /* first of two */
    EXPECT_EQ_INT(1, sk_lookup(commands, N_COMMANDS, off, sizeof off));
    EXPECT_EQ_INT(2, sk_lookup(commands, N_COMMANDS, one, sizeof one));
    EXPECT_EQ_INT(3, sk_lookup(commands, N_COMMANDS, status, sizeof status));
}

TEST(lookup_rejects_prefixes_in_both_directions)
{
    EXACT(o, "o");           /* a prefix of "on", "off", "one" */
    EXACT(onex, "onex");     /* "one" is a prefix of it        */
    EXACT(stat, "stat");
    EXACT(statuses, "statuses");
    EXACT(upper, "ON");

    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, o, sizeof o));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, onex, sizeof onex));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, stat, sizeof stat));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, statuses, sizeof statuses));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, upper, sizeof upper));
}

TEST(lookup_uses_len_not_a_terminator)
{
    static const char text[] = "status=ok";

    EXPECT_EQ_INT(3, sk_lookup(commands, N_COMMANDS, text, 6));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, text, 9));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, text, 5));
}

TEST(lookup_edge_cases)
{
    EXACT(on, "on");
    EXACT(nul, "on\0");

    EXPECT_EQ_INT(4, sk_lookup(commands, N_COMMANDS, on, 0)); /* empty text matches "" */
    EXPECT_EQ_INT(4, sk_lookup(commands, N_COMMANDS, NULL, 0));
    EXPECT_EQ_INT(-1, sk_lookup(commands, 4, on, 0)); /* "" is outside the first 4 */
    EXPECT_EQ_INT(-1, sk_lookup(commands, 0, on, sizeof on));
    EXPECT_EQ_INT(-1, sk_lookup(NULL, 0, on, sizeof on));
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, NULL, 2));
    /* Three characters 'o','n','\0' are not the two-character string "on". */
    EXPECT_EQ_INT(-1, sk_lookup(commands, N_COMMANDS, nul, sizeof nul));
}

/* ------------------------------------------------------------------------ sk_split_args */

#define CAP 6

/* Run sk_split_args on a private, exactly-sized, writable copy of `text`. The copy sits
 * at the end of `store` so that writing past the terminator is an ASan report, and guard
 * bytes in front of it catch a write before the start. */
struct split {
    char        store[96];
    char       *line;
    char       *argv[CAP];
    size_t      argc;
    sk_status_t st;
};

static void split(struct split *sp, const char *text, size_t cap)
{
    size_t size = strlen(text) + 1;

    memset(sp->store, '#', sizeof sp->store);
    sp->line = sp->store + (sizeof sp->store - size);
    memcpy(sp->line, text, size);
    for (size_t i = 0; i < CAP; i++) {
        sp->argv[i] = sp->store; /* a non-NULL marker */
    }
    sp->argc = 777;
    sp->st   = sk_split_args(sp->line, sp->argv, cap, &sp->argc);
}

static int guard_intact(const struct split *sp)
{
    for (const char *p = sp->store; p != sp->line; p++) {
        if (*p != '#') {
            return 0;
        }
    }
    return 1;
}

TEST(split_plain_words)
{
    struct split sp;

    split(&sp, "set led 3", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(3, sp.argc);
    EXPECT_EQ_STR("set", sp.argv[0]);
    EXPECT_EQ_STR("led", sp.argv[1]);
    EXPECT_EQ_STR("3", sp.argv[2]);
    EXPECT_NULL(sp.argv[3]);
    EXPECT_TRUE(guard_intact(&sp));
}

TEST(split_arguments_point_into_the_line)
{
    struct split sp;

    split(&sp, "get temp", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(2, sp.argc);
    EXPECT_EQ_PTR(sp.line, sp.argv[0]);
    EXPECT_TRUE(sp.argv[1] > sp.line && sp.argv[1] < sp.line + strlen("get temp"));
    EXPECT_EQ_STR("temp", sp.argv[1]);
}

TEST(split_collapses_runs_of_blanks_and_ignores_them_at_the_ends)
{
    struct split sp;

    split(&sp, "  \t get \t\t temp  \r\n", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(2, sp.argc);
    EXPECT_EQ_STR("get", sp.argv[0]);
    EXPECT_EQ_STR("temp", sp.argv[1]);
    EXPECT_NULL(sp.argv[2]);
    EXPECT_TRUE(guard_intact(&sp));
}

TEST(split_empty_and_blank_lines_have_no_arguments)
{
    struct split sp;

    split(&sp, "", CAP);
    EXPECT_EQ_INT(SK_OK, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);

    split(&sp, " \t \r\n", CAP);
    EXPECT_EQ_INT(SK_OK, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);
    EXPECT_TRUE(guard_intact(&sp));
}

TEST(split_single_character_arguments)
{
    struct split sp;

    split(&sp, "a b c", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(3, sp.argc);
    EXPECT_EQ_STR("a", sp.argv[0]);
    EXPECT_EQ_STR("b", sp.argv[1]);
    EXPECT_EQ_STR("c", sp.argv[2]);
}

TEST(split_quotes_keep_blanks_and_are_removed)
{
    struct split sp;

    split(&sp, "say \"hello  world\" now", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(3, sp.argc);
    EXPECT_EQ_STR("say", sp.argv[0]);
    EXPECT_EQ_STR("hello  world", sp.argv[1]);
    EXPECT_EQ_STR("now", sp.argv[2]);
    EXPECT_NULL(sp.argv[3]);
    EXPECT_TRUE(guard_intact(&sp));
}

TEST(split_quoted_and_unquoted_text_join)
{
    struct split sp;

    split(&sp, "a\"b c\"d  name=\"rack B\"  \"x\"\"y\"", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(3, sp.argc);
    EXPECT_EQ_STR("ab cd", sp.argv[0]);
    EXPECT_EQ_STR("name=rack B", sp.argv[1]);
    EXPECT_EQ_STR("xy", sp.argv[2]);
}

TEST(split_empty_quotes_make_an_empty_argument)
{
    struct split sp;

    split(&sp, "set name \"\"", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(3, sp.argc);
    EXPECT_EQ_STR("", sp.argv[2]);

    split(&sp, "\"\" \"\"", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(2, sp.argc);
    EXPECT_EQ_STR("", sp.argv[0]);
    EXPECT_EQ_STR("", sp.argv[1]);
    EXPECT_NULL(sp.argv[2]);
}

TEST(split_unterminated_quote_is_an_error)
{
    struct split sp;

    split(&sp, "say \"hello world", CAP);
    EXPECT_EQ_INT(SK_ERR_QUOTE, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);

    split(&sp, "\"", CAP);
    EXPECT_EQ_INT(SK_ERR_QUOTE, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);

    split(&sp, "a \"b\" \"", CAP);
    EXPECT_EQ_INT(SK_ERR_QUOTE, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);
    EXPECT_TRUE(guard_intact(&sp));
}

TEST(split_fills_argv_up_to_capacity_minus_one)
{
    struct split sp;

    split(&sp, "1 2 3 4 5", CAP); /* 5 arguments + NULL = 6 slots: fits exactly */
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(5, sp.argc);
    EXPECT_EQ_STR("5", sp.argv[4]);
    EXPECT_NULL(sp.argv[5]);

    split(&sp, "1 2 3 4 5 6", CAP); /* one too many */
    EXPECT_EQ_INT(SK_ERR_TOO_MANY, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);
}

TEST(split_never_writes_beyond_the_stated_capacity)
{
    struct split sp;

    split(&sp, "1 2 3 4", 3); /* only argv[0..2] may be touched */
    EXPECT_EQ_INT(SK_ERR_TOO_MANY, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);
    EXPECT_EQ_PTR(sp.store, sp.argv[3]);
    EXPECT_EQ_PTR(sp.store, sp.argv[4]);
    EXPECT_EQ_PTR(sp.store, sp.argv[5]);

    split(&sp, "1 2", 3);
    ASSERT_EQ_INT(SK_OK, sp.st);
    EXPECT_EQ_UINT(2, sp.argc);
    EXPECT_NULL(sp.argv[2]);
    EXPECT_EQ_PTR(sp.store, sp.argv[3]);

    split(&sp, "", 1); /* room for the NULL only */
    EXPECT_EQ_INT(SK_OK, sp.st);
    EXPECT_EQ_UINT(0, sp.argc);
    EXPECT_NULL(sp.argv[0]);
    EXPECT_EQ_PTR(sp.store, sp.argv[1]);

    split(&sp, "x", 1);
    EXPECT_EQ_INT(SK_ERR_TOO_MANY, sp.st);
    EXPECT_EQ_PTR(sp.store, sp.argv[1]);
}

TEST(split_checks_arguments)
{
    char   line[] = "a b";
    char  *argv[CAP];
    size_t argc = 777;

    EXPECT_EQ_INT(SK_ERR_ARG, sk_split_args(NULL, argv, CAP, &argc));
    EXPECT_EQ_INT(SK_ERR_ARG, sk_split_args(line, NULL, CAP, &argc));
    EXPECT_EQ_INT(SK_ERR_ARG, sk_split_args(line, argv, 0, &argc));
    EXPECT_EQ_INT(SK_ERR_ARG, sk_split_args(line, argv, CAP, NULL));
    EXPECT_EQ_STR("a b", line); /* untouched when the arguments are rejected */
}

TEST(split_result_feeds_the_other_functions)
{
    /* The four functions working together, the way a debug console would use them. */
    static const char *const verbs[] = {"get", "set", "reset"};
    struct split             sp;
    uint32_t                 value = 0;
    char                     name[8];

    split(&sp, "set  baud 0x1C200 \"bench rack\"", CAP);
    ASSERT_EQ_INT(SK_OK, sp.st);
    ASSERT_EQ_UINT(4, sp.argc);
    EXPECT_EQ_INT(1, sk_lookup(verbs, 3, sp.argv[0], strlen(sp.argv[0])));
    EXPECT_EQ_INT(SK_OK, sk_parse_u32(sp.argv[2], strlen(sp.argv[2]), &value));
    EXPECT_EQ_UINT(115200, value);
    EXPECT_EQ_UINT(10, sk_copy(name, sizeof name, sp.argv[3]));
    EXPECT_EQ_STR("bench r", name);
}

int main(void)
{
    RUN_TEST(copy_fits);
    RUN_TEST(copy_exact_fit_uses_the_last_byte_for_the_terminator);
    RUN_TEST(copy_truncates_terminates_and_reports_full_length);
    RUN_TEST(copy_respects_a_size_smaller_than_the_array);
    RUN_TEST(copy_with_size_zero_writes_nothing);
    RUN_TEST(copy_empty_source);

    RUN_TEST(parse_decimal);
    RUN_TEST(parse_hex);
    RUN_TEST(parse_limits);
    RUN_TEST(parse_rejects_malformed_text);
    RUN_TEST(parse_uses_len_not_a_terminator);
    RUN_TEST(parse_checks_arguments);

    RUN_TEST(lookup_finds_exact_matches_only);
    RUN_TEST(lookup_rejects_prefixes_in_both_directions);
    RUN_TEST(lookup_uses_len_not_a_terminator);
    RUN_TEST(lookup_edge_cases);

    RUN_TEST(split_plain_words);
    RUN_TEST(split_arguments_point_into_the_line);
    RUN_TEST(split_collapses_runs_of_blanks_and_ignores_them_at_the_ends);
    RUN_TEST(split_empty_and_blank_lines_have_no_arguments);
    RUN_TEST(split_single_character_arguments);
    RUN_TEST(split_quotes_keep_blanks_and_are_removed);
    RUN_TEST(split_quoted_and_unquoted_text_join);
    RUN_TEST(split_empty_quotes_make_an_empty_argument);
    RUN_TEST(split_unterminated_quote_is_an_error);
    RUN_TEST(split_fills_argv_up_to_capacity_minus_one);
    RUN_TEST(split_never_writes_beyond_the_stated_capacity);
    RUN_TEST(split_checks_arguments);
    RUN_TEST(split_result_feeds_the_other_functions);
    return UTEST_REPORT();
}
