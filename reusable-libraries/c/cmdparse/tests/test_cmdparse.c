/**
 * @file test_cmdparse.c
 * @brief Tests for the tokenizer, dispatcher, line editor and argument parsers.
 */
#include "utest.h"

#include "eos/cmdparse.h"

typedef struct {
    char out[1024];
    size_t out_len;
    char args[256]; /* "[a][b]" record of the last handler call */
    unsigned calls;
    eos_status_t result;      /* what the handler returns */
    eos_status_t nested_feed; /* what feed() said from inside a handler */
} sink_t;

static void on_write(void *ctx, const char *text, size_t len)
{
    sink_t *s = ctx;
    EXPECT_TRUE(len > 0u);
    if (s->out_len + len < sizeof(s->out)) {
        memcpy(s->out + s->out_len, text, len);
        s->out_len += len;
        s->out[s->out_len] = '\0';
    }
}

static eos_status_t record(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    sink_t *s = eos_cmdparse_context(cli);
    size_t n = 0;
    for (size_t i = 0; i < argc; i++) {
        n += (size_t)snprintf(s->args + n, sizeof(s->args) - n, "[%s]", argv[i]);
    }
    s->calls++;
    s->nested_feed = eos_cmdparse_feed(cli, 'x');
    return s->result;
}

static const eos_cmdparse_cmd_t cmds[] = {
    {"r", "record arguments", record, 0, 15},
    {"two", NULL, record, 2, 2},
};
#define NCMDS (sizeof(cmds) / sizeof(cmds[0]))

static eos_cmdparse_t cli;
static sink_t sink;
static char line_buf[16];

static void setup(void)
{
    memset(&sink, 0, sizeof(sink));
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_init(&cli, cmds, NCMDS, line_buf, sizeof(line_buf),
                                            on_write, &sink));
}

static void clear_output(void)
{
    sink.out_len = 0;
    sink.out[0] = '\0';
}

static eos_status_t run(const char *text)
{
    static char buf[128];
    snprintf(buf, sizeof(buf), "%s", text);
    clear_output();
    return eos_cmdparse_execute(&cli, buf);
}

/* Feed a string; return the last non-OK status, or OK. */
static eos_status_t type(const char *text)
{
    eos_status_t result = EOS_OK;
    for (; *text != '\0'; text++) {
        eos_status_t st = eos_cmdparse_feed(&cli, *text);
        result = (st != EOS_OK) ? st : result;
    }
    return result;
}

/* Tokenize `input` and render the words as "[a][b]". */
static const char *words(const char *input, eos_status_t expected)
{
    static char rendered[256];
    char buf[128];
    char *argv[8];
    size_t argc = 99;
    size_t n = 0;

    snprintf(buf, sizeof(buf), "%s", input);
    EXPECT_EQ_INT(expected, eos_cmdparse_tokenize(buf, argv, 8, &argc));
    rendered[0] = '\0';
    for (size_t i = 0; i < argc; i++) {
        n += (size_t)snprintf(rendered + n, sizeof(rendered) - n, "[%s]", argv[i]);
    }
    return rendered;
}

TEST(tokenizer_words_quotes_and_escapes)
{
    EXPECT_EQ_STR("", words("", EOS_OK));
    EXPECT_EQ_STR("", words("  \t\r\n ", EOS_OK));
    EXPECT_EQ_STR("[a]", words("a", EOS_OK));
    EXPECT_EQ_STR("[ab][c]", words("  ab \t c  ", EOS_OK));
    EXPECT_EQ_STR("[a b][]", words("\"a b\" \"\"", EOS_OK));
    EXPECT_EQ_STR("[ab cd]", words("a\"b c\"d", EOS_OK));
    EXPECT_EQ_STR("[a b][\"][\\]", words("a\\ b \\\" \\\\", EOS_OK));
    EXPECT_EQ_STR("[\n\r\tq]", words("\\n\\r\\t\\q", EOS_OK));
    EXPECT_EQ_STR("[say \"hi\"]", words("\"say \\\"hi\\\"\"", EOS_OK));
}

