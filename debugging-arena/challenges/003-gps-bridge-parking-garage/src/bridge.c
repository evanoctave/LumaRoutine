/* bridge.c - receiver sentences in, uplink records out. */
#include "bridge.h"

#include <string.h>

void bridge_init(bridge_t *b)
{
    memset(b, 0, sizeof *b);
}

static void emit_gga(bridge_t *b, const nmea_fix_t *fix, FILE *out)
{
    if (fix->has_fix) {
        fprintf(out, "POS %06ld %.6f %.6f alt=%.1f sats=%d q=%d\n", fix->time_hhmmss,
                fix->lat_deg, fix->lon_deg, fix->altitude_m, fix->satellites, fix->quality);
        b->positions++;
    } else {
        fprintf(out, "NOPOS %06ld sats=%d q=%d\n", fix->time_hhmmss, fix->satellites,
                fix->quality);
        b->no_positions++;
    }
}

static void emit_rmc(bridge_t *b, const nmea_fix_t *fix, FILE *out)
{
    if (!fix->has_fix) {
        b->void_rmc++;
        return;
    }
    fprintf(out, "VEL %06ld speed=%.1f course=%.1f date=%06ld\n", fix->time_hhmmss,
            fix->speed_knots, fix->course_deg, fix->date_ddmmyy);
    b->velocities++;
}

void bridge_feed(bridge_t *b, const char *line, FILE *out)
{
    nmea_fix_t fix;

    b->lines++;
    switch (nmea_parse(line, &fix)) {
    case NMEA_OK:
        if (fix.type == NMEA_TYPE_GGA) {
            emit_gga(b, &fix, out);
        } else {
            emit_rmc(b, &fix, out);
        }
        break;
    case NMEA_ERR_UNSUPPORTED:
        b->unsupported++;
        break;
    case NMEA_ERR_FORMAT:
    case NMEA_ERR_CHECKSUM:
        b->rejected++;
        break;
    }
}

void bridge_report(const bridge_t *b, FILE *out)
{
    fprintf(out, "lines:        %lu\n", b->lines);
    fprintf(out, "positions:    %lu\n", b->positions);
    fprintf(out, "no position:  %lu\n", b->no_positions);
    fprintf(out, "velocities:   %lu\n", b->velocities);
    fprintf(out, "void RMC:     %lu\n", b->void_rmc);
    fprintf(out, "unsupported:  %lu\n", b->unsupported);
    fprintf(out, "rejected:     %lu\n", b->rejected);
}
