/*
 * test_kvline.c - unit tests for span.h.
 *
 * Technique used throughout: inputs live in arrays that are EXACTLY as long as the text,
 * with no terminator. Built with `make SAN=1`, any read past the stated length lands in an
 * AddressSanitizer red zone and fails the run, so "never reads past len" is tested rather
 * than assumed.
 */
#include "span.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

/* Declare `name` as an unterminated char array holding the characters of `text`, and a
 * span `name_s` over it. */
#define EXACT(name, text)              \
    char name[sizeof(text) - 1];       \
    memcpy(name, text, sizeof(name));  \
    span_t name##_s = span_make(name, sizeof(name))

static void expect_span(span_t got, const char *want, int line)
{
    if (!span_eq_cstr(got, want)) {
        fprintf(stderr, "    at line %d: got \"%.*s\" (len %zu), want \"%s\"\n", line,
                (int)got.len, got.ptr, got.len, want);
    }
    EXPECT_TRUE(span_eq_cstr(got, want));
}
#define EXPECT_SPAN(got, want) expect_span((got), (want), __LINE__)

TEST(eq_compares_length_and_bytes)
{
    EXACT(a, "baud");
    EXPECT_TRUE(span_eq_cstr(a_s, "baud"));
    EXPECT_FALSE(span_eq_cstr(a_s, "baudrate")); /* span is a prefix of the literal */
    EXPECT_FALSE(span_eq_cstr(a_s, "bau"));      /* literal is a prefix of the span */
    EXPECT_FALSE(span_eq_cstr(a_s, "baux"));
    EXPECT_TRUE(span_eq_cstr(span_make(NULL, 0), ""));
    EXPECT_FALSE(span_eq_cstr(span_make(NULL, 0), "x"));
}

TEST(trim_removes_blanks_at_both_ends_only)
{
    EXACT(a, " \t key name \r");
    EXPECT_SPAN(span_trim(a_s), "key name");
    EXACT(b, "   \t ");
    EXPECT_EQ_UINT(0, span_trim(b_s).len);
    EXACT(c, "x");
    EXPECT_SPAN(span_trim(c_s), "x");
    EXPECT_EQ_UINT(0, span_trim(span_make(NULL, 0)).len);
}

TEST(next_line_handles_lf_crlf_and_missing_final_newline)
{
    EXACT(text, "one\r\ntwo\n\nlast");
    span_t rest = text_s;
    span_t line;

    ASSERT_TRUE(span_next_line(&rest, &line));
    EXPECT_SPAN(line, "one");
    ASSERT_TRUE(span_next_line(&rest, &line));
    EXPECT_SPAN(line, "two");
    ASSERT_TRUE(span_next_line(&rest, &line));
    EXPECT_SPAN(line, "");
    ASSERT_TRUE(span_next_line(&rest, &line));
    EXPECT_SPAN(line, "last");
    EXPECT_FALSE(span_next_line(&rest, &line));
    EXPECT_EQ_UINT(0, rest.len);
    EXPECT_EQ_PTR(text + sizeof text, rest.ptr); /* one past the end, never beyond */
}

TEST(next_line_with_trailing_newline_yields_no_extra_line)
{
    EXACT(text, "only\n");
    span_t rest = text_s;
    span_t line;

    ASSERT_TRUE(span_next_line(&rest, &line));
    EXPECT_SPAN(line, "only");
    EXPECT_FALSE(span_next_line(&rest, &line));
}

TEST(next_token_splits_on_runs_of_blanks)
{
    EXACT(text, "  set\tled   3 ");
    span_t rest = text_s;
    span_t tok;

    ASSERT_TRUE(span_next_token(&rest, &tok));
    EXPECT_SPAN(tok, "set");
    ASSERT_TRUE(span_next_token(&rest, &tok));
    EXPECT_SPAN(tok, "led");
    ASSERT_TRUE(span_next_token(&rest, &tok));
    EXPECT_SPAN(tok, "3");
    EXPECT_FALSE(span_next_token(&rest, &tok));
    EXPECT_FALSE(span_next_token(&rest, &tok)); /* stays exhausted */
}

TEST(cut_splits_at_first_separator)
{
    EXACT(text, "a=b=c");
    span_t before, after;

    ASSERT_TRUE(span_cut(text_s, '=', &before, &after));
    EXPECT_SPAN(before, "a");
    EXPECT_SPAN(after, "b=c");

    EXACT(tail, "key=");
    ASSERT_TRUE(span_cut(tail_s, '=', &before, &after));
    EXPECT_SPAN(before, "key");
    EXPECT_EQ_UINT(0, after.len);

    EXACT(none, "novalue");
    EXPECT_FALSE(span_cut(none_s, '=', &before, &after));
    EXPECT_FALSE(span_cut(span_make(NULL, 0), '=', &before, &after));
}

