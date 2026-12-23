/* manifest - parser for release manifests.
 *
 * A manifest lists the images that make up a firmware release, one per line:
 *
 *     # comment
 *     <name> = <file> [@ <load address>]
 *
 * <name> is letters, digits, '_' and '-'. <file> is a path relative to the build output
 * directory and must not contain whitespace. The load address is optional (default 0) and is
 * written in C notation (0x08000000 or decimal). Blank lines and lines starting with '#' are
 * ignored; a '#' after the entry starts a trailing comment.
 */
#ifndef RELMAN_MANIFEST_H
#define RELMAN_MANIFEST_H

#include <stddef.h>
#include <stdint.h>

#include "arena.h"

#define MANIFEST_MAX_ENTRIES 16

enum {
    MAN_OK          = 0,
    MAN_ERR_SYNTAX  = -1,   /**< line is not "<name> = <file> [@ <addr>]" */
    MAN_ERR_NAME    = -2,   /**< illegal character in a name, or duplicate name */
    MAN_ERR_ADDR    = -3,   /**< load address is not a number that fits in 32 bits */
    MAN_ERR_FULL    = -4,   /**< more than MANIFEST_MAX_ENTRIES entries */
    MAN_ERR_NOMEM   = -5    /**< string arena exhausted */
};

typedef struct {
    const char *name;        /**< arena string */
    const char *path;        /**< arena string: "<base_dir>/<file>" */
    uint32_t    load_addr;
    int         has_addr;
} manifest_entry_t;

typedef struct {
    manifest_entry_t entry[MANIFEST_MAX_ENTRIES];
    size_t           count;
} manifest_t;

/**
 * Parse the NUL-terminated manifest text. Strings are allocated from `strings`; entries keep
 * the order of the file.
 *
 * @param err_line  if not NULL, receives the 1-based number of the offending line on error.
 * @return MAN_OK or one of the MAN_ERR_ codes. On error the manifest holds the entries parsed
 *         so far.
 */
int manifest_parse(manifest_t *m, arena_t *strings, const char *text, const char *base_dir,
                   int *err_line);

/** Entry called name, or NULL. */
const manifest_entry_t *manifest_find(const manifest_t *m, const char *name);

/** Human-readable text for a MAN_ code. */
const char *manifest_strerror(int code);

#endif /* RELMAN_MANIFEST_H */
