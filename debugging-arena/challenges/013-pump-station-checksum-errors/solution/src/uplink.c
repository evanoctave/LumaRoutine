/* uplink.c - sentence formatting and transmit queue. Contract: include/uplink.h. */
#include "uplink.h"

#include <stdio.h>
#include <string.h>

static const char k_hex[] = "0123456789ABCDEF";

/* A text field must not contain characters that have a meaning in the sentence syntax. */
static int field_is_clean(const char *s)
{
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20u || c >= 0x7Fu || c == ',' || c == '*' || c == '$') {
            return 0;
        }
    }
    return 1;
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

int uplink_init(uplink_t *u, const char *station)
{
    if (u == NULL || station == NULL || station[0] == '\0' || !field_is_clean(station) ||
        strlen(station) > 8u) {
        return UPLINK_ERR_ARG;
    }
    memset(u, 0, sizeof *u);
    u->station = station;
    return UPLINK_OK;
}

uint8_t uplink_checksum(const char *body, size_t n)
{
    uint8_t ck = 0;
    for (size_t i = 0; i < n; i++) {
        ck ^= (uint8_t)body[i];
    }
    return ck;
}

int uplink_queue_reading(uplink_t *u, const uplink_reading_t *r, uint32_t now_ms)
{
    if (u == NULL || r == NULL || r->channel == NULL || r->unit == NULL) {
        return UPLINK_ERR_ARG;
    }
    if (r->channel[0] == '\0' || !field_is_clean(r->channel) || !field_is_clean(r->unit)) {
        return UPLINK_ERR_ARG;
    }
    if (r->quality != 'A' && r->quality != 'S' && r->quality != 'F') {
        return UPLINK_ERR_ARG;
    }
    if (u->count >= UPLINK_SLOTS) {
        u->dropped++;
        return UPLINK_ERR_FULL;
    }

    uplink_slot_t *s = &u->slot[(u->head + u->count) % UPLINK_SLOTS];

    /* -0.412 has a zero integer part, so the sign cannot come from the division */
    int64_t     milli = r->value_milli;
    const char *sign = (milli < 0) ? "-" : "";
    if (milli < 0) {
        milli = -milli;
    }

    /* '$' and the body; the room behind it is reserved for the trailer */
    int n = snprintf(s->text, 1u + UPLINK_BODY_MAX + 1u, "$GWTLM,%s,%s%ld.%03ld,%s,%c,%s",
                     u->station, sign, (long)(milli / 1000), (long)(milli % 1000),
                     r->unit, r->quality, r->channel);
    if (n < 0) {
        return UPLINK_ERR_FORMAT;
    }
    size_t len = (size_t)n;
    /* snprintf reports the length the text would have had, not what it stored */
    if (len > 1u + UPLINK_BODY_MAX) {
        len = 1u + UPLINK_BODY_MAX;
        u->truncated++;
    }

    uint8_t ck = uplink_checksum(&s->text[1], len - 1u);
    s->text[len++] = '*';
    s->text[len++] = k_hex[ck >> 4];
    s->text[len++] = k_hex[ck & 0x0Fu];
    s->text[len++] = '\r';
    s->text[len++] = '\n';
    s->text[len] = '\0';

    s->len = (uint16_t)len;
    s->retries = 0;
    s->priority = (r->quality == 'A') ? 0u : 1u;
    s->enqueued_ms = now_ms;

    u->count++;
    u->queued++;
    return UPLINK_OK;
}

const char *uplink_peek(const uplink_t *u, size_t *len)
{
    if (u == NULL || u->count == 0u) {
        return NULL;
    }
    const uplink_slot_t *s = &u->slot[u->head];
    if (len != NULL) {
        *len = s->len;
    }
    return s->text;
}

void uplink_pop(uplink_t *u)
{
    if (u == NULL || u->count == 0u) {
        return;
    }
    u->head = (uint8_t)((u->head + 1u) % UPLINK_SLOTS);
    u->count--;
    u->sent++;
}

int uplink_sentence_is_valid(const char *s, size_t len)
{
    /* shortest possible sentence: "$" + one body character + "*hh\r\n" */
    if (s == NULL || len < 2u + UPLINK_TRAILER_LEN || s[0] != '$') {
        return 0;
    }
    if (s[len - 1u] != '\n' || s[len - 2u] != '\r' || s[len - 5u] != '*') {
        return 0;
    }
    size_t body_len = len - 1u - UPLINK_TRAILER_LEN;
    for (size_t i = 1; i <= body_len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20u || c >= 0x7Fu || c == '*' || c == '$') {
            return 0;
        }
    }
    int hi = hex_value(s[len - 4u]);
    int lo = hex_value(s[len - 3u]);
    if (hi < 0 || lo < 0) {
        return 0;
    }
    return uplink_checksum(&s[1], body_len) == (uint8_t)((hi << 4) | lo);
}