TEST(copy_fits_exactly_or_leaves_dst_untouched)
{
    EXACT(text, "sensor7");
    char dst[8];

    memset(dst, '#', sizeof dst);
    EXPECT_TRUE(span_copy_cstr(text_s, dst, sizeof dst)); /* 7 chars + NUL = 8 */
    EXPECT_EQ_STR("sensor7", dst);

    memset(dst, '#', sizeof dst);
    EXPECT_FALSE(span_copy_cstr(text_s, dst, 7)); /* one byte short */
    for (size_t i = 0; i < sizeof dst; i++) {
        EXPECT_EQ_INT('#', dst[i]); /* a failed copy writes nothing at all */
    }

    EXPECT_FALSE(span_copy_cstr(text_s, dst, 0));
    EXPECT_TRUE(span_copy_cstr(span_make(NULL, 0), dst, sizeof dst));
    EXPECT_EQ_STR("", dst);
}

TEST(to_long_accepts_whole_numbers_only)
{
    long v = -1;

    EXACT(dec, "115200");
    EXPECT_EQ_INT(NUM_OK, span_to_long(dec_s, 10, &v));
    EXPECT_EQ_INT(115200, v);

    EXACT(neg, "-42");
    EXPECT_EQ_INT(NUM_OK, span_to_long(neg_s, 10, &v));
    EXPECT_EQ_INT(-42, v);

    EXACT(hex, "0x1F");
    EXPECT_EQ_INT(NUM_OK, span_to_long(hex_s, 0, &v));
    EXPECT_EQ_INT(31, v);

    /* The digits are followed in memory by more digits that are NOT part of the span. */
    EXACT(run, "123456");
    EXPECT_EQ_INT(NUM_OK, span_to_long(span_make(run_s.ptr, 3), 10, &v));
    EXPECT_EQ_INT(123, v);
}

TEST(to_long_rejects_everything_else_and_leaves_out_untouched)
{
    long v = 777;

    EXPECT_EQ_INT(NUM_EMPTY, span_to_long(span_make(NULL, 0), 10, &v));
    EXACT(junk, "12ab");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(junk_s, 10, &v));
    EXACT(word, "abc");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(word_s, 10, &v));
    EXACT(lead, " 7");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(lead_s, 10, &v));
    EXACT(trail, "7 ");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(trail_s, 10, &v));
    EXACT(sign, "-");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(sign_s, 10, &v));
    EXACT(nul, "12\0junk");
    EXPECT_EQ_INT(NUM_BAD_CHAR, span_to_long(nul_s, 10, &v));
    EXACT(big, "99999999999999999999999");
    EXPECT_EQ_INT(NUM_RANGE, span_to_long(big_s, 10, &v));

    char long_text[200];
    memset(long_text, '1', sizeof long_text);
    EXPECT_EQ_INT(NUM_TOO_LONG, span_to_long(span_make(long_text, sizeof long_text), 10, &v));

    EXPECT_EQ_INT(777, v);
}

TEST(to_long_handles_the_limits_of_long)
{
    char text[40];
    long v = 0;
    int  n = snprintf(text, sizeof text, "%ld", LONG_MAX);

    ASSERT_TRUE(n > 0 && (size_t)n < sizeof text);
    EXPECT_EQ_INT(NUM_OK, span_to_long(span_make(text, (size_t)n), 10, &v));
    EXPECT_TRUE(v == LONG_MAX);

    n = snprintf(text, sizeof text, "%ld", LONG_MIN);
    ASSERT_TRUE(n > 0 && (size_t)n < sizeof text);
    EXPECT_EQ_INT(NUM_OK, span_to_long(span_make(text, (size_t)n), 10, &v));
    EXPECT_TRUE(v == LONG_MIN);
}

