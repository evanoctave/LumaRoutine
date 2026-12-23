/*
 * test_budget.c - acceptance tests for stackbudget. Do not edit; make these pass.
 */
#include <stdio.h>
#include <string.h>

#include "stackbudget.h"
#include "utest.h"

/* Static storage on purpose: sb_graph_t is over a kilobyte, and a test should not need a
 * deep stack to examine a tool that reasons about stack depth. */
static sb_graph_t g;

#define ADD_OK(name, bytes) ASSERT_EQ_INT(SB_OK, sb_add_function(&g, (name), (bytes), SB_STATIC))
#define CALL_OK(from, to) ASSERT_EQ_INT(SB_OK, sb_add_call(&g, (from), (to)))

/* ---- parsing ---------------------------------------------------------------------------- */

TEST(parse_gcc_line)
{
    char name[SB_NAME_MAX];
    uint32_t bytes = 0;
    sb_kind_t kind = SB_DYNAMIC;

    ASSERT_EQ_INT(SB_OK, sb_parse_su_line("main.c:102:43:recurse\t32\tstatic\n", name,
                                          sizeof name, &bytes, &kind));
    EXPECT_EQ_STR("recurse", name);
    EXPECT_EQ_UINT(32, bytes);
    EXPECT_EQ_INT(SB_STATIC, kind);
}

TEST(parse_clang_line_and_other_qualifiers)
{
    char name[SB_NAME_MAX];
    uint32_t bytes = 0;
    sb_kind_t kind = SB_STATIC;

    ASSERT_EQ_INT(SB_OK, sb_parse_su_line("vla_frame.c:20:vla_reach\t72\tdynamic", name,
                                          sizeof name, &bytes, &kind));
    EXPECT_EQ_STR("vla_reach", name);
    EXPECT_EQ_UINT(72, bytes);
    EXPECT_EQ_INT(SB_DYNAMIC, kind);

    ASSERT_EQ_INT(SB_OK, sb_parse_su_line("a.c:7:1:f\t4294967295\tdynamic,bounded\r\n", name,
                                          sizeof name, &bytes, &kind));
    EXPECT_EQ_STR("f", name);
    EXPECT_EQ_UINT(4294967295u, bytes);
    EXPECT_EQ_INT(SB_DYNAMIC_BOUNDED, kind);

    ASSERT_EQ_INT(SB_OK, sb_parse_su_line("dir.d/a.c:7:1:zero\t0\tstatic", name, sizeof name,
                                          &bytes, &kind));
    EXPECT_EQ_STR("zero", name);
    EXPECT_EQ_UINT(0, bytes);
}

TEST(parse_rejects_malformed_lines)
{
    static const char *const bad[] = {
        "",
        "\n",
        "main.c:102:43:recurse",                 /* no fields                       */
        "main.c:102:43:recurse\t32",             /* no qualifier                    */
        "main.c:102:43:recurse\t\tstatic",       /* empty size                      */
        "main.c:102:43:recurse\t3x\tstatic",     /* size is not a number            */
        "main.c:102:43:recurse\t-32\tstatic",    /* sign is not a digit             */
        "main.c:102:43:recurse\t 32\tstatic",    /* leading blank is not a digit    */
        "main.c:102:43:recurse\t4294967296\tstatic", /* does not fit in uint32_t    */
        "main.c:102:43:recurse\t99999999999999999999\tstatic",
        "main.c:102:43:recurse\t32\tstatix",     /* unknown qualifier               */
        "main.c:102:43:recurse\t32\tstatic junk", /* trailing text                  */
        "main.c:102:43:recurse\t32\tstatic\n\n", /* more than one line ending       */
        "main.c:102:43:recurse\t32\t",           /* empty qualifier                 */
        "main.c:102:43:\t32\tstatic",            /* empty function name             */
        "recurse\t32\tstatic",                   /* no ':' before the first TAB     */
        "main.c:102:43:recurse 32 static",       /* blanks instead of TABs          */
    };
    char name[SB_NAME_MAX];
    uint32_t bytes;
    sb_kind_t kind;
    size_t i;

    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        sb_status_t st = sb_parse_su_line(bad[i], name, sizeof name, &bytes, &kind);

        if (st != SB_ERR_PARSE) {
            fprintf(stderr, "    case %zu (\"%s\") returned %d\n", i, bad[i], (int)st);
        }
        EXPECT_EQ_INT(SB_ERR_PARSE, st);
    }
}

