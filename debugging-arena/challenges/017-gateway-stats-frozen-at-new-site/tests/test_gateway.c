/* Unit tests for the gateway core. Do not edit: `make test` must pass with this file as is.
 *
 * Only the functions declared in gateway.h are used, so chan_registry.[ch] and the inside of
 * gateway.c may be reshaped freely. The Makefile builds this file with AddressSanitizer and
 * UndefinedBehaviorSanitizer: a report from either one ends the run with a non-zero status.
 */
#include <stdio.h>
#include <string.h>

#include "gateway.h"

static int g_checks;
static int g_failed;

#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        g_checks++;                                                            \
        if (!(cond)) {                                                         \
            g_failed++;                                                        \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                      \
            printf(__VA_ARGS__);                                               \
            printf("\n");                                                      \
        }                                                                      \
    } while (0)

static void chan_name(char *out, size_t cap, unsigned i)
{
    snprintf(out, cap, "ch%03u", i);
}

/* Source id used for channel i: spread over nodes so that the route table is not built in
 * ascending order. */
static uint16_t source_of(unsigned i)
{
    return (uint16_t)(((i * 37u) % 251u) << 8 | (i & 0xFFu));
}

static void expect_stats(const gateway_t *gw, const char *name, uint32_t samples, int32_t last,
                         int32_t min, int32_t max, int64_t sum)
{
    gw_stats_t st;
    memset(&st, 0, sizeof st);
    int rc = gw_channel_stats(gw, name, &st);
    CHECK(rc == GW_OK, "%s: gw_channel_stats returned %d", name, rc);
    if (rc != GW_OK) {
        return;
    }
    CHECK(st.samples == samples, "%s: samples = %lu, expected %lu", name,
          (unsigned long)st.samples, (unsigned long)samples);
    if (samples > 0 && st.samples == samples) {
        CHECK(st.last == last && st.min == min && st.max == max && st.sum == sum,
              "%s: last/min/max/sum = %ld/%ld/%ld/%lld, expected %ld/%ld/%ld/%lld", name,
              (long)st.last, (long)st.min, (long)st.max, (long long)st.sum,
              (long)last, (long)min, (long)max, (long long)sum);
    }
}

/* Ingest `rounds` samples on each of the first `n` channels and check every channel.
 * Channel i receives i*1000 + r for r = 0 .. rounds-1 (so every channel has distinct values). */
static void ingest_and_check(gateway_t *gw, unsigned n, unsigned rounds, const char *what)
{
    char name[16];

    for (unsigned r = 0; r < rounds; r++) {
        for (unsigned i = 0; i < n; i++) {
            int rc = gw_ingest(gw, source_of(i), (int32_t)(i * 1000u + r));
            CHECK(rc == GW_OK, "%s: gw_ingest(source of ch%03u) returned %d", what, i, rc);
        }
    }
    for (unsigned i = 0; i < n; i++) {
        int64_t first = (int64_t)i * 1000;
        int64_t sum = first * rounds + (int64_t)rounds * (rounds - 1) / 2;
        chan_name(name, sizeof name, i);
        expect_stats(gw, name, rounds, (int32_t)(first + rounds - 1), (int32_t)first,
                     (int32_t)(first + rounds - 1), sum);
    }
    CHECK(gw_unrouted(gw) == 0, "%s: %lu sample(s) without a route", what, gw_unrouted(gw));
}

/* The way the factory configuration is written: every channel, then every route. */
static void test_channels_then_routes(void)
{
    enum { N = 10 };
    char name[16];
    gateway_t *gw = gw_create();

    for (unsigned i = 0; i < N; i++) {
        chan_name(name, sizeof name, i);
        CHECK(gw_add_channel(gw, name, "u") == GW_OK, "add %s", name);
    }
    for (unsigned i = 0; i < N; i++) {
        chan_name(name, sizeof name, i);
        CHECK(gw_add_route(gw, source_of(i), name) == GW_OK, "route %s", name);
    }
    CHECK(gw_channel_count(gw) == N && gw_route_count(gw) == N, "counts");
    ingest_and_check(gw, N, 5, "channels-then-routes");
    gw_destroy(gw);
}

/* The way the provisioning tool writes it: each channel followed by its route. */
static void test_channel_route_pairs(unsigned n)
{
    char name[16];
    gateway_t *gw = gw_create();

    for (unsigned i = 0; i < n; i++) {
        chan_name(name, sizeof name, i);
        CHECK(gw_add_channel(gw, name, "u") == GW_OK, "add %s", name);
        CHECK(gw_add_route(gw, source_of(i), name) == GW_OK, "route %s", name);
    }
    CHECK(gw_channel_count(gw) == n && gw_route_count(gw) == n, "counts");
    ingest_and_check(gw, n, 4, "channel-route pairs");
    gw_destroy(gw);
}