TEST(tokenizer_errors)
{
    char *argv[2];
    size_t argc = 5;
    char buf[] = "a b c";
    EXPECT_EQ_STR("", words("\"abc", EOS_ERR_FORMAT));
    EXPECT_EQ_STR("", words("abc\\", EOS_ERR_FORMAT));
    EXPECT_EQ_STR("", words("\"a\\\"", EOS_ERR_FORMAT));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_cmdparse_tokenize(buf, argv, 2, &argc));
    EXPECT_EQ_UINT(0, argc);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_tokenize(NULL, argv, 2, &argc));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_tokenize(buf, NULL, 2, &argc));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_tokenize(buf, argv, 2, NULL));
}

static uint32_t next_random(uint32_t *s) /* xorshift32 */
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

/* Model: choose the words, encode them with quoting rules, expect them back. */
TEST(tokenizer_random_round_trip)
{
    static const char alphabet[] = "ab09 \t\"\\nrt\n\r'#";
    uint32_t seed = 0xC0FFEEu;

    for (int iter = 0; iter < 5000; iter++) {
        char word[6][8];
        char input[256];
        char *argv[6];
        size_t argc = 0, pos = 0;
        size_t count = next_random(&seed) % 7u;

        for (size_t w = 0; w < count; w++) {
            size_t len = next_random(&seed) % 8u;
            bool quote = len == 0u || (next_random(&seed) & 1u);
            input[pos++] = ' ';
            if (quote) {
                input[pos++] = '"';
            }
            for (size_t i = 0; i < len; i++) {
                char c = alphabet[next_random(&seed) % (sizeof(alphabet) - 1u)];
                word[w][i] = c;
                bool special = c == '"' || c == '\\' || c == '\n' || c == '\r' ||
                               (!quote && (c == ' ' || c == '\t'));
                if (special) {
                    input[pos++] = '\\';
                    c = (c == '\n') ? 'n' : (c == '\r') ? 'r' : c;
                }
                input[pos++] = c;
            }
            word[w][len] = '\0';
            if (quote) {
                input[pos++] = '"';
            }
        }
        input[pos] = '\0';
        ASSERT_EQ_INT(EOS_OK, eos_cmdparse_tokenize(input, argv, 6, &argc));
        ASSERT_EQ_UINT(count, argc);
        for (size_t w = 0; w < count; w++) {
            ASSERT_EQ_STR(word[w], argv[w]);
        }
    }
}

TEST(init_validates_everything)
{
    static const eos_cmdparse_cmd_t dup[] = {{"a", "", record, 0, 0}, {"a", "", record, 0, 0}};
    static const eos_cmdparse_cmd_t bad[][1] = {
        {{NULL, "", record, 0, 0}},
        {{"", "", record, 0, 0}},
        {{"a", "", NULL, 0, 0}},
        {{"a", "", record, 2, 1}},
        {{"a", "", record, 0, EOS_CMDPARSE_MAX_ARGS}},
    };
    eos_cmdparse_t c;
    char line[] = "r";

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(NULL, cmds, NCMDS, line_buf, 16, on_write, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, NULL, NCMDS, line_buf, 16, on_write, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, cmds, 0, line_buf, 16, on_write, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, cmds, NCMDS, NULL, 16, on_write, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, cmds, NCMDS, line_buf, 1, on_write, 0));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, cmds, NCMDS, line_buf, 16, NULL, 0));
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_init(&c, bad[i], 1, line_buf, 16, on_write, 0));
    }
    EXPECT_EQ_INT(EOS_ERR_EXISTS, eos_cmdparse_init(&c, dup, 2, line_buf, 16, on_write, 0));

    EXPECT_EQ_INT(EOS_ERR_STATE, eos_cmdparse_execute(&c, line));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_cmdparse_feed(&c, 'a'));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_cmdparse_set_echo(&c, true));
    EXPECT_EQ_INT(EOS_ERR_STATE, eos_cmdparse_set_prompt(&c, ">"));
    eos_cmdparse_puts(&c, "nothing"); /* must not crash */
    eos_cmdparse_put_u32(&c, 1u);

    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_execute(NULL, line));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_feed(NULL, 'a'));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_set_echo(NULL, true));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_set_prompt(NULL, ">"));
    EXPECT_NULL(eos_cmdparse_context(NULL));
    setup();
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_execute(&cli, NULL));
}

