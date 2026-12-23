/* Bench replay of the logger's nightly housekeeping: build the index the way the firmware
 * does after a few days in the field, then apply the 48-hour retention rule. */
#include <inttypes.h>
#include <stdio.h>

#include "mem.h"
#include "segstore.h"

#define HOUR 3600u
#define NOW  (1798000000u)          /* fixed "current time" so every run prints the same */

static void print_index(const struct segstore *st, const char *title)
{
    struct seg_info info[32];
    size_t n = segstore_list(st, info, sizeof info / sizeof info[0]);

    printf("%s: %zu segments, %" PRIu64 " bytes\n", title, segstore_count(st), segstore_bytes(st));
    for (size_t i = 0; i < n; i++) {
        printf("  seg %3" PRIu32 "  age %3" PRIu32 " h  %7" PRIu32 " B  %-6s %s\n",
               info[i].id, (NOW - info[i].last_ts) / HOUR, info[i].bytes,
               info[i].pinned ? "pinned" : "", info[i].label != NULL ? info[i].label : "-");
    }
}

int main(void)
{
    struct segstore *st = segstore_create();
    if (st == NULL) {
        return 1;
    }
    (void)setvbuf(stdout, NULL, _IOLBF, 0);   /* keep the log readable when piped to a file */

    /* One segment every 8 hours for four days; the alarm capture is pinned by the operator. */
    static const char *const labels[] = { "boot", NULL, NULL, "alarm", NULL, NULL, NULL, "boot",
                                          NULL, NULL, NULL, NULL };
    for (uint32_t i = 0; i < 12; i++) {
        struct seg_info info = {
            .id = 100 + i,
            .first_ts = NOW - (12 - i) * 8 * HOUR,
            .last_ts = NOW - (12 - i) * 8 * HOUR + 8 * HOUR - 1,
            .bytes = 180000 + 1000 * i,
            .pinned = (i == 3),
            .label = labels[i],
        };
        if (segstore_add(st, &info) != 0) {
            fprintf(stderr, "logdemo: cannot add segment %" PRIu32 "\n", info.id);
            return 1;
        }
    }
    print_index(st, "before housekeeping");

    size_t removed = segstore_purge_before(st, NOW - 48 * HOUR);
    printf("retention: removed %zu segments older than 48 h\n", removed);
    print_index(st, "after housekeeping");

    segstore_destroy(st);
    printf("heap blocks still allocated: %zu\n", mem_live());
    return 0;
}