static void test_pairs_small(void)  { test_channel_route_pairs(6); }
static void test_pairs_site(void)   { test_channel_route_pairs(10); }
static void test_pairs_large(void)  { test_channel_route_pairs(300); }

/* Channels keep arriving while samples are already flowing (hot reconfiguration). */
static void test_growth_while_running(void)
{
    enum { N = 70 };
    static uint32_t expected_samples[N];
    static int64_t expected_sum[N];
    char name[16];
    gateway_t *gw = gw_create();

    memset(expected_samples, 0, sizeof expected_samples);
    memset(expected_sum, 0, sizeof expected_sum);
    for (unsigned i = 0; i < N; i++) {
        chan_name(name, sizeof name, i);
        CHECK(gw_add_channel(gw, name, "u") == GW_OK, "add %s", name);
        CHECK(gw_add_route(gw, source_of(i), name) == GW_OK, "route %s", name);
        for (unsigned j = 0; j <= i; j++) {           /* one sample on every channel so far */
            int32_t v = (int32_t)(j * 10u + i);
            CHECK(gw_ingest(gw, source_of(j), v) == GW_OK, "ingest on ch%03u after adding ch%03u", j, i);
            expected_samples[j]++;
            expected_sum[j] += v;
        }
    }
    for (unsigned i = 0; i < N; i++) {
        gw_stats_t st;
        memset(&st, 0, sizeof st);
        chan_name(name, sizeof name, i);
        CHECK(gw_channel_stats(gw, name, &st) == GW_OK, "stats %s", name);
        CHECK(st.samples == expected_samples[i] && st.sum == expected_sum[i],
              "%s: samples/sum = %lu/%lld, expected %lu/%lld", name, (unsigned long)st.samples,
              (long long)st.sum, (unsigned long)expected_samples[i], (long long)expected_sum[i]);
        CHECK(st.min == (int32_t)(i * 10u + i) && st.max == (int32_t)(i * 10u + N - 1),
              "%s: min/max = %ld/%ld", name, (long)st.min, (long)st.max);
    }
    gw_destroy(gw);
}

/* Two sources on one channel, and one channel defined late that both feed. */
static void test_shared_channel(void)
{
    char name[16];
    gateway_t *gw = gw_create();

    CHECK(gw_add_channel(gw, "header_temp", "degC") == GW_OK, "add header_temp");
    CHECK(gw_add_route(gw, 0x0A01, "header_temp") == GW_OK, "route A");
    CHECK(gw_add_route(gw, 0x0B01, "header_temp") == GW_OK, "route B");
    for (unsigned i = 0; i < 20; i++) {
        chan_name(name, sizeof name, i);
        CHECK(gw_add_channel(gw, name, "u") == GW_OK, "add %s", name);
    }
    CHECK(gw_ingest(gw, 0x0A01, 81500) == GW_OK, "ingest A");
    CHECK(gw_ingest(gw, 0x0B01, 79250) == GW_OK, "ingest B");
    CHECK(gw_ingest(gw, 0x0A01, 82000) == GW_OK, "ingest A");
    expect_stats(gw, "header_temp", 3, 82000, 79250, 82000, 242750);
    expect_stats(gw, "ch000", 0, 0, 0, 0, 0);
    gw_destroy(gw);
}