TEST(dispatch_and_its_errors)
{
    setup();
    EXPECT_EQ_INT(EOS_OK, run("r a \"b c\""));
    EXPECT_EQ_STR("[r][a][b c]", sink.args);
    EXPECT_EQ_STR("", sink.out);
    EXPECT_EQ_INT(EOS_OK, run("   "));
    EXPECT_EQ_UINT(1, sink.calls);
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, run("nope"));
    EXPECT_EQ_STR("error: unknown command 'nope' (try 'help')\r\n", sink.out);
    EXPECT_EQ_INT(EOS_ERR_RANGE, run("two 1"));
    EXPECT_EQ_INT(EOS_ERR_RANGE, run("two 1 2 3"));
    EXPECT_EQ_INT(EOS_OK, run("two 1 2"));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, run("r \"open"));
    EXPECT_EQ_INT(EOS_OK, run("r 1 2 3 4 5 6 7 8 9 a b c d e f"));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, run("r 1 2 3 4 5 6 7 8 9 a b c d e f g"));
    sink.result = EOS_ERR_IO;
    EXPECT_EQ_INT(EOS_ERR_IO, run("r"));
    EXPECT_EQ_STR("error: r: input/output error\r\n", sink.out);
}

static eos_status_t own_help(eos_cmdparse_t *c, size_t argc, char *const argv[])
{
    (void)argc;
    (void)argv;
    eos_cmdparse_puts(c, "mine");
    return EOS_OK;
}

TEST(help_is_built_in_and_overridable)
{
    static const eos_cmdparse_cmd_t mine[] = {{"help", "", own_help, 0, 0}};
    setup();
    EXPECT_EQ_INT(EOS_OK, run("help"));
    EXPECT_EQ_STR("  r    record arguments\r\n  two  \r\n", sink.out);
    EXPECT_EQ_INT(EOS_OK, run("help r"));
    EXPECT_EQ_STR("  r  record arguments\r\n", sink.out);
    EXPECT_EQ_INT(EOS_ERR_NOT_FOUND, run("help zz"));
    EXPECT_EQ_INT(EOS_ERR_RANGE, run("help r two"));
    EXPECT_EQ_INT(EOS_OK,
                  eos_cmdparse_init(&cli, mine, 1, line_buf, sizeof(line_buf), on_write, &sink));
    EXPECT_EQ_INT(EOS_OK, run("help"));
    EXPECT_EQ_STR("mine", sink.out);
}

TEST(line_endings_cr_lf_crlf)
{
    setup();
    EXPECT_EQ_INT(EOS_OK, type("r 1\r"));
    EXPECT_EQ_INT(EOS_OK, type("r 2\n"));
    EXPECT_EQ_INT(EOS_OK, type("r 3\r\n"));
    EXPECT_EQ_UINT(3, sink.calls);
    EXPECT_EQ_STR("[r][3]", sink.args);
    EXPECT_EQ_INT(EOS_ERR_BUSY, sink.nested_feed);
}

TEST(editing_keys_and_echo)
{
    setup();
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_set_echo(&cli, true));
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_set_prompt(&cli, "> "));
    EXPECT_EQ_STR("> ", sink.out);
    clear_output();
    EXPECT_EQ_INT(EOS_OK, type("\br\tab\b\x7F\x1b\x01q\r"));
    EXPECT_EQ_STR("[r][q]", sink.args);
    EXPECT_EQ_STR("r ab\b \b\b \bq\r\n> ", sink.out);
    clear_output();
    EXPECT_EQ_INT(EOS_OK, type("junk\x03r\r"));
    EXPECT_EQ_STR("junk^C\r\n> r\r\n> ", sink.out);
    EXPECT_EQ_STR("[r]", sink.args);
}

