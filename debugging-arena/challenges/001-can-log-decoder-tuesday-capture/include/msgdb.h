/**
 * @file msgdb.h
 * @brief Message database of the drive test bench: which identifiers exist on the bus and
 *        how the bytes of each message turn into engineering values.
 *
 * The table itself lives in msgdb.c and is maintained by hand from the bus specification
 * (DTB-ICD-004). All multi-byte signals on this bus are big-endian.
 */
#ifndef MSGDB_H
#define MSGDB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** One signal inside a message. value = raw * scale + offset. */
typedef struct {
    const char *name;
    uint8_t     start;        /**< index of the first data byte */
    uint8_t     size;         /**< 1 or 2 bytes */
    bool        is_signed;    /**< two's complement raw value */
    double      scale;
    double      offset;
    int         decimals;     /**< digits printed after the decimal point */
    const char *unit;
} signal_def_t;

/** One message (one CAN identifier). */
typedef struct {
    uint32_t            id;
    const char         *name;
    uint8_t             min_dlc;        /**< shortest frame that contains every signal */
    const signal_def_t *signals;
    size_t              signal_count;
} msg_def_t;

/**
 * Look a message up by CAN identifier.
 *
 * @return the definition, or NULL when the identifier is not in the database.
 */
const msg_def_t *msgdb_find(uint32_t id);

/** Number of messages in the database. */
size_t msgdb_count(void);

/** Message definition by position, 0 <= index < msgdb_count(); NULL when out of range. */
const msg_def_t *msgdb_at(size_t index);

#endif /* MSGDB_H */