static void test_config_file(void)
{
    static const char text[] =
        "# site under test\n"
        "\n"
        "channel boiler_in    degC\n"
        "route   0x0101 boiler_in\n"
        "channel boiler_out   degC   # trailing comment\n"
        "route   258 boiler_out\n"
        "channel flue_gas     degC\n"
        "route   0x0103 flue_gas\n"
        "channel feed_press   bar\n"
        "route   0x0201 feed_press\n"
        "channel steam_press  bar\n"
        "route   0x0202 steam_press\n"
        "channel drum_level   mm\n"
        "route   0x0203 drum_level\n"
        "channel o2_stack     pct\n"
        "route   0x0301 o2_stack\n"
        "channel fuel_flow    kg_h\n"
        "route   0x0302 fuel_flow\n"
        "channel air_flow     kg_h\n"
        "route   0x0303 air_flow\n"
        "channel stack_temp   degC\n"
        "route   0x0401 stack_temp\n"
        "route   0x0402 stack_temp\n";
    static const struct { uint16_t source; const char *name; } map[] = {
        { 0x0101, "boiler_in" }, { 0x0102, "boiler_out" }, { 0x0103, "flue_gas" },
        { 0x0201, "feed_press" }, { 0x0202, "steam_press" }, { 0x0203, "drum_level" },
        { 0x0301, "o2_stack" }, { 0x0302, "fuel_flow" }, { 0x0303, "air_flow" },
        { 0x0401, "stack_temp" },
    };
    gateway_t *gw = gw_create();
    unsigned bad_line = 99;

    FILE *fp = tmpfile();
    CHECK(fp != NULL, "tmpfile failed");
    if (fp == NULL) { gw_destroy(gw); return; }
    fputs(text, fp);
    rewind(fp);
    int rc = gw_load_config(gw, fp, &bad_line);
    fclose(fp);
    CHECK(rc == GW_OK && bad_line == 0, "gw_load_config returned %d, bad line %u", rc, bad_line);
    CHECK(gw_channel_count(gw) == 10 && gw_route_count(gw) == 11, "counts %lu/%lu",
          (unsigned long)gw_channel_count(gw), (unsigned long)gw_route_count(gw));

    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        CHECK(gw_ingest(gw, map[i].source, (int32_t)(1000 + i)) == GW_OK, "ingest %s", map[i].name);
        CHECK(gw_ingest(gw, map[i].source, (int32_t)(-2000 - (int32_t)i)) == GW_OK, "ingest %s", map[i].name);
    }
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        expect_stats(gw, map[i].name, 2, (int32_t)(-2000 - (int32_t)i), (int32_t)(-2000 - (int32_t)i),
                     (int32_t)(1000 + i), -1000);
    }
    gw_destroy(gw);
}

static void test_errors(void)
{
    gateway_t *gw = gw_create();
    gw_stats_t st;
    unsigned bad_line = 0;

    CHECK(gw_add_channel(gw, "a", "V") == GW_OK, "add a");
    CHECK(gw_add_channel(gw, "a", "V") == GW_EINVAL, "duplicate channel must be rejected");
    CHECK(gw_add_channel(gw, "", "V") == GW_EINVAL, "empty name must be rejected");
    CHECK(gw_add_channel(gw, "a_name_that_is_too_long", "V") == GW_EINVAL, "long name must be rejected");
    CHECK(gw_add_channel(gw, "b", "too_long_unit") == GW_EINVAL, "long unit must be rejected");
    CHECK(gw_add_route(gw, 7, "nope") == GW_ENOCHAN, "route to unknown channel");
    CHECK(gw_add_route(gw, 7, "a") == GW_OK, "route 7");
    CHECK(gw_add_route(gw, 7, "a") == GW_EINVAL, "duplicate route must be rejected");
    CHECK(gw_ingest(gw, 8, 1) == GW_ENOROUTE, "unknown source");
    CHECK(gw_unrouted(gw) == 1, "unrouted counter");
    CHECK(gw_channel_stats(gw, "nope", &st) == GW_ENOCHAN, "stats of unknown channel");

    FILE *fp = tmpfile();
    CHECK(fp != NULL, "tmpfile failed");
    if (fp != NULL) {
        fputs("channel c V\nroute 9 missing\nbogus line here\nroute 0x10000 c\nroute 9 c\n", fp);
        rewind(fp);
        int rc = gw_load_config(gw, fp, &bad_line);
        fclose(fp);
        CHECK(rc == GW_ENOCHAN && bad_line == 2, "load: rc %d, bad line %u", rc, bad_line);
        CHECK(gw_ingest(gw, 9, 5) == GW_OK, "statements after an error still apply");
    }
    gw_destroy(gw);
    gw_destroy(NULL);
}

int main(void)
{
    static const struct { const char *name; void (*fn)(void); } tests[] = {
        { "errors", test_errors },
        { "channels_then_routes", test_channels_then_routes },
        { "channel_route_pairs_small", test_pairs_small },
        { "channel_route_pairs_site", test_pairs_site },
        { "shared_channel", test_shared_channel },
        { "config_file", test_config_file },
        { "growth_while_running", test_growth_while_running },
        { "channel_route_pairs_large", test_pairs_large },
    };

    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int before = g_failed;
        printf("run  %s\n", tests[i].name);
        fflush(stdout);                       /* so the name is visible if a sanitizer aborts */
        tests[i].fn();
        printf("%-4s %s\n", (g_failed == before) ? "ok" : "FAIL", tests[i].name);
    }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
