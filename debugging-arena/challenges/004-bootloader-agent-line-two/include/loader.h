/**
 * @file loader.h
 * @brief Command processor of the field-update loader (protocol 2).
 *
 * Protocol 2 command codes start at LOADER_CMD_BASE. Every request gets exactly one reply.
 * A command code that is not listed below is answered with LOADER_ERR_UNKNOWN and changes
 * nothing on the device, whatever its value: flashing tools of other versions are connected
 * to loaders in the field and must get an answer they can report.
 */
#ifndef LOADER_H
#define LOADER_H

#include <stddef.h>
#include <stdint.h>

#define LOADER_FLASH_SIZE 4096u
#define LOADER_PAGE_SIZE  256u
#define LOADER_CHUNK_MAX  128u

enum loader_cmd {
    LOADER_CMD_BASE  = 0x10,
    LOADER_CMD_INFO  = LOADER_CMD_BASE, /**< no payload; reply: version, page count */
    LOADER_CMD_ERASE,                   /**< payload: page number */
    LOADER_CMD_LOAD,                    /**< payload: offset in page buffer, 1..128 bytes */
    LOADER_CMD_COMMIT,                  /**< payload: page number; buffer -> flash */
    LOADER_CMD_CRC,                     /**< payload: page number; reply: CRC-16, low first */
    LOADER_CMD_BOOT,                    /**< no payload */
    LOADER_CMD_END
};

#define LOADER_CMD_COUNT (LOADER_CMD_END - LOADER_CMD_BASE)

enum loader_status {
    LOADER_OK          = 0,
    LOADER_ERR_UNKNOWN = 1,
    LOADER_ERR_LENGTH  = 2,
    LOADER_ERR_RANGE   = 3,
    LOADER_ERR_ERASE   = 4 /**< page was not erased before COMMIT */
};

typedef struct {
    uint8_t status;
    uint8_t len;
    uint8_t data[8];
} reply_t;

typedef struct loader loader_t;

typedef uint8_t (*loader_handler_t)(loader_t *l, const uint8_t *payload, size_t len,
                                    reply_t *reply);

struct loader {
    uint8_t  flash[LOADER_FLASH_SIZE];
    uint32_t commands_seen;
    uint32_t pages_written;
    uint32_t errors;
    uint32_t boot_requested;
    uint8_t  page_buf[LOADER_PAGE_SIZE];
    /* Per instance, so the recovery build can replace single commands. */
    loader_handler_t handlers[LOADER_CMD_COUNT];
};

void loader_init(loader_t *l);

/** Execute one request. @return the status that was also stored in @p reply. */
uint8_t loader_dispatch(loader_t *l, uint8_t cmd, const uint8_t *payload, size_t len,
                        reply_t *reply);

#endif /* LOADER_H */
