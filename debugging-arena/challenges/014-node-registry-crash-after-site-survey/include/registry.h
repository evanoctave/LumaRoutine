/* registry - which sensor nodes are currently on the radio network.
 *
 * The gateway receives management frames from the nodes:
 *
 *   offset 0   u8    frame type: 1 = announce, 2 = leave
 *   offset 1   u16   node id, little endian, not 0
 *   offset 3   ...   announce only: any number of fields, each  u8 tag, u8 length, bytes
 *                    tag 1 = name, 2 = location, 3 = firmware version; other tags are skipped
 *
 * name, location and version are free text chosen by the installer. Each field may be up to
 * 255 bytes on the air. The registry keeps the three strings of a node, each NUL-terminated,
 * packed one after the other into one pool block.
 */
#ifndef REGISTRY_H
#define REGISTRY_H

#include <stddef.h>
#include <stdint.h>

#include "pool.h"

#define REG_MAX_NODES  16
#define REG_TEXT_MAX   92   /**< room for the three strings of one node, terminators included */

typedef struct {
    uint16_t node_id;
    uint8_t  location_at;           /**< offset of the location inside text */
    uint8_t  version_at;            /**< offset of the version inside text */
    char     text[REG_TEXT_MAX];    /**< starts with the name */
} node_record_t;

_Static_assert(sizeof(node_record_t) % sizeof(void *) == 0, "record must be a valid pool block");

/** Bytes of storage that registry_init needs for REG_MAX_NODES nodes. */
#define REG_STORAGE_BYTES  (REG_MAX_NODES * sizeof(node_record_t))

typedef struct {
    pool_t         pool;
    node_record_t *node[REG_MAX_NODES];  /**< NULL = free entry */
    unsigned       rejected;             /**< frames refused since init */
} registry_t;

typedef enum {
    REG_OK = 0,
    REG_ERR_FRAME,      /**< malformed frame */
    REG_ERR_TOO_LONG,   /**< the three strings do not fit into REG_TEXT_MAX */
    REG_ERR_FULL,       /**< REG_MAX_NODES nodes are already registered */
    REG_ERR_UNKNOWN     /**< leave from a node that is not registered */
} reg_status_t;

/** storage must be pointer-aligned. @return 0 on success, -1 if the storage is too small. */
int registry_init(registry_t *r, void *storage, size_t storage_len);

/**
 * Process one frame. An announce from a node that is already registered replaces its record.
 * A frame that is refused (any status but REG_OK) changes nothing except `rejected`.
 */
reg_status_t registry_handle(registry_t *r, const uint8_t *frame, size_t len);

/** Record of a node, or NULL. */
const node_record_t *registry_find(const registry_t *r, uint16_t node_id);

/** Number of registered nodes. */
size_t registry_count(const registry_t *r);

const char *reg_status_name(reg_status_t s);

#endif /* REGISTRY_H */