TEST(parse_argument_errors)
{
    const char *line = "main.c:1:2:put_line\t16\tstatic";
    char name[SB_NAME_MAX];
    char tiny[8];
    char exact[9];
    uint32_t bytes;
    sb_kind_t kind;

    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(NULL, name, sizeof name, &bytes, &kind));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(line, NULL, sizeof name, &bytes, &kind));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(line, name, sizeof name, NULL, &kind));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(line, name, sizeof name, &bytes, NULL));
    /* "put_line" needs 9 bytes with its terminator */
    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(line, tiny, sizeof tiny, &bytes, &kind));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_parse_su_line(line, name, 0, &bytes, &kind));
    ASSERT_EQ_INT(SB_OK, sb_parse_su_line(line, exact, sizeof exact, &bytes, &kind));
    EXPECT_EQ_STR("put_line", exact);
}

/* ---- building the graph ------------------------------------------------------------------- */

TEST(add_function_validates)
{
    char name31[32];
    char name32[33];

    memset(name31, 'a', 31);
    name31[31] = '\0';
    memset(name32, 'b', 32);
    name32[32] = '\0';

    sb_init(&g);
    EXPECT_EQ_UINT(0, g.func_count);
    EXPECT_EQ_UINT(0, g.edge_count);
    EXPECT_EQ_INT(SB_OK, sb_add_function(&g, "main", 40, SB_STATIC));
    EXPECT_EQ_INT(SB_OK, sb_add_function(&g, name31, 8, SB_STATIC)); /* longest that fits */
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_function(&g, name32, 8, SB_STATIC));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_function(&g, "", 8, SB_STATIC));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_function(&g, NULL, 8, SB_STATIC));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_function(NULL, "x", 8, SB_STATIC));
    EXPECT_EQ_INT(SB_ERR_DUPLICATE, sb_add_function(&g, "main", 99, SB_STATIC));
    EXPECT_EQ_UINT(2, g.func_count);
    EXPECT_EQ_STR("main", g.funcs[0].name);
    EXPECT_EQ_UINT(40, g.funcs[0].frame_bytes);
}

TEST(function_table_capacity)
{
    char name[SB_NAME_MAX];
    unsigned i;

    sb_init(&g);
    for (i = 0; i < SB_MAX_FUNCS; i++) {
        snprintf(name, sizeof name, "f%u", i);
        ASSERT_EQ_INT(SB_OK, sb_add_function(&g, name, 4, SB_STATIC));
    }
    EXPECT_EQ_INT(SB_ERR_FULL, sb_add_function(&g, "one_too_many", 4, SB_STATIC));
    EXPECT_EQ_INT(SB_ERR_DUPLICATE, sb_add_function(&g, "f0", 4, SB_STATIC));
    EXPECT_EQ_UINT(SB_MAX_FUNCS, g.func_count);
}