TEST(overflow_discards_the_whole_line)
{
    setup(); /* 15 characters fit */
    EXPECT_EQ_INT(EOS_OK, type("r 3456789012345\r"));
    EXPECT_EQ_STR("[r][3456789012345]", sink.args);
    clear_output();
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, type("r 34567890123456\b\b\b\r"));
    EXPECT_EQ_UINT(1, sink.calls);
    EXPECT_EQ_STR("error: line too long\r\n", sink.out);
    EXPECT_EQ_INT(EOS_OK, type("r ok\r")); /* recovers */
    EXPECT_EQ_STR("[r][ok]", sink.args);
    EXPECT_EQ_INT(EOS_OK, type("0123456789abcdefgh\x03r\r")); /* Ctrl-C clears overflow */
    EXPECT_EQ_UINT(3, sink.calls);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_set_echo(&cli, true));
    clear_output();
    type("0123456789abcdeX");
    EXPECT_EQ_STR("0123456789abcde\a", sink.out);
}

TEST(line_editor_matches_a_model)
{
    static const char keys[] = "abc \t\b\x7F\x03\x01\r\n";
    uint32_t seed = 0xBADC0DEu;
    char model[sizeof(line_buf)];
    size_t len = 0;
    bool overflow = false, cr = false;

    setup();
    for (int i = 0; i < 20000; i++) {
        /* Favour letters so that long lines and overflow actually happen. */
        uint32_t pick = next_random(&seed) % 40u;
        char c = (pick < sizeof(keys) - 1u) ? keys[pick] : 'z';
        eos_status_t st = eos_cmdparse_feed(&cli, c);
        bool lf_after_cr = c == '\n' && cr;
        cr = c == '\r';
        if (lf_after_cr) {
            ASSERT_EQ_INT(EOS_OK, st);
        } else if (c == '\r' || c == '\n') {
            ASSERT_EQ_INT(overflow, st == EOS_ERR_OVERFLOW);
            len = 0;
            overflow = false;
        } else if (c == '\b' || c == 0x7F) {
            len -= (len > 0u && !overflow) ? 1u : 0u;
        } else if (c == 0x03) {
            len = 0;
            overflow = false;
        } else if (c != 0x01) {
            if (overflow || len == sizeof(model) - 1u) {
                overflow = true;
            } else {
                model[len++] = c;
            }
        }
        ASSERT_EQ_UINT(len, cli.len);
        ASSERT_EQ_INT(overflow, cli.overflow);
        if (c != '\r' && c != '\n') { /* executing a line rewrites the buffer */
            ASSERT_EQ_MEM(model, cli.line, len);
        }
    }
}

TEST(number_output)
{
    setup();
    eos_cmdparse_put_u32(&cli, 0u);
    eos_cmdparse_puts(&cli, " ");
    eos_cmdparse_put_u32(&cli, UINT32_MAX);
    eos_cmdparse_puts(&cli, " ");
    eos_cmdparse_put_i32(&cli, INT32_MIN);
    eos_cmdparse_puts(&cli, " ");
    eos_cmdparse_put_i32(&cli, 42);
    eos_cmdparse_puts(&cli, NULL);
    eos_cmdparse_puts(&cli, "");
    EXPECT_EQ_STR("0 4294967295 -2147483648 42", sink.out);
}

