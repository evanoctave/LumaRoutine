/* nmea.c - GGA / RMC sentence parser. */
#include "nmea.h"

#include <stdlib.h>
#include <string.h>

/* Number of commas in the shortest legal sentence of each type. */
#define GGA_MIN_COMMAS 14
#define RMC_MIN_COMMAS 11

uint8_t nmea_checksum(const char *sentence)
{
    uint8_t sum = 0;

    if (*sentence == '$') {
        sentence++;
    }
    while (*sentence != '\0' && *sentence != '*') {
        sum ^= (uint8_t)*sentence++;
    }
    return sum;
}

static int count_commas(const char *s)
{
    int n = 0;

    for (; *s != '\0'; s++) {
        if (*s == ',') {
            n++;
        }
    }
    return n;
}

static long to_long(const char *field)
{
    return strtol(field, NULL, 10);
}

static double to_double(const char *field)
{
    return strtod(field, NULL);
}

/* NMEA writes angles as (d)ddmm.mmmm: whole degrees, then minutes with a fraction. */
static double to_degrees(const char *value, const char *hemisphere)
{
    double raw     = strtod(value, NULL);
    long   degrees = (long)(raw / 100.0);
    double minutes = raw - (double)degrees * 100.0;
    double result  = (double)degrees + minutes / 60.0;

    if (hemisphere[0] == 'S' || hemisphere[0] == 'W') {
        result = -result;
    }
    return result;
}

/* $--GGA,time,lat,N/S,lon,E/W,quality,sats,hdop,alt,M,geoid,M,age,station */
static void parse_gga(char *body, nmea_fix_t *out)
{
    const char *time_s;
    const char *lat;
    const char *ns;
    const char *lon;
    const char *ew;
    const char *quality;
    const char *sats;
    const char *hdop;
    const char *alt;

    (void)strtok(body, ",");               /* address field, checked by the caller */
    time_s  = strtok(NULL, ",");
    lat     = strtok(NULL, ",");
    ns      = strtok(NULL, ",");
    lon     = strtok(NULL, ",");
    ew      = strtok(NULL, ",");
    quality = strtok(NULL, ",");
    sats    = strtok(NULL, ",");
    hdop    = strtok(NULL, ",");
    alt     = strtok(NULL, ",");

    out->type        = NMEA_TYPE_GGA;
    out->quality     = (int)to_long(quality);
    out->has_fix     = out->quality > 0;
    out->time_hhmmss = to_long(time_s);
    out->lat_deg     = to_degrees(lat, ns);
    out->lon_deg     = to_degrees(lon, ew);
    out->satellites  = (int)to_long(sats);
    out->hdop        = to_double(hdop);
    out->altitude_m  = to_double(alt);
}

/* $--RMC,time,status,lat,N/S,lon,E/W,speed,course,date,magvar,E/W[,mode] */
static void parse_rmc(char *body, nmea_fix_t *out)
{
    const char *time_s;
    const char *status;
    const char *lat;
    const char *ns;
    const char *lon;
    const char *ew;
    const char *speed;
    const char *course;
    const char *date;

    (void)strtok(body, ",");
    time_s = strtok(NULL, ",");
    status = strtok(NULL, ",");
    lat    = strtok(NULL, ",");
    ns     = strtok(NULL, ",");
    lon    = strtok(NULL, ",");
    ew     = strtok(NULL, ",");
    speed  = strtok(NULL, ",");
    course = strtok(NULL, ",");
    date   = strtok(NULL, ",");

    out->type        = NMEA_TYPE_RMC;
    out->time_hhmmss = to_long(time_s);
    out->has_fix     = status[0] == 'A';
    out->lat_deg     = to_degrees(lat, ns);
    out->lon_deg     = to_degrees(lon, ew);
    out->speed_knots = to_double(speed);
    out->course_deg  = to_double(course);
    out->date_ddmmyy = to_long(date);
}

nmea_status_t nmea_parse(const char *sentence, nmea_fix_t *out)
{
    char        body[NMEA_MAX_LEN + 1u];
    const char *star;
    char       *end;
    size_t      len;
    size_t      body_len;
    unsigned long stated;

    /* Strip CR / LF, check the frame: '$' ... '*' HH */
    len = strlen(sentence);
    while (len > 0 && (sentence[len - 1] == '\n' || sentence[len - 1] == '\r')) {
        len--;
    }
    if (len < 9u || len > NMEA_MAX_LEN || sentence[0] != '$') {
        return NMEA_ERR_FORMAT;
    }
    star = memchr(sentence, '*', len);
    if (star == NULL || (size_t)(star - sentence) + 3u != len) {
        return NMEA_ERR_CHECKSUM;
    }
    stated = strtoul(star + 1, &end, 16);
    if (end != star + 3 || stated != nmea_checksum(sentence)) {
        return NMEA_ERR_CHECKSUM;
    }

    /* Private, writable copy of what is between '$' and '*'. */
    body_len = (size_t)(star - sentence) - 1u;
    memcpy(body, sentence + 1, body_len);
    body[body_len] = '\0';

    /* Address field: two-letter talker, three-letter type, then the first comma. */
    if (body_len < 6u || body[5] != ',') {
        return NMEA_ERR_FORMAT;
    }

    memset(out, 0, sizeof *out);
    if (memcmp(body + 2, "GGA", 3) == 0) {
        if (count_commas(body) < GGA_MIN_COMMAS) {
            return NMEA_ERR_FORMAT;
        }
        parse_gga(body, out);
        return NMEA_OK;
    }
    if (memcmp(body + 2, "RMC", 3) == 0) {
        if (count_commas(body) < RMC_MIN_COMMAS) {
            return NMEA_ERR_FORMAT;
        }
        parse_rmc(body, out);
        return NMEA_OK;
    }
    return NMEA_ERR_UNSUPPORTED;
}
