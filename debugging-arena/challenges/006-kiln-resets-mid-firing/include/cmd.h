/**
 * @file cmd.h
 * @brief Setpoint commands sent by the HMI panel to the kiln controller.
 *
 * The panel sends one ASCII sentence per command over RS-485:
 *
 *     $<zone>,<param>,<value>,<unit>*<CS>\r\n
 *     $Z2,setpoint,1050.5,C*4D
 *
 * <CS> is two hexadecimal digits: the XOR of every byte between '$' and '*' (both excluded).
 * <value> is a decimal number with at most three fractional digits; it is stored in
 * thousandths so that the controller never needs floating point.
 */
#ifndef KILN_CMD_H
#define KILN_CMD_H

#include <stddef.h>
#include <stdint.h>

/** One decoded command. Every string is a separate heap block owned by the command. */
typedef struct kiln_cmd {
    char *zone;          /**< e.g. "Z2" */
    char *param;         /**< e.g. "setpoint", "ramp", "hold" */
    char *unit;          /**< e.g. "C", "C/h", "min" */
    int32_t value_milli; /**< value * 1000 */
} kiln_cmd_t;

typedef enum {
    CMD_OK = 0,
    CMD_ERR_FORMAT,   /**< no leading '$', no "*HH" trailer, or junk after the trailer */
    CMD_ERR_FIELD,    /**< wrong number of fields, or an empty / over-long field */
    CMD_ERR_VALUE,    /**< <value> is not a decimal number in range */
    CMD_ERR_CHECKSUM, /**< well-formed sentence whose checksum does not match */
    CMD_ERR_NOMEM,    /**< out of heap */
    CMD_STATUS_COUNT
} cmd_status_t;

/** Longest accepted field, excluding the terminator. */
#define CMD_FIELD_MAX 15

/**
 * Decode one sentence.
 *
 * @param sentence NUL-terminated line; a trailing "\r\n" or "\n" is allowed.
 * @param out      On CMD_OK receives a new command that the caller must release with
 *                 cmd_free(). On any other status it is set to NULL and the caller owns
 *                 nothing.
 */
cmd_status_t cmd_parse(const char *sentence, kiln_cmd_t **out);

/** Release a command and its strings. cmd_free(NULL) does nothing. */
void cmd_free(kiln_cmd_t *cmd);

/** XOR checksum over @p len bytes of @p body. */
uint8_t cmd_checksum(const char *body, size_t len);

/** Short printable name of a status, for logs. */
const char *cmd_status_name(cmd_status_t status);

#endif /* KILN_CMD_H */
