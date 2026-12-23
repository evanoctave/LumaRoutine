/**
 * @file cmd.c
 * @brief Decoder for HMI command sentences (see cmd.h for the wire format).
 */
#include "cmd.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

#include "memtrack.h"

/* Largest magnitude accepted for <value>, in thousandths (2000.000). */
#define VALUE_LIMIT_MILLI 2000000L

uint8_t cmd_checksum(const char *body, size_t len)
{
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum ^= (uint8_t)body[i];
    }
    return sum;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/*
 * Copy the field that starts at *cursor and ends at the next ',' (or at `end`) into a new
 * heap string, and move *cursor past the separator.
 */
static cmd_status_t take_field(const char **cursor, const char *end, char **field)
{
    const char *start = *cursor;
    if (start > end) {
        return CMD_ERR_FIELD; /* the previous field was the last one */
    }
    const char *stop = memchr(start, ',', (size_t)(end - start));
    if (stop == NULL) {
        stop = end;
    }
    size_t len = (size_t)(stop - start);
    if (len == 0 || len > CMD_FIELD_MAX) {
        return CMD_ERR_FIELD;
    }
    *field = mt_strndup(start, len);
    if (*field == NULL) {
        return CMD_ERR_NOMEM;
    }
    *cursor = stop + 1;
    return CMD_OK;
}

/* "[-]digits[.d[d[d]]]" -> thousandths. No exponent, no leading '+', no bare '.'. */
static bool parse_milli(const char *text, int32_t *milli)
{
    bool negative = false;
    long whole = 0;
    long frac = 0;
    int frac_digits = 0;

    if (*text == '-') {
        negative = true;
        text++;
    }
    if (!isdigit((unsigned char)*text)) {
        return false;
    }
    while (isdigit((unsigned char)*text)) {
        whole = whole * 10 + (*text - '0');
        if (whole > VALUE_LIMIT_MILLI / 1000) {
            return false;
        }
        text++;
    }
    if (*text == '.') {
        text++;
        while (isdigit((unsigned char)*text) && frac_digits < 3) {
            frac = frac * 10 + (*text - '0');
            frac_digits++;
            text++;
        }
        if (frac_digits == 0) {
            return false;
        }
    }
    if (*text != '\0') {
        return false;
    }
    for (; frac_digits < 3; frac_digits++) {
        frac *= 10;
    }
    long value = whole * 1000 + frac;
    if (value > VALUE_LIMIT_MILLI) {
        return false;
    }
    *milli = (int32_t)(negative ? -value : value);
    return true;
}

void cmd_free(kiln_cmd_t *cmd)
{
    if (cmd == NULL) {
        return;
    }
    mt_free(cmd->zone);
    mt_free(cmd->param);
    mt_free(cmd->unit);
    mt_free(cmd);
}

cmd_status_t cmd_parse(const char *sentence, kiln_cmd_t **out)
{
    *out = NULL;

    /* Framing: "$" body "*" HH [CR] [LF] */
    if (sentence[0] != '$') {
        return CMD_ERR_FORMAT;
    }
    const char *body = sentence + 1;
    const char *star = strchr(body, '*');
    if (star == NULL) {
        return CMD_ERR_FORMAT;
    }
    int hi = hex_digit(star[1]);
    int lo = hi < 0 ? -1 : hex_digit(star[2]);
    if (lo < 0) {
        return CMD_ERR_FORMAT;
    }
    const char *rest = star + 3;
    if (*rest == '\r') {
        rest++;
    }
    if (*rest == '\n') {
        rest++;
    }
    if (*rest != '\0') {
        return CMD_ERR_FORMAT;
    }

    kiln_cmd_t *cmd = mt_calloc(1, sizeof *cmd);
    if (cmd == NULL) {
        return CMD_ERR_NOMEM;
    }

    cmd_status_t status;
    const char *cursor = body;
    char *value_text = NULL;

    status = take_field(&cursor, star, &cmd->zone);
    if (status != CMD_OK) {
        goto fail;
    }
    status = take_field(&cursor, star, &cmd->param);
    if (status != CMD_OK) {
        goto fail;
    }
    status = take_field(&cursor, star, &value_text);
    if (status != CMD_OK) {
        goto fail;
    }
    bool value_ok = parse_milli(value_text, &cmd->value_milli);
    mt_free(value_text);
    if (!value_ok) {
        status = CMD_ERR_VALUE;
        goto fail;
    }
    status = take_field(&cursor, star, &cmd->unit);
    if (status != CMD_OK) {
        goto fail;
    }
    if (cursor <= star) {
        status = CMD_ERR_FIELD; /* a fifth field follows */
        goto fail;
    }

    /* Since protocol v1.3 the panel's checksum is verified, not just skipped. */
    if (cmd_checksum(body, (size_t)(star - body)) != (uint8_t)(hi * 16 + lo)) {
        status = CMD_ERR_CHECKSUM;
        goto fail;
    }

    *out = cmd;
    return CMD_OK;

fail:
    cmd_free(cmd);
    return status;
}

const char *cmd_status_name(cmd_status_t status)
{
    static const char *const names[CMD_STATUS_COUNT] = {
        [CMD_OK] = "ok",           [CMD_ERR_FORMAT] = "format",     [CMD_ERR_FIELD] = "field",
        [CMD_ERR_VALUE] = "value", [CMD_ERR_CHECKSUM] = "checksum", [CMD_ERR_NOMEM] = "nomem",
    };
    return (unsigned)status < CMD_STATUS_COUNT ? names[status] : "?";
}
