/* Tests for the GPS bridge. Do not edit - fix the code under src/ instead. */
#include "harness.h"

#include "bridge.h"
#include "nmea.h"

/* Frame a sentence body with '$', '*' and the correct checksum. */
static const char *frame(const char *body)
{
    static char line[160];

    snprintf(line, sizeof line, "$%s*%02X\r\n", body, (unsigned)nmea_checksum(body));
    return line;
}

static void gga_with_fix(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_OK, nmea_parse(frame("GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,"), &f));
    CHECK(f.has_fix);
    CHECK_INT(123519, f.time_hhmmss);
    CHECK_NEAR(48.1173, f.lat_deg, 1e-6);
    CHECK_NEAR(11.516667, f.lon_deg, 1e-6);
    CHECK_INT(8, f.satellites);
    CHECK_NEAR(545.4, f.altitude_m, 1e-9);
}

static void gga_without_fix(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_OK, nmea_parse(frame("GNGGA,070102.00,,,,,0,03,,,,,,,"), &f));
    CHECK(!f.has_fix);
    CHECK_INT(70102, f.time_hhmmss);
    CHECK_INT(0, f.quality);
    CHECK_INT(3, f.satellites);
    CHECK_NEAR(0.0, f.lat_deg, 0.0);
    CHECK_NEAR(0.0, f.altitude_m, 0.0);
}

static void rmc_void(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_OK, nmea_parse(frame("GPRMC,235959.00,V,,,,,,,311226,,,N"), &f));
    CHECK(!f.has_fix);
    CHECK_INT(235959, f.time_hhmmss);
    CHECK_INT(311226, f.date_ddmmyy);
}

static void rmc_standing_still_has_no_course(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_OK, nmea_parse(frame("GPRMC,101010.00,A,3351.000,S,15112.000,E,0.0,,090127,,,A"), &f));
    CHECK(f.has_fix);
    CHECK_NEAR(-33.85, f.lat_deg, 1e-6);
    CHECK_NEAR(151.2, f.lon_deg, 1e-6);
    CHECK_NEAR(0.0, f.course_deg, 0.0);
    CHECK_INT(90127, f.date_ddmmyy);
}

static void gga_fields_keep_their_positions(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_OK, nmea_parse(frame("GPGGA,080000.00,4807.038,N,01131.000,W,2,11,,312.5,M,,M,,"), &f));
    CHECK(f.has_fix);
    CHECK_INT(11, f.satellites);
    CHECK_NEAR(0.0, f.hdop, 0.0);
    CHECK_NEAR(312.5, f.altitude_m, 1e-9);
    CHECK_NEAR(-11.516667, f.lon_deg, 1e-6);
}

static void stream_through_an_outage(void)
{
    static const char *const bodies[] = {
        "GPGGA,164214.00,4807.0698,N,01131.2382,E,1,04,3.4,543.3,M,46.9,M,,",
        "GPGGA,164215.00,,,,,0,00,99.99,,,,,,",
        "GPRMC,164215.00,V,,,,,,,081226,,,N",
        "GPGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99",
        "GPGGA,164216.00,,,,,0,00,,,,,,,",
        "GPRMC,164230.00,A,4807.0700,N,01131.2400,E,3.0,,081226,,,A",
    };
    static const char expected[] =
        "POS 164214 48.117830 11.520637 alt=543.3 sats=4 q=1\n"
        "NOPOS 164215 sats=0 q=0\n"
        "NOPOS 164216 sats=0 q=0\n"
        "VEL 164230 speed=3.0 course=0.0 date=081226\n";
    bridge_t b;
    char     text[512];
    size_t   n;
    FILE    *out = tmpfile();

    if (out == NULL) {
        perror("tmpfile");
        exit(2);
    }
    bridge_init(&b);
    for (size_t i = 0; i < sizeof bodies / sizeof bodies[0]; i++) {
        bridge_feed(&b, frame(bodies[i]), out);
    }
    fflush(out);
    rewind(out);
    n = fread(text, 1, sizeof text - 1, out);
    text[n] = '\0';
    fclose(out);

    CHECK_STR(expected, text);
    CHECK_INT(6, b.lines);
    CHECK_INT(1, b.positions);
    CHECK_INT(2, b.no_positions);
    CHECK_INT(1, b.velocities);
    CHECK_INT(1, b.void_rmc);
    CHECK_INT(1, b.unsupported);
    CHECK_INT(0, b.rejected);
}

static void damaged_lines_are_rejected(void)
{
    nmea_fix_t f;

    CHECK_INT(NMEA_ERR_CHECKSUM, nmea_parse("$GPGGA,164215.00,,,,,0,00,99.99,,,,,,*00", &f));
    CHECK_INT(NMEA_ERR_FORMAT, nmea_parse("garbage", &f));
    CHECK_INT(NMEA_ERR_FORMAT, nmea_parse(frame("GPGGA,164215.00,,,0"), &f));
}

int main(void)
{
    RUN_CASE(gga_with_fix);
    RUN_CASE(gga_without_fix);
    RUN_CASE(rmc_void);
    RUN_CASE(rmc_standing_still_has_no_course);
    RUN_CASE(gga_fields_keep_their_positions);
    RUN_CASE(stream_through_an_outage);
    RUN_CASE(damaged_lines_are_rejected);
    return h_report();
}