TEST(kv_accepts_pairs_with_optional_spaces_and_comments)
{
    span_t key, value;

    EXACT(a, "baud=115200");
    ASSERT_EQ_INT(KV_PAIR, kv_parse_line(a_s, &key, &value));
    EXPECT_SPAN(key, "baud");
    EXPECT_SPAN(value, "115200");

    EXACT(b, "  addr \t=  0x48   # I2C address");
    ASSERT_EQ_INT(KV_PAIR, kv_parse_line(b_s, &key, &value));
    EXPECT_SPAN(key, "addr");
    EXPECT_SPAN(value, "0x48");
    /* The outputs are views into the input, not copies. */
    EXPECT_TRUE(key.ptr >= b && key.ptr + key.len <= b + sizeof b);
    EXPECT_TRUE(value.ptr >= b && value.ptr + value.len <= b + sizeof b);

    EXACT(c, "label = two words");
    ASSERT_EQ_INT(KV_PAIR, kv_parse_line(c_s, &key, &value));
    EXPECT_SPAN(value, "two words");

    EXACT(d, "empty =");
    ASSERT_EQ_INT(KV_PAIR, kv_parse_line(d_s, &key, &value));
    EXPECT_SPAN(key, "empty");
    EXPECT_EQ_UINT(0, value.len);

    EXACT(e, "expr = a=b");
    ASSERT_EQ_INT(KV_PAIR, kv_parse_line(e_s, &key, &value));
    EXPECT_SPAN(value, "a=b");
}

TEST(kv_classifies_blank_and_malformed_lines)
{
    span_t key   = span_make(NULL, 0);
    span_t value = span_make(NULL, 0);

    EXPECT_EQ_INT(KV_BLANK, kv_parse_line(span_make(NULL, 0), &key, &value));
    EXACT(a, "   \t ");
    EXPECT_EQ_INT(KV_BLANK, kv_parse_line(a_s, &key, &value));
    EXACT(b, "  # only a comment = not a pair");
    EXPECT_EQ_INT(KV_BLANK, kv_parse_line(b_s, &key, &value));
    EXACT(c, "timeout");
    EXPECT_EQ_INT(KV_ERR_NO_SEPARATOR, kv_parse_line(c_s, &key, &value));
    EXACT(d, " = 5");
    EXPECT_EQ_INT(KV_ERR_EMPTY_KEY, kv_parse_line(d_s, &key, &value));
    EXACT(e, "2fast = 1");
    EXPECT_EQ_INT(KV_ERR_BAD_KEY, kv_parse_line(e_s, &key, &value));
    EXACT(f, "two words = 1");
    EXPECT_EQ_INT(KV_ERR_BAD_KEY, kv_parse_line(f_s, &key, &value));

    EXPECT_NULL(key.ptr); /* outputs untouched on every non-pair result */
    EXPECT_NULL(value.ptr);
}

TEST(every_prefix_of_a_document_parses_without_overreading)
{
    /* Feed every prefix length of a document through the whole pipeline. Each prefix is
     * copied into its own exactly-sized array so that an overread is caught by ASan. */
    static const char doc[] = "name = psu\r\nbaud=9600 # c\n\n=x\nbad\naddr = 0x48";
    unsigned          pairs = 0;

    for (size_t n = 0; n < sizeof doc; n++) {
        char   copy[sizeof doc];
        char  *exact = copy + (sizeof copy - n); /* prefix ends exactly at the array end */
        span_t rest, line, key, value;

        if (n > 0) {
            memcpy(exact, doc, n);
        }
        rest = span_make(exact, n);
        while (span_next_line(&rest, &line)) {
            if (kv_parse_line(line, &key, &value) == KV_PAIR) {
                long v;
                (void)span_to_long(value, 0, &v);
                pairs++;
            }
        }
    }
    EXPECT_TRUE(pairs > 0);
}

int main(void)
{
    RUN_TEST(eq_compares_length_and_bytes);
    RUN_TEST(trim_removes_blanks_at_both_ends_only);
    RUN_TEST(next_line_handles_lf_crlf_and_missing_final_newline);
    RUN_TEST(next_line_with_trailing_newline_yields_no_extra_line);
    RUN_TEST(next_token_splits_on_runs_of_blanks);
    RUN_TEST(cut_splits_at_first_separator);
    RUN_TEST(copy_fits_exactly_or_leaves_dst_untouched);
    RUN_TEST(to_long_accepts_whole_numbers_only);
    RUN_TEST(to_long_rejects_everything_else_and_leaves_out_untouched);
    RUN_TEST(to_long_handles_the_limits_of_long);
    RUN_TEST(kv_accepts_pairs_with_optional_spaces_and_comments);
    RUN_TEST(kv_classifies_blank_and_malformed_lines);
    RUN_TEST(every_prefix_of_a_document_parses_without_overreading);
    return UTEST_REPORT();
}
