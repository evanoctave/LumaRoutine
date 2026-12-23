/* Tests for the CAN log decoder. Do not edit - fix the code under src/ instead. */
#include "harness.h"

#include <stdint.h>

#include "candump.h"
#include "decode.h"
#include "msgdb.h"

/* Read everything written to a tmpfile() so far into buf (NUL-terminated). */
static void slurp(FILE *f, char *buf, size_t size)
{
    size_t n;

    fflush(f);
    rewind(f);
    n = fread(buf, 1, size - 1, f);
    buf[n] = '\0';
}

static can_frame_t make_frame(double ts, uint32_t id, const uint8_t *data, uint8_t dlc)
{
    can_frame_t f;

    memset(&f, 0, sizeof f);
    f.timestamp = ts;
    f.id        = id;
    f.dlc       = dlc;
    if (dlc > 0) {
        memcpy(f.data, data, dlc);
    }
    return f;
}

static FILE *scratch_file(void)
{
    FILE *f = tmpfile();

    if (f == NULL) {
        perror("tmpfile");
        exit(2);
    }
    return f;
}

static void known_frame_is_decoded(void)
{
    const uint8_t  data[] = { 0x12, 0xC0, 0xFF, 0xB0, 0x5A };
    can_frame_t    f      = make_frame(1764583200.105, 0x180u, data, 5);
    decode_stats_t st;
    FILE          *out = scratch_file();
    char           text[512];

    memset(&st, 0, sizeof st);
    CHECK_INT(DECODE_OK, decode_frame(&f, out, &st));
    slurp(out, text, sizeof text);
    CHECK_STR("1764583200.105  BATTERY         voltage=48.00 V  current=-8.0 A  soc=45.0 %\n", text);
    CHECK_INT(1, st.frames);
    CHECK_INT(1, st.decoded);
    CHECK_INT(0, st.unknown_ids);
    fclose(out);
}

static void signed_and_offset_signals(void)
{
    /* speed -300 rpm, current -2.50 A, temp raw 25 -> -15 degC, fault 3 */
    const uint8_t  data[] = { 0xFE, 0xD4, 0xFF, 0x06, 0x19, 0x03 };
    can_frame_t    f      = make_frame(2.5, 0x100u, data, 6);
    decode_stats_t st;
    FILE          *out = scratch_file();
    char           text[512];

    memset(&st, 0, sizeof st);
    CHECK_INT(DECODE_OK, decode_frame(&f, out, &st));
    slurp(out, text, sizeof text);
    CHECK_STR("2.500  MOTOR_STATUS    speed=-300 rpm  current=-2.50 A  temp=-15 degC  fault=3\n", text);
    fclose(out);
}

static void short_frame_is_counted(void)
{
    const uint8_t  data[] = { 0x12, 0xC0 };
    can_frame_t    f      = make_frame(1.0, 0x180u, data, 2);
    decode_stats_t st;
    FILE          *out = scratch_file();
    char           text[64];

    memset(&st, 0, sizeof st);
    CHECK_INT(DECODE_SHORT, decode_frame(&f, out, &st));
    slurp(out, text, sizeof text);
    CHECK_STR("", text);
    CHECK_INT(1, st.frames);
    CHECK_INT(1, st.short_frames);
    CHECK_INT(0, st.decoded);
    fclose(out);
}

static void every_database_message_decodes(void)
{
    const uint8_t  data[CAN_MAX_DLC] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    decode_stats_t st;
    FILE          *out = scratch_file();
    size_t         i;

    memset(&st, 0, sizeof st);
    CHECK(msgdb_count() >= 4);
    for (i = 0; i < msgdb_count(); i++) {
        const msg_def_t *m = msgdb_at(i);
        can_frame_t      f;

        CHECK(m != NULL);
        if (m == NULL) {
            break;
        }
        f = make_frame(0.0, m->id, data, CAN_MAX_DLC);
        CHECK_INT(DECODE_OK, decode_frame(&f, out, &st));
    }
    CHECK_INT((long long)msgdb_count(), st.decoded);
    fclose(out);
}