TEST(add_call_validates)
{
    char name[SB_NAME_MAX];
    unsigned i;

    sb_init(&g);
    ADD_OK("hub", 8);
    for (i = 0; i < SB_MAX_FUNCS - 1u; i++) {
        snprintf(name, sizeof name, "leaf%u", i);
        ADD_OK(name, 4);
    }
    EXPECT_EQ_INT(SB_ERR_UNKNOWN, sb_add_call(&g, "hub", "nobody"));
    EXPECT_EQ_INT(SB_ERR_UNKNOWN, sb_add_call(&g, "nobody", "hub"));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_call(&g, NULL, "hub"));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_call(&g, "hub", NULL));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_add_call(NULL, "hub", "hub"));
    EXPECT_EQ_UINT(0, g.edge_count);

    for (i = 0; i < 200u; i++) { /* a repeated call is recorded once */
        ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "hub", "leaf0"));
    }
    EXPECT_EQ_UINT(1, g.edge_count);

    /* fill the table: hub -> leaf1..leaf30 (30 edges), leafN -> leaf0 for N = 1..30,
     * then three more: 1 + 30 + 30 + 3 = 64 = SB_MAX_EDGES */
    for (i = 1; i <= 30u; i++) {
        snprintf(name, sizeof name, "leaf%u", i);
        ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "hub", name));
        ASSERT_EQ_INT(SB_OK, sb_add_call(&g, name, "leaf0"));
    }
    ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "leaf1", "leaf2"));
    ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "leaf2", "leaf3"));
    ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "leaf3", "leaf4"));
    EXPECT_EQ_UINT(SB_MAX_EDGES, g.edge_count);
    EXPECT_EQ_INT(SB_ERR_FULL, sb_add_call(&g, "leaf4", "leaf5"));
    EXPECT_EQ_INT(SB_OK, sb_add_call(&g, "hub", "leaf7")); /* already present: still OK */
    EXPECT_EQ_UINT(SB_MAX_EDGES, g.edge_count);
}

/* ---- worst case ------------------------------------------------------------------------- */

TEST(worst_case_of_a_leaf_and_a_chain)
{
    uint32_t bytes = 0;

    sb_init(&g);
    ADD_OK("a", 16);
    ADD_OK("b", 24);
    ADD_OK("c", 100);
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "c", &bytes));
    EXPECT_EQ_UINT(100, bytes);
    CALL_OK("a", "b");
    CALL_OK("b", "c");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "a", &bytes));
    EXPECT_EQ_UINT(140, bytes);
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "b", &bytes));
    EXPECT_EQ_UINT(124, bytes);
}

/* The deepest path is not the one through the biggest single frame, and not the longest. */
TEST(worst_case_takes_the_heaviest_path)
{
    uint32_t bytes = 0;

    sb_init(&g);
    ADD_OK("main", 16);
    ADD_OK("big_leaf", 200);
    ADD_OK("mid", 120);
    ADD_OK("mid_leaf", 96);
    ADD_OK("s1", 8);
    ADD_OK("s2", 8);
    ADD_OK("s3", 8);
    ADD_OK("s4", 8);
    CALL_OK("main", "big_leaf"); /* 16 + 200            = 216 */
    CALL_OK("main", "mid");      /* 16 + 120 + 96       = 232 */
    CALL_OK("mid", "mid_leaf");
    CALL_OK("main", "s1");       /* 16 + 8 + 8 + 8 + 8  =  48 */
    CALL_OK("s1", "s2");
    CALL_OK("s2", "s3");
    CALL_OK("s3", "s4");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_UINT(232, bytes);
}

/* Two callers sharing a callee is not recursion. */
TEST(worst_case_handles_shared_callees)
{
    uint32_t bytes = 0;

    sb_init(&g);
    ADD_OK("top", 10);
    ADD_OK("left", 20);
    ADD_OK("right", 30);
    ADD_OK("shared", 40);
    ADD_OK("deep", 5);
    CALL_OK("top", "left");
    CALL_OK("top", "right");
    CALL_OK("left", "shared");
    CALL_OK("right", "shared");
    CALL_OK("shared", "deep");
    CALL_OK("top", "deep");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "top", &bytes));
    EXPECT_EQ_UINT(85, bytes);
}

TEST(worst_case_detects_recursion)
{
    uint32_t bytes = 12345;

    sb_init(&g);
    ADD_OK("main", 16);
    ADD_OK("walk", 48);
    ADD_OK("visit", 32);
    ADD_OK("helper", 8);
    CALL_OK("main", "helper");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_UINT(24, bytes);

    CALL_OK("walk", "visit");
    CALL_OK("visit", "walk"); /* mutual recursion, but not reachable from main yet */
    bytes = 12345;
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_UINT(24, bytes);

    CALL_OK("main", "walk");
    bytes = 12345;
    EXPECT_EQ_INT(SB_ERR_RECURSION, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_UINT(12345, bytes); /* untouched on error */
    EXPECT_EQ_INT(SB_ERR_RECURSION, sb_worst_case(&g, "visit", &bytes));
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "helper", &bytes));
    EXPECT_EQ_UINT(8, bytes);
}

