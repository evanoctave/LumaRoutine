/**
 * @file test_link.c
 * @brief Tests for the command decoder and the command link. READ-ONLY: do not edit.
 *
 * The heap checks use memtrack's live-block counter: whatever an operation allocates must be
 * released again by the time its owner is destroyed, whatever the input looked like.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "cmd.h"
#include "link.h"
#include "memtrack.h"

/* Build "$body*CS\r\n" with a correct checksum. */
static const char *sentence(const char *body)
{
    static char line[128];
    snprintf(line, sizeof line, "$%s*%02X\r\n", body, cmd_checksum(body, strlen(body)));
    return line;
}

/* Same, but with a checksum that is wrong by `delta`. */
static const char *sentence_bad_sum(const char *body, unsigned delta)
{
    static char line[128];
    snprintf(line, sizeof line, "$%s*%02X\r\n", body,
             (unsigned)(cmd_checksum(body, strlen(body)) ^ delta) & 0xFFu);
    return line;
}

static void test_decodes_a_valid_command(void)
{
    kiln_cmd_t *cmd = NULL;
    CHECK_EQ(CMD_OK, cmd_parse(sentence("Z2,setpoint,1050.5,C"), &cmd));
    CHECK(cmd != NULL);
    if (cmd != NULL) {
        CHECK(strcmp(cmd->zone, "Z2") == 0);
        CHECK(strcmp(cmd->param, "setpoint") == 0);
        CHECK(strcmp(cmd->unit, "C") == 0);
        CHECK_EQ(1050500, cmd->value_milli);
    }
    cmd_free(cmd);

    CHECK_EQ(CMD_OK, cmd_parse("$Z1,ramp,-12.125,C/h*7B", &cmd));
    if (cmd != NULL) {
        CHECK_EQ(-12125, cmd->value_milli);
        CHECK(strcmp(cmd->unit, "C/h") == 0);
    }
    cmd_free(cmd);

    CHECK_EQ(CMD_OK, cmd_parse(sentence("Z4,hold,30,min"), &cmd));
    if (cmd != NULL) {
        CHECK_EQ(30000, cmd->value_milli);
    }
    cmd_free(cmd);
}

static void test_rejects_bad_sentences(void)
{
    static const struct {
        const char *line;
        cmd_status_t expected;
    } cases[] = {
        {"Z2,setpoint,1050.5,C*16", CMD_ERR_FORMAT},      /* no '$' */
        {"$Z2,setpoint,1050.5,C", CMD_ERR_FORMAT},        /* no trailer */
        {"$Z2,setpoint,1050.5,C*4", CMD_ERR_FORMAT},      /* one checksum digit */
        {"$Z2,setpoint,1050.5,C*4G", CMD_ERR_FORMAT},     /* not hexadecimal */
        {"$Z2,setpoint,1050.5,C*16 junk", CMD_ERR_FORMAT},
        {"$Z2,setpoint,1050.5*00", CMD_ERR_FIELD},        /* three fields */
        {"$Z2,setpoint,1050.5,C,extra*00", CMD_ERR_FIELD},
        {"$Z2,,1050.5,C*00", CMD_ERR_FIELD},              /* empty field */
        {"$Z2,setpoint,1050.5,*00", CMD_ERR_FIELD},
        {"$Z2,a-parameter-name-that-is-too-long,1,C*00", CMD_ERR_FIELD},
        {"$Z2,setpoint,10x0.5,C*00", CMD_ERR_VALUE},
        {"$Z2,setpoint,.5,C*00", CMD_ERR_VALUE},
        {"$Z2,setpoint,1050.,C*00", CMD_ERR_VALUE},
        {"$Z2,setpoint,99999,C*00", CMD_ERR_VALUE},       /* out of range */
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        kiln_cmd_t *cmd = (kiln_cmd_t *)&cases; /* must be overwritten with NULL */
        cmd_status_t status = cmd_parse(cases[i].line, &cmd);
        if (status != cases[i].expected) {
            printf("    case %lu: \"%s\" -> %s\n", (unsigned long)i, cases[i].line,
                    cmd_status_name(status));
        }
        CHECK_EQ(cases[i].expected, status);
        CHECK(cmd == NULL);
    }

    kiln_cmd_t *cmd = (kiln_cmd_t *)&cases;
    CHECK_EQ(CMD_ERR_CHECKSUM, cmd_parse(sentence_bad_sum("Z2,setpoint,1050.5,C", 0x01), &cmd));
    CHECK(cmd == NULL);
    CHECK_EQ(CMD_ERR_CHECKSUM, cmd_parse(sentence_bad_sum("Z3,hold,45,min", 0x80), &cmd));
    CHECK(cmd == NULL);
}