static void frame_from_a_node_not_in_the_database(void)
{
    const uint8_t  data[] = { 0x03, 0xF9, 0x00, 0xF9, 0x04 };
    can_frame_t    f      = make_frame(1764583200.473, 0x310u, data, 5);
    decode_stats_t st;
    FILE          *out = scratch_file();
    char           text[64];

    memset(&st, 0, sizeof st);
    CHECK_INT(DECODE_UNKNOWN_ID, decode_frame(&f, out, &st));
    slurp(out, text, sizeof text);
    CHECK_STR("", text);
    CHECK_INT(1, st.frames);
    CHECK_INT(1, st.unknown_ids);
    CHECK_INT(0, st.decoded);
    CHECK_INT(0, st.short_frames);
    fclose(out);
}

static void assorted_foreign_identifiers(void)
{
    static const uint32_t ids[] = { 0x000u, 0x0FFu, 0x101u, 0x181u, 0x2A1u, 0x7FFu, 0x18FF50E5u };
    const uint8_t         data[CAN_MAX_DLC] = { 0 };
    decode_stats_t        st;
    FILE                 *out = scratch_file();
    char                  text[64];
    size_t                i;

    memset(&st, 0, sizeof st);
    for (i = 0; i < sizeof ids / sizeof ids[0]; i++) {
        /* dlc 0, 1, 2 ... so that short and full frames are both covered */
        can_frame_t f = make_frame((double)i, ids[i], data, (uint8_t)(i % (CAN_MAX_DLC + 1u)));

        CHECK_INT(DECODE_UNKNOWN_ID, decode_frame(&f, out, &st));
    }
    slurp(out, text, sizeof text);
    CHECK_STR("", text);
    CHECK_INT(7, st.frames);
    CHECK_INT(7, st.unknown_ids);
    CHECK_INT(0, st.decoded);
    CHECK_INT(0, st.short_frames);
    fclose(out);
}

static void whole_log_with_foreign_traffic(void)
{
    static const char log[] =
        "# rig B\n"
        "(10.000000) can0 120#012C01\n"
        "(10.002000) can0 310#03F900F904\n"
        "\n"
        "(10.004000) can0 2A0#00D74D\n"
        "this line is not a frame\n"
        "(10.006000) can0 7E8#0641000000000000\n"
        "(10.008000) can0 180#12C0\n"
        "(10.010000) can0 120#FED400\n";
    static const char expected[] =
        "10.000  MOTOR_SETPOINT  speed=300 rpm  enable=1\n"
        "10.004  AMBIENT         temp=21.5 degC  humidity=38.5 %\n"
        "10.010  MOTOR_SETPOINT  speed=-300 rpm  enable=0\n";
    decode_stats_t st;
    FILE          *in  = scratch_file();
    FILE          *out = scratch_file();
    char           text[1024];

    fputs(log, in);
    rewind(in);

    memset(&st, 0, sizeof st);
    CHECK_INT(0, decode_stream(in, out, &st));
    slurp(out, text, sizeof text);
    CHECK_STR(expected, text);
    CHECK_INT(6, st.frames);
    CHECK_INT(3, st.decoded);
    CHECK_INT(2, st.unknown_ids);
    CHECK_INT(1, st.short_frames);
    CHECK_INT(1, st.malformed_lines);
    fclose(in);
    fclose(out);
}

int main(void)
{
    RUN_CASE(known_frame_is_decoded);
    RUN_CASE(signed_and_offset_signals);
    RUN_CASE(short_frame_is_counted);
    RUN_CASE(every_database_message_decodes);
    RUN_CASE(frame_from_a_node_not_in_the_database);
    RUN_CASE(assorted_foreign_identifiers);
    RUN_CASE(whole_log_with_foreign_traffic);
    return h_report();
}