TEST(worst_case_detects_direct_self_call)
{
    uint32_t bytes = 0;

    sb_init(&g);
    ADD_OK("main", 16);
    ADD_OK("recurse", 32);
    CALL_OK("main", "recurse");
    CALL_OK("recurse", "recurse");
    EXPECT_EQ_INT(SB_ERR_RECURSION, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_INT(SB_ERR_RECURSION, sb_worst_case(&g, "recurse", &bytes));
}

TEST(worst_case_and_dynamic_frames)
{
    uint32_t bytes = 777;

    sb_init(&g);
    ADD_OK("main", 16);
    ADD_OK("fixed", 64);
    ASSERT_EQ_INT(SB_OK, sb_add_function(&g, "bounded", 128, SB_DYNAMIC_BOUNDED));
    ASSERT_EQ_INT(SB_OK, sb_add_function(&g, "vla_user", 80, SB_DYNAMIC));
    CALL_OK("main", "fixed");
    CALL_OK("main", "bounded");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "main", &bytes)); /* vla_user is unreachable */
    EXPECT_EQ_UINT(144, bytes);

    CALL_OK("fixed", "vla_user");
    bytes = 777;
    EXPECT_EQ_INT(SB_ERR_UNBOUNDED, sb_worst_case(&g, "main", &bytes));
    EXPECT_EQ_UINT(777, bytes);
    EXPECT_EQ_INT(SB_ERR_UNBOUNDED, sb_worst_case(&g, "vla_user", &bytes));
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "bounded", &bytes));
    EXPECT_EQ_UINT(128, bytes);
}

TEST(worst_case_argument_errors)
{
    uint32_t bytes = 5;

    sb_init(&g);
    ADD_OK("main", 16);
    EXPECT_EQ_INT(SB_ERR_UNKNOWN, sb_worst_case(&g, "mian", &bytes));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_worst_case(NULL, "main", &bytes));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_worst_case(&g, NULL, &bytes));
    EXPECT_EQ_INT(SB_ERR_ARG, sb_worst_case(&g, "main", NULL));
    EXPECT_EQ_UINT(5, bytes);
}

TEST(worst_case_saturates)
{
    uint32_t bytes = 0;

    sb_init(&g);
    ADD_OK("a", 0x80000000u);
    ADD_OK("b", 0x7FFFFFFFu);
    ADD_OK("c", 0x00000010u);
    CALL_OK("a", "b");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "a", &bytes));
    EXPECT_EQ_UINT(0xFFFFFFFFu, bytes); /* exactly representable */
    CALL_OK("b", "c");
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "a", &bytes));
    EXPECT_EQ_UINT(0xFFFFFFFFu, bytes); /* would wrap to 0x0F without saturation */
}

/* The longest possible acyclic path uses every function once. */
TEST(worst_case_on_the_deepest_possible_chain)
{
    char name[SB_NAME_MAX];
    char next[SB_NAME_MAX];
    uint32_t bytes = 0;
    unsigned i;

    sb_init(&g);
    for (i = 0; i < SB_MAX_FUNCS; i++) {
        snprintf(name, sizeof name, "f%u", i);
        ADD_OK(name, i + 1u);
    }
    for (i = 0; i + 1u < SB_MAX_FUNCS; i++) {
        snprintf(name, sizeof name, "f%u", i);
        snprintf(next, sizeof next, "f%u", i + 1u);
        CALL_OK(name, next);
    }
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "f0", &bytes));
    EXPECT_EQ_UINT(SB_MAX_FUNCS * (SB_MAX_FUNCS + 1u) / 2u, bytes); /* 1 + 2 + ... + 32 */
}

