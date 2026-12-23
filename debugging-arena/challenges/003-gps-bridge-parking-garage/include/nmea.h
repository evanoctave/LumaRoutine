/**
 * @file nmea.h
 * @brief Parser for the two NMEA 0183 sentences the tracker uses: GGA (position fix) and
 *        RMC (recommended minimum: position, speed, course, date).
 *
 * A sentence is one line of ASCII:
 *
 *     $GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*42
 *     ^ ^^^^^ fields separated by commas ...                           ^ ^^ checksum
 *     | address: talker (GP, GN, GL ...) + sentence type               '*'
 *     start
 *
 * The checksum is the XOR of every character between '$' and '*', written as two hex digits.
 *
 * Fields are identified by POSITION. A receiver that cannot provide a value sends an empty
 * field - two commas with nothing between them - and keeps every comma, so the number of
 * fields in a sentence never changes. In particular a receiver without a satellite fix
 * keeps sending GGA and RMC once a second with the position fields empty.
 */
#ifndef NMEA_H
#define NMEA_H

#include <stdbool.h>
#include <stdint.h>

/** Longest sentence accepted, including '$' and the checksum, excluding CR/LF. */
#define NMEA_MAX_LEN 96u

typedef enum {
    NMEA_OK              = 0,
    NMEA_ERR_FORMAT      = -1,   /**< not a sentence, too long, or too few fields for its type */
    NMEA_ERR_CHECKSUM    = -2,   /**< checksum missing or wrong */
    NMEA_ERR_UNSUPPORTED = -3    /**< well-formed sentence of a type other than GGA / RMC */
} nmea_status_t;

typedef enum { NMEA_TYPE_NONE = 0, NMEA_TYPE_GGA, NMEA_TYPE_RMC } nmea_type_t;

/** Decoded content of one GGA or RMC sentence. */
typedef struct {
    nmea_type_t type;
    bool        has_fix;       /**< GGA: quality > 0.  RMC: status field is 'A'. */
    long        time_hhmmss;   /**< UTC time of day, e.g. 123519; fraction dropped */
    double      lat_deg;       /**< decimal degrees, north positive */
    double      lon_deg;       /**< decimal degrees, east positive */

    int         quality;       /**< GGA: 0 = no fix, 1 = GPS, 2 = differential ... */
    int         satellites;    /**< GGA: satellites in use */
    double      hdop;          /**< GGA: horizontal dilution of precision */
    double      altitude_m;    /**< GGA: antenna altitude above mean sea level */

    double      speed_knots;   /**< RMC: speed over ground */
    double      course_deg;    /**< RMC: course over ground, degrees true */
    long        date_ddmmyy;   /**< RMC: UTC date, e.g. 81226 for 8 December 2026 */
} nmea_fix_t;

/**
 * Parse one sentence.
 *
 * @param sentence  NUL-terminated line; a trailing CR and/or LF is allowed. Not modified.
 * @param out       Receives the decoded fields when NMEA_OK is returned. Members that do not
 *                  belong to the sentence type are 0.
 *
 * Empty fields are legal (see the file comment) and are never an error: an empty numeric
 * field reads as 0 (0.0), an empty hemisphere reads as north / east, and every field that
 * IS present is reported from its own position. A GGA or RMC sentence from a receiver
 * without a fix therefore parses to NMEA_OK with `has_fix == false`.
 *
 * @return NMEA_OK, or one of the NMEA_ERR_ codes (then @p out is not meaningful).
 */
nmea_status_t nmea_parse(const char *sentence, nmea_fix_t *out);

/** XOR checksum of a sentence body: the characters after '$' up to (not including) '*' or
 *  the end of the string. A leading '$' is skipped. */
uint8_t nmea_checksum(const char *sentence);

#endif /* NMEA_H */
