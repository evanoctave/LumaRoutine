/* datalog - CSV formatter for the thermal-chamber data logger.
 *
 * The logger owns a small table of channels. Each channel turns a raw integer sample into an
 * engineering value with a fixed-point scale and offset (no floating point: the same code runs
 * on the chamber controller, which has no FPU). The scale is given in millionths, the offset
 * and the result in thousandths of the unit:
 *
 *     value_milli = raw * scale_micro / 1000 + offset_milli
 *
 * Example: a temperature front end that reports milli-degC uses scale_micro = 1000 (x 0.001).
 *
 * Output is plain 7-bit ASCII CSV, one header line followed by one line per sample set:
 *
 *     t_ms,door_switch[bool],chamber_temp[degC]
 *     0,0,23.50
 *     1000,0,23.56
 */
#ifndef DATALOG_H
#define DATALOG_H

#include <stddef.h>
#include <stdint.h>

#define DL_MAX_CHANNELS 8
#define DL_NAME_MAX     12   /**< storage for a channel name, terminator included */
#define DL_UNIT_MAX     6    /**< storage for a unit string, terminator included */
#define DL_MAX_DECIMALS 3

enum {
    DL_OK       = 0,
    DL_ERR_ARG  = -1,   /**< NULL pointer, empty or illegal name, bad scale/decimals */
    DL_ERR_FULL = -2,   /**< channel table is full */
    DL_ERR_BUSY = -3,   /**< rows were already written; the column set is frozen */
    DL_ERR_SIZE = -4    /**< output buffer too small; nothing useful was written */
};

typedef struct {
    char    name[DL_NAME_MAX];
    int32_t scale_micro;
    int32_t offset_milli;
    char    unit[DL_UNIT_MAX];
    uint8_t decimals;
} dl_channel_t;

typedef struct {
    dl_channel_t ch[DL_MAX_CHANNELS];
    size_t       count;
    uint32_t     rows_written;
} datalog_t;

/** Reset the logger to "no channels, no rows". */
void dl_init(datalog_t *dl);

/**
 * Append a channel (a CSV column).
 *
 * @param name  Column name: letters, digits and '_' only. Names longer than DL_NAME_MAX - 1
 *              characters are truncated to DL_NAME_MAX - 1 characters.
 * @param unit  Unit text shown in the header, e.g. "degC". May be "". Units longer than
 *              DL_UNIT_MAX - 1 characters are truncated the same way.
 * @param scale_micro   Scale in 1/1 000 000; must not be 0.
 * @param offset_milli  Offset in 1/1000 of the unit.
 * @param decimals      Digits after the decimal point in the CSV, 0..DL_MAX_DECIMALS.
 * @return DL_OK, DL_ERR_ARG, DL_ERR_FULL or DL_ERR_BUSY.
 */
int dl_add_channel(datalog_t *dl, const char *name, const char *unit,
                   int32_t scale_micro, int32_t offset_milli, uint8_t decimals);

/**
 * Write the header line ("t_ms,<name>[<unit>],...\n") into out.
 * @return number of characters written (terminator not counted), or DL_ERR_ARG / DL_ERR_SIZE.
 */
int dl_format_header(const datalog_t *dl, char *out, size_t cap);

/**
 * Write one data line for the raw samples raw[0 .. count-1] into out.
 * Values are rounded half away from zero to the channel's number of decimals.
 * @return number of characters written (terminator not counted), or DL_ERR_ARG / DL_ERR_SIZE.
 */
int dl_format_row(datalog_t *dl, uint32_t t_ms, const int32_t *raw, char *out, size_t cap);

/** Index of the channel called name, or -1. */
int dl_find_channel(const datalog_t *dl, const char *name);

#endif /* DATALOG_H */
