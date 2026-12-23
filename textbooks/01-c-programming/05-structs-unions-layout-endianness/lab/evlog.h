/** Event log codec for an on-flash log. The format is specified in ../lab.md. */
#ifndef EVLOG_H
#define EVLOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EV_MARKER 0xE7u
#define EV_ERASED 0xFFu
#define EV_HEADER_SIZE 9u
#define EV_NOTE_MAX 16u
#define EV_RECORD_MAX (EV_HEADER_SIZE + EV_NOTE_MAX)

enum ev_type { EV_BOOT = 1, EV_TEMP_ALARM = 2, EV_NOTE = 3 };

struct event {
    uint16_t seq;
    uint32_t time_ms;
    uint8_t type; /* enum ev_type: selects the live member of "as" */
    union {
        struct {
            uint8_t reset_cause;
            uint32_t boot_count;
        } boot;
        struct {
            uint8_t sensor;
            int16_t temp_deci_c;
            int16_t limit_deci_c;
        } alarm;
        struct {
            uint8_t len; /* 0..EV_NOTE_MAX */
            char text[EV_NOTE_MAX]; /* not NUL-terminated */
        } note;
    } as;
};

/* TODO(lab): the RAM index is too big. Reorder the members (no packing, no
 * narrower types, no bit-fields) so that sizeof is at most 12. */
struct ev_index_entry {
    bool has_payload;
    uint32_t offset;
    uint8_t type;
    uint32_t time_ms;
    uint16_t seq;
};

enum ev_status {
    EV_OK,        /* *out and *used filled */
    EV_END,       /* no bytes left, or erased flash: end of log */
    EV_UNKNOWN,   /* well-formed record of a type this code does not know */
    EV_TRUNCATED, /* the record extends past len */
    EV_CORRUPT    /* bad marker, or a length impossible for the type */
};

/** Encode e into out[0..cap). Returns the record size, or 0 (writing nothing)
 *  if e is invalid or does not fit. */
size_t ev_encode(const struct event *e, uint8_t *out, size_t cap);

/** Decode the record at the start of in[0..len). *out is written only for
 *  EV_OK. *used is the record size for EV_OK and EV_UNKNOWN, otherwise 0. */
enum ev_status ev_decode(const uint8_t *in, size_t len, struct event *out, size_t *used);

/** Index the known records of a log, skipping unknown ones, until EV_END, a
 *  damaged record, or max entries. Returns the number of entries written.
 *  has_payload is false only for a note of length 0. */
size_t ev_scan(const uint8_t *log, size_t len, struct ev_index_entry *idx, size_t max);

#endif