TEST(parse_unsigned)
{
    uint32_t v = 7;
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32("0", 0, UINT32_MAX, &v));
    EXPECT_EQ_UINT(0, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32("4294967295", 0, UINT32_MAX, &v));
    EXPECT_EQ_UINT(UINT32_MAX, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32("+0XfF", 0, 255, &v));
    EXPECT_EQ_UINT(255, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32("0b101", 0, 9, &v));
    EXPECT_EQ_UINT(5, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32("010", 0, 99, &v));
    EXPECT_EQ_UINT(10, v); /* not octal */
    v = 7;
    static const char *const junk[] = {"", "+", "-1", "0x", "0b2", "12a", " 1", "1 ",
                                       "99999999999x"};
    for (size_t i = 0; i < sizeof(junk) / sizeof(junk[0]); i++) {
        EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_u32(junk[i], 0, UINT32_MAX, &v));
    }
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_u32("4294967296", 0, UINT32_MAX, &v));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_u32("0x100000000", 0, UINT32_MAX, &v));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_u32("4", 5, 9, &v));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_u32("10", 5, 9, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_u32("1", 2, 1, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_u32(NULL, 0, 1, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_u32("1", 0, 1, NULL));
    EXPECT_EQ_UINT(7, v);
}

TEST(parse_signed)
{
    int32_t v = 7;
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_i32("-2147483648", INT32_MIN, INT32_MAX, &v));
    EXPECT_EQ_INT(INT32_MIN, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_i32("+2147483647", INT32_MIN, INT32_MAX, &v));
    EXPECT_EQ_INT(INT32_MAX, v);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_i32("-0x10", -20, 0, &v));
    EXPECT_EQ_INT(-16, v);
    v = 7;
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_i32("2147483648", INT32_MIN, INT32_MAX, &v));
    EXPECT_EQ_INT(EOS_ERR_RANGE, eos_cmdparse_parse_i32("-2147483649", INT32_MIN, INT32_MAX, &v));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_i32("--1", -5, 5, &v));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_i32("-", -5, 5, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_i32("1", 2, 1, &v));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_i32(NULL, 0, 1, &v));
    EXPECT_EQ_INT(7, v);

    uint32_t seed = 0x5EEDu;
    for (int i = 0; i < 5000; i++) {
        int32_t want = (int32_t)(int64_t)((int64_t)next_random(&seed) + INT32_MIN - 1);
        char text[16];
        snprintf(text, sizeof(text), "%ld", (long)want);
        ASSERT_EQ_INT(EOS_OK, eos_cmdparse_parse_i32(text, INT32_MIN, INT32_MAX, &v));
        ASSERT_EQ_INT(want, v);
        uint32_t u = 0;
        snprintf(text, sizeof(text), "0x%lX", (unsigned long)(uint32_t)want);
        ASSERT_EQ_INT(EOS_OK, eos_cmdparse_parse_u32(text, 0, UINT32_MAX, &u));
        ASSERT_EQ_UINT((uint32_t)want, u);
    }
}

TEST(parse_hex_bytes_and_bools)
{
    uint8_t buf[3] = {9, 9, 9};
    static const uint8_t want[3] = {0xDE, 0xad, 0x01};
    size_t len = 5;
    bool b = false;

    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_hex("", buf, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_hex("0x", buf, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_hex("abc", buf, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_hex("00zz", buf, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_OVERFLOW, eos_cmdparse_parse_hex("01020304", buf, 3, &len));
    EXPECT_EQ_INT(9, buf[0]);
    EXPECT_EQ_UINT(5, len);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_hex("0xDEad01", buf, 3, &len));
    EXPECT_EQ_UINT(3, len);
    EXPECT_EQ_MEM(want, buf, 3);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_hex(NULL, buf, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_hex("00", NULL, 3, &len));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_hex("00", buf, 3, NULL));

    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_bool("ON", &b));
    EXPECT_TRUE(b);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_bool("off", &b));
    EXPECT_FALSE(b);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_bool("True", &b));
    EXPECT_TRUE(b);
    EXPECT_EQ_INT(EOS_OK, eos_cmdparse_parse_bool("false", &b));
    EXPECT_FALSE(b);
    b = true;
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_bool("onx", &b));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_bool("o", &b));
    EXPECT_EQ_INT(EOS_ERR_FORMAT, eos_cmdparse_parse_bool("", &b));
    EXPECT_TRUE(b);
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_bool(NULL, &b));
    EXPECT_EQ_INT(EOS_ERR_ARG, eos_cmdparse_parse_bool("on", NULL));
}

int main(void)
{
    RUN_TEST(tokenizer_words_quotes_and_escapes);
    RUN_TEST(tokenizer_errors);
    RUN_TEST(tokenizer_random_round_trip);
    RUN_TEST(init_validates_everything);
    RUN_TEST(dispatch_and_its_errors);
    RUN_TEST(help_is_built_in_and_overridable);
    RUN_TEST(line_endings_cr_lf_crlf);
    RUN_TEST(editing_keys_and_echo);
    RUN_TEST(overflow_discards_the_whole_line);
    RUN_TEST(line_editor_matches_a_model);
    RUN_TEST(number_output);
    RUN_TEST(parse_unsigned);
    RUN_TEST(parse_signed);
    RUN_TEST(parse_hex_bytes_and_bools);
    return UTEST_REPORT();
}
