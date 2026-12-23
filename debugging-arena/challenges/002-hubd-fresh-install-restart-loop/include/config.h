/**
 * @file config.h
 * @brief Configuration of hubd, the sensor hub daemon.
 *
 * The configuration file is plain text, one `key = value` per line. Blank lines and lines
 * starting with '#' are ignored. Every key is optional; a key that is absent keeps its
 * built-in default:
 *
 * | key          | default            | meaning                                             |
 * |--------------|--------------------|-----------------------------------------------------|
 * | site         | unnamed            | site name used in log lines; letters, digits, - _   |
 * | topic_prefix | sensors            | first part of every published topic                 |
 * | upstream     | localhost:1883     | broker as host[:port]; the port defaults to 1883    |
 * | spool_dir    | /var/spool/hubd    | absolute directory for the store-and-forward spool  |
 * | interval_s   | 30                 | publish interval in seconds, 1..3600                |
 * | log_level    | info               | error, warn, info or debug                          |
 *
 * hubd reloads its configuration on SIGHUP, so everything here may be called any number of
 * times in one process: config_load_*() followed by config_free(), repeatedly.
 */
#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>
#include <stdio.h>

#define CONFIG_DEFAULT_PORT 1883
#define CONFIG_ERR_LEN      160u

typedef enum { LOG_ERROR = 0, LOG_WARN = 1, LOG_INFO = 2, LOG_DEBUG = 3 } log_level_t;

/**
 * Effective configuration. Treat as read-only outside config.c; release with config_free().
 */
typedef struct {
    char       *site;
    char       *topic_prefix;
    char       *upstream;        /**< value of the `upstream` key */
    char       *spool_dir;
    int         interval_s;
    log_level_t log_level;

    const char *upstream_host;   /**< valid after a successful load: broker host name */
    int         upstream_port;   /**< valid after a successful load: broker port */

    unsigned    owned;           /**< internal: which strings config_free() must free */
} config_t;

/** Set every field to its built-in default. @p cfg must not hold a loaded configuration. */
void config_init(config_t *cfg);

/**
 * Load a configuration from an open stream: start from the defaults, apply every line,
 * validate, and resolve `upstream` into upstream_host / upstream_port.
 *
 * @param cfg     Receives the configuration; any previous content must have been freed.
 * @param in      Stream positioned at the start of the configuration text.
 * @param err     Receives a one-line message on failure ("line 4: unknown key 'sight'").
 * @param errlen  Size of @p err; at least CONFIG_ERR_LEN is recommended.
 * @return 0 on success, -1 on failure. On failure @p cfg has already been freed.
 */
int config_load_stream(config_t *cfg, FILE *in, char *err, size_t errlen);

/** Same as config_load_stream() for a file name. */
int config_load_file(config_t *cfg, const char *path, char *err, size_t errlen);

/** Release everything the configuration owns. Safe to call twice. */
void config_free(config_t *cfg);

/** Write the effective configuration as `key = value` lines. */
void config_print(const config_t *cfg, FILE *out);

#endif /* CONFIG_H */