static void test_queue_order_and_overrun(void)
{
    cmd_link_t *link = link_create(3);
    CHECK(link != NULL);
    if (link == NULL) {
        return;
    }
    CHECK_EQ(CMD_OK, link_receive_line(link, sentence("Z1,setpoint,100,C")));
    CHECK_EQ(CMD_OK, link_receive_line(link, sentence("Z1,setpoint,200,C")));
    CHECK_EQ(CMD_OK, link_receive_line(link, sentence("Z1,setpoint,300,C")));
    CHECK_EQ(CMD_OK, link_receive_line(link, sentence("Z1,setpoint,400,C")));
    CHECK_EQ(3, link_pending(link));
    CHECK_EQ(1, link_overruns(link));

    kiln_cmd_t *cmd = link_next_command(link);
    CHECK(cmd != NULL && cmd->value_milli == 200000); /* 100 was discarded as stale */
    cmd_free(cmd);
    cmd = link_next_command(link);
    CHECK(cmd != NULL && cmd->value_milli == 300000);
    cmd_free(cmd);
    CHECK_EQ(1, link_pending(link));
    CHECK_EQ(4, link_count(link, CMD_OK));
    link_destroy(link); /* one command (400) is still queued */
}

/* One shift of a firing as the controller sees it: mostly good commands, and every kind of
 * damaged line that has been captured on the RS-485 bus. */
static void feed_one_shift(cmd_link_t *link, unsigned shift)
{
    char body[64];

    for (unsigned i = 0; i < 40; i++) {
        unsigned n = shift * 40 + i;
        snprintf(body, sizeof body, "Z%u,setpoint,%u.%u,C", 1 + n % 4, 600 + n % 700, n % 10);

        switch (n % 8) {
        case 3:
            CHECK_EQ(CMD_ERR_CHECKSUM,
                     link_receive_line(link, sentence_bad_sum(body, 1u << (n % 7))));
            break;
        case 5:
            body[1] = ','; /* "Z,,setpoint..." -> empty field and one field too many */
            CHECK_EQ(CMD_ERR_FIELD, link_receive_line(link, sentence(body)));
            break;
        case 6:
            snprintf(body, sizeof body, "Z%u,setpoint,6?0.5,C", 1 + n % 4);
            CHECK_EQ(CMD_ERR_VALUE, link_receive_line(link, sentence(body)));
            break;
        case 7:
            CHECK_EQ(CMD_ERR_FORMAT, link_receive_line(link, body)); /* framing lost */
            break;
        default:
            CHECK_EQ(CMD_OK, link_receive_line(link, sentence(body)));
            break;
        }

        /* The control loop takes at most one command per cycle. */
        if (i % 2 == 0) {
            cmd_free(link_next_command(link));
        }
    }
}

static void test_heap_returns_to_baseline(void)
{
    size_t baseline = mt_live_blocks();

    cmd_link_t *link = link_create(8);
    CHECK(link != NULL);
    if (link == NULL) {
        return;
    }
    for (unsigned shift = 0; shift < 25; shift++) {
        feed_one_shift(link, shift);
    }
    unsigned long lines = 0;
    for (int s = 0; s < CMD_STATUS_COUNT; s++) {
        lines += link_count(link, (cmd_status_t)s);
    }
    CHECK_EQ(1000, lines);
    CHECK_EQ(0, link_count(link, CMD_ERR_NOMEM));
    link_destroy(link);

    size_t after = mt_live_blocks();
    if (after != baseline) {
        printf("    heap: %lu block(s) / %lu byte(s) still allocated after %lu lines and "
               "link_destroy() (baseline %lu)\n",
               (unsigned long)after, (unsigned long)mt_live_bytes(), lines,
               (unsigned long)baseline);
    }
    CHECK_EQ(baseline, after);
}

/* The decoder on its own: nothing may stay allocated after a line has been handled and the
 * resulting command (if any) has been freed -- for every line, good or bad. */
static void test_decoder_owns_nothing_afterwards(void)
{
    static const char *const bodies[] = {
        "Z1,setpoint,950,C", "Z2,ramp,150.5,C/h", "Z3,hold,45,min", "Z4,setpoint,1222.125,C",
    };
    size_t baseline = mt_live_blocks();
    unsigned leaking_lines = 0;

    for (unsigned n = 0; n < 400; n++) {
        const char *body = bodies[n % 4];
        char damaged[64];
        const char *line;

        switch (n % 5) {
        case 0: line = sentence(body); break;
        case 1: line = sentence_bad_sum(body, 1u + n % 255u); break;
        case 2:
            snprintf(damaged, sizeof damaged, "%s", body);
            damaged[strlen(damaged) - 1] = ','; /* empty last field */
            line = sentence(damaged);
            break;
        case 3:
            snprintf(damaged, sizeof damaged, "%s", body);
            *strrchr(damaged, ',') = ';'; /* separator hit by noise */
            line = sentence(damaged);
            break;
        default: line = body; break; /* no framing at all */
        }

        kiln_cmd_t *cmd = NULL;
        cmd_status_t status = cmd_parse(line, &cmd);
        CHECK((status == CMD_OK) == (cmd != NULL));
        cmd_free(cmd);
        if (mt_live_blocks() != baseline) {
            leaking_lines++;
            baseline = mt_live_blocks(); /* count lines, not blocks */
        }
    }
    if (leaking_lines != 0) {
        printf("    heap: %u of 400 lines left memory allocated behind them\n",
                leaking_lines);
    }
    CHECK_EQ(0, leaking_lines);
}

int main(void)
{
    RUN(test_decodes_a_valid_command);
    RUN(test_rejects_bad_sentences);
    RUN(test_queue_order_and_overrun);
    RUN(test_heap_returns_to_baseline);
    RUN(test_decoder_owns_nothing_afterwards);
    return check_report();
}
