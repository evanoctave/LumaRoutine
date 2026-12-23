/* loader.c - protocol 2 command handlers. */
#include "loader.h"

#include <string.h>

#define VERSION_MAJOR 2u
#define VERSION_MINOR 3u
#define PAGE_COUNT    (LOADER_FLASH_SIZE / LOADER_PAGE_SIZE)

static uint16_t crc16(const uint8_t *p, size_t n)
{
    uint16_t crc = 0xFFFFu;

    while (n-- > 0) {
        crc ^= (uint16_t)(*p++ << 8);
        for (int bit = 0; bit < 8; bit++) {
            crc = (uint16_t)((crc & 0x8000u) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return crc;
}

/* Every page command carries exactly one byte: the page number. */
static uint8_t page_arg(const uint8_t *payload, size_t len, size_t *offset)
{
    if (len != 1) {
        return LOADER_ERR_LENGTH;
    }
    if (payload[0] >= PAGE_COUNT) {
        return LOADER_ERR_RANGE;
    }
    *offset = (size_t)payload[0] * LOADER_PAGE_SIZE;
    return LOADER_OK;
}

static uint8_t cmd_info(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    (void)l;
    (void)payload;
    if (len != 0) {
        return LOADER_ERR_LENGTH;
    }
    reply->data[0] = VERSION_MAJOR;
    reply->data[1] = VERSION_MINOR;
    reply->data[2] = PAGE_COUNT;
    reply->len = 3;
    return LOADER_OK;
}

static uint8_t cmd_erase(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    size_t  offset = 0;
    uint8_t status = page_arg(payload, len, &offset);

    (void)reply;
    if (status == LOADER_OK) {
        memset(&l->flash[offset], 0xFF, LOADER_PAGE_SIZE);
    }
    return status;
}

static uint8_t cmd_load(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    size_t offset;
    size_t count;

    (void)reply;
    if (len < 2 || len > LOADER_CHUNK_MAX + 1u) {
        return LOADER_ERR_LENGTH;
    }
    offset = payload[0];
    count = len - 1;
    if (offset + count > LOADER_PAGE_SIZE) {
        return LOADER_ERR_RANGE;
    }
    memcpy(&l->page_buf[offset], payload + 1, count);
    return LOADER_OK;
}

static uint8_t cmd_commit(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    size_t  offset = 0;
    uint8_t status = page_arg(payload, len, &offset);

    (void)reply;
    if (status != LOADER_OK) {
        return status;
    }
    for (size_t i = 0; i < LOADER_PAGE_SIZE; i++) {
        if (l->flash[offset + i] != 0xFFu) {
            return LOADER_ERR_ERASE;
        }
    }
    memcpy(&l->flash[offset], l->page_buf, LOADER_PAGE_SIZE);
    l->pages_written++;
    return LOADER_OK;
}

static uint8_t cmd_crc(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    size_t  offset = 0;
    uint8_t status = page_arg(payload, len, &offset);

    if (status == LOADER_OK) {
        uint16_t crc = crc16(&l->flash[offset], LOADER_PAGE_SIZE);

        reply->data[0] = (uint8_t)(crc & 0xFFu);
        reply->data[1] = (uint8_t)(crc >> 8);
        reply->len = 2;
    }
    return status;
}

static uint8_t cmd_boot(loader_t *l, const uint8_t *payload, size_t len, reply_t *reply)
{
    (void)payload;
    (void)reply;
    if (len != 0) {
        return LOADER_ERR_LENGTH;
    }
    l->boot_requested = 1;
    return LOADER_OK;
}

void loader_init(loader_t *l)
{
    memset(l, 0, sizeof *l);
    memset(l->flash, 0xFF, sizeof l->flash);

    l->handlers[LOADER_CMD_INFO - LOADER_CMD_BASE] = cmd_info;
    l->handlers[LOADER_CMD_ERASE - LOADER_CMD_BASE] = cmd_erase;
    l->handlers[LOADER_CMD_LOAD - LOADER_CMD_BASE] = cmd_load;
    l->handlers[LOADER_CMD_COMMIT - LOADER_CMD_BASE] = cmd_commit;
    l->handlers[LOADER_CMD_CRC - LOADER_CMD_BASE] = cmd_crc;
    l->handlers[LOADER_CMD_BOOT - LOADER_CMD_BASE] = cmd_boot;
}

uint8_t loader_dispatch(loader_t *l, uint8_t cmd, const uint8_t *payload, size_t len,
                        reply_t *reply)
{
    /* Unsigned: a code below the base wraps to a huge value and fails the one range test. */
    unsigned index = (unsigned)cmd - (unsigned)LOADER_CMD_BASE;

    memset(reply, 0, sizeof *reply);
    l->commands_seen++;

    if (index >= (unsigned)LOADER_CMD_COUNT) {
        reply->status = LOADER_ERR_UNKNOWN;
    } else {
        reply->status = l->handlers[index](l, payload, len, reply);
    }
    if (reply->status != LOADER_OK) {
        l->errors++;
    }
    return reply->status;
}
