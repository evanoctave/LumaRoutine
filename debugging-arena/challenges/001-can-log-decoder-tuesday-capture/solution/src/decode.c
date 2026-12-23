/* decode.c - frames in, readable lines out. */
#include "decode.h"

#include <string.h>

#include "msgdb.h"

#define LINE_MAX_LEN 256

/* Raw value of a 1- or 2-byte big-endian signal, sign-extended when the signal is signed. */
static long signal_raw(const can_frame_t *frame, const signal_def_t *sig)
{
    unsigned long raw = frame->data[sig->start];

    if (sig->size == 2u) {
        raw = (raw << 8) | frame->data[sig->start + 1u];
    }
    if (sig->is_signed) {
        unsigned long sign_bit = 1ul << (8u * sig->size - 1u);

        if ((raw & sign_bit) != 0u) {
            return (long)raw - (long)(sign_bit << 1);
        }
    }
    return (long)raw;
}

static void print_signal(FILE *out, const can_frame_t *frame, const signal_def_t *sig)
{
    double value = (double)signal_raw(frame, sig) * sig->scale + sig->offset;

    fprintf(out, "  %s=%.*f", sig->name, sig->decimals, value);
    if (sig->unit[0] != '\0') {
        fprintf(out, " %s", sig->unit);
    }
}

decode_result_t decode_frame(const can_frame_t *frame, FILE *out, decode_stats_t *stats)
{
    const msg_def_t *msg = msgdb_find(frame->id);
    size_t           i;

    stats->frames++;

    /* Traffic the database does not describe is normal on a shared bus: count it, print
     * nothing (see decode.h). */
    if (msg == NULL) {
        stats->unknown_ids++;
        return DECODE_UNKNOWN_ID;
    }

    if (frame->dlc < msg->min_dlc) {
        stats->short_frames++;
        return DECODE_SHORT;
    }

    fprintf(out, "%.3f  %-14s", frame->timestamp, msg->name);
    for (i = 0; i < msg->signal_count; i++) {
        print_signal(out, frame, &msg->signals[i]);
    }
    fputc('\n', out);

    stats->decoded++;
    return DECODE_OK;
}

/* True for lines the log format allows but that carry no frame. */
static int is_blank_or_comment(const char *line)
{
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    return *line == '\0' || *line == '\n' || *line == '\r' || *line == '#';
}

int decode_stream(FILE *in, FILE *out, decode_stats_t *stats)
{
    char        line[LINE_MAX_LEN];
    can_frame_t frame;

    while (fgets(line, sizeof line, in) != NULL) {
        if (is_blank_or_comment(line)) {
            continue;
        }
        if (candump_parse_line(line, &frame) != 0) {
            stats->malformed_lines++;
            continue;
        }
        (void)decode_frame(&frame, out, stats);
    }
    return ferror(in) ? -1 : 0;
}

void decode_print_stats(const decode_stats_t *stats, FILE *out)
{
    fprintf(out, "frames:          %lu\n", stats->frames);
    fprintf(out, "decoded:         %lu\n", stats->decoded);
    fprintf(out, "unknown ids:     %lu\n", stats->unknown_ids);
    fprintf(out, "short frames:    %lu\n", stats->short_frames);
    fprintf(out, "malformed lines: %lu\n", stats->malformed_lines);
}
