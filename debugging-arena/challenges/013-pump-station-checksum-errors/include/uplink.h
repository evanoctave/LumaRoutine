/* uplink - transmit queue of a telemetry gateway.
 *
 * The gateway of a pump station collects readings from its field sensors and reports them to
 * the control room over a slow radio modem. Each reading becomes one text sentence in the style
 * of NMEA 0183:
 *
 *     $GWTLM,<station>,<value>,<unit>,<quality>,<channel>*hh\r\n
 *
 *   <value>    fixed point with three decimals, e.g. 12.500 or -0.412
 *   <quality>  one character: 'A' valid, 'S' substituted, 'F' sensor fault
 *   <channel>  channel label as typed in by the installer; it is the last field on purpose,
 *              so that an over-long label can be cut without losing the measurement
 *   hh         two upper-case hex digits: XOR of every character between '$' and '*'
 *
 * Sentences wait in a small ring of fixed-size slots until the modem task has sent them; a slot
 * holds what fits into one modem packet.
 * No dynamic memory: the same file is built into the gateway firmware.
 */
#ifndef UPLINK_H
#define UPLINK_H

#include <stddef.h>
#include <stdint.h>

#define UPLINK_SLOTS        8
#define UPLINK_TEXT_MAX     48   /**< storage of one sentence, terminator included: one modem packet */
#define UPLINK_TRAILER_LEN  5    /**< '*', two hex digits, CR, LF */
/** Longest sentence body (the characters between '$' and '*') that fits a slot. */
#define UPLINK_BODY_MAX     (UPLINK_TEXT_MAX - 1 - UPLINK_TRAILER_LEN - 1)

enum {
    UPLINK_OK         = 0,
    UPLINK_ERR_ARG    = -1,   /**< NULL argument or a text field containing ',' '*' '$' or control characters */
    UPLINK_ERR_FULL   = -2,   /**< no free slot; the reading was dropped and counted */
    UPLINK_ERR_FORMAT = -3    /**< the C library refused to format the sentence */
};

typedef struct {
    const char *channel;       /**< channel label as configured by the installer */
    int32_t     value_milli;   /**< value in 1/1000 of the unit */
    const char *unit;
    char        quality;       /**< 'A', 'S' or 'F' */
} uplink_reading_t;

typedef struct {
    char     text[UPLINK_TEXT_MAX];   /**< complete sentence, NUL-terminated */
    uint16_t len;                     /**< strlen(text) */
    uint8_t  retries;
    uint8_t  priority;                /**< 1 for readings that are not 'A' */
    uint32_t enqueued_ms;
} uplink_slot_t;

typedef struct {
    const char   *station;            /**< station id; not copied, must outlive the queue */
    uint8_t       head;               /**< index of the oldest queued sentence */
    uint8_t       count;              /**< number of queued sentences */
    uplink_slot_t slot[UPLINK_SLOTS];
    uint32_t      queued;             /**< sentences accepted since init */
    uint32_t      sent;               /**< sentences handed to the modem (uplink_pop) */
    uint32_t      dropped;            /**< readings rejected because the queue was full */
    uint32_t      truncated;          /**< sentences whose body had to be cut */
} uplink_t;

/**
 * Initialise the queue. station is the station id, 1 to 8 characters; the string is not copied.
 * @return UPLINK_OK or UPLINK_ERR_ARG.
 */
int uplink_init(uplink_t *u, const char *station);

/**
 * Format one reading and append it to the queue.
 *
 * A sentence never exceeds its slot. If the body would be longer than UPLINK_BODY_MAX
 * characters it is cut after UPLINK_BODY_MAX characters, `truncated` is incremented, and the
 * sentence is still complete and valid: '$', the cut body, '*', the checksum of the cut body,
 * CR, LF. A body of exactly UPLINK_BODY_MAX characters is not a truncation.
 *
 * @return UPLINK_OK (also when the body was cut), UPLINK_ERR_ARG, UPLINK_ERR_FULL or
 *         UPLINK_ERR_FORMAT. Nothing is queued on error.
 */
int uplink_queue_reading(uplink_t *u, const uplink_reading_t *r, uint32_t now_ms);

/**
 * Oldest queued sentence, or NULL if the queue is empty. *len receives its length in
 * characters. The pointer stays valid until uplink_pop().
 */
const char *uplink_peek(const uplink_t *u, size_t *len);

/** Remove the oldest sentence after the modem has accepted it. No effect on an empty queue. */
void uplink_pop(uplink_t *u);

/** XOR of the n characters starting at body. */
uint8_t uplink_checksum(const char *body, size_t n);

/**
 * Check a received sentence the way the control room does: starts with '$', ends with
 * "*hh\r\n", printable ASCII in between, checksum matches.
 * @return 1 if the sentence is valid, 0 otherwise.
 */
int uplink_sentence_is_valid(const char *s, size_t len);

#endif /* UPLINK_H */