/* ---- end to end: real compiler output ------------------------------------------------------
 * These are the .su lines arm-none-eabi-gcc 13.2 -O1 produced for examples/mcu (chapter
 * section "Worked example"), and the calls as they appear in that source code. The stack
 * watermark measured on the running program, before any recursion, was 72 bytes. */
TEST(real_su_files_reproduce_the_measured_high_water)
{
    static const char *const su_lines[] = {
        "main.c:23:13:put_str\t0\tstatic\n",
        "main.c:90:17:stack_high_water\t4\tstatic\n",
        "main.c:102:43:recurse\t32\tstatic\n",
        "main.c:41:13:put_dec\t24\tstatic\n",
        "main.c:30:13:put_hex\t8\tstatic\n",
        "main.c:55:13:put_line\t16\tstatic\n",
        "main.c:117:13:show_control\t8\tstatic\n",
        "main.c:131:5:main\t40\tstatic\n",
        "startup.c:49:39:stack_paint\t0\tstatic\n",
        "startup.c:60:6:Reset_Handler\t8\tstatic\n",
    };
    static const char *const calls[][2] = {
        {"Reset_Handler", "stack_paint"}, {"Reset_Handler", "main"},
        {"main", "put_str"},              {"main", "put_line"},
        {"main", "put_dec"},              {"main", "stack_high_water"},
        {"main", "show_control"},         {"put_line", "put_str"},
        {"put_line", "put_hex"},          {"put_hex", "put_str"},
        {"show_control", "put_str"},      {"show_control", "put_hex"},
    };
    char name[SB_NAME_MAX];
    uint32_t bytes = 0;
    sb_kind_t kind;
    size_t i;

    sb_init(&g);
    for (i = 0; i < sizeof su_lines / sizeof su_lines[0]; i++) {
        ASSERT_EQ_INT(SB_OK, sb_parse_su_line(su_lines[i], name, sizeof name, &bytes, &kind));
        ASSERT_EQ_INT(SB_OK, sb_add_function(&g, name, bytes, kind));
    }
    for (i = 0; i < sizeof calls / sizeof calls[0]; i++) {
        ASSERT_EQ_INT(SB_OK, sb_add_call(&g, calls[i][0], calls[i][1]));
    }
    ASSERT_EQ_INT(SB_OK, sb_worst_case(&g, "Reset_Handler", &bytes));
    EXPECT_EQ_UINT(72, bytes); /* 8 + 40 + 16 + 8 + 0: Reset -> main -> put_line -> put_hex */

    /* main also calls recurse(), and recurse() calls itself: no static bound exists. */
    ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "main", "recurse"));
    ASSERT_EQ_INT(SB_OK, sb_add_call(&g, "recurse", "recurse"));
    EXPECT_EQ_INT(SB_ERR_RECURSION, sb_worst_case(&g, "Reset_Handler", &bytes));
}

int main(void)
{
    RUN_TEST(parse_gcc_line);
    RUN_TEST(parse_clang_line_and_other_qualifiers);
    RUN_TEST(parse_rejects_malformed_lines);
    RUN_TEST(parse_argument_errors);
    RUN_TEST(add_function_validates);
    RUN_TEST(function_table_capacity);
    RUN_TEST(add_call_validates);
    RUN_TEST(worst_case_of_a_leaf_and_a_chain);
    RUN_TEST(worst_case_takes_the_heaviest_path);
    RUN_TEST(worst_case_handles_shared_callees);
    RUN_TEST(worst_case_detects_recursion);
    RUN_TEST(worst_case_detects_direct_self_call);
    RUN_TEST(worst_case_and_dynamic_frames);
    RUN_TEST(worst_case_argument_errors);
    RUN_TEST(worst_case_saturates);
    RUN_TEST(worst_case_on_the_deepest_possible_chain);
    RUN_TEST(real_su_files_reproduce_the_measured_high_water);
    return UTEST_REPORT();
}
