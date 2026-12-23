/**
 * @file main.c
 * @brief fwscan -- command-line front end of the release-archive scanner.
 *
 * usage: fwscan [-q] <directory>
 *   -q   print only images that are not ok, and the summary
 * exit status: 0 every image ok, 1 at least one image not ok, 2 usage or directory error
 */
#include <stdio.h>
#include <string.h>

#include "fwscan.h"

struct report_ctx {
    int quiet;
};

static void print_image(const char *name, img_verdict_t verdict, const img_info_t *info,
                        void *ctx)
{
    const struct report_ctx *options = ctx;

    if (verdict == IMG_OK) {
        if (!options->quiet) {
            printf("%-22s ok   hw %04X  v%u.%u  %6lu bytes @ 0x%08lX\n", name,
                   (unsigned)info->hw_id, (unsigned)info->ver_major, (unsigned)info->ver_minor,
                   (unsigned long)info->payload_len, (unsigned long)info->load_addr);
        }
    } else if (verdict == IMG_UNREADABLE) {
        printf("%-22s %s: %s\n", name, img_verdict_name(verdict), strerror(info->os_error));
    } else {
        printf("%-22s %s\n", name, img_verdict_name(verdict));
    }
}

int main(int argc, char **argv)
{
    struct report_ctx options = {0};
    int arg = 1;

    if (arg < argc && strcmp(argv[arg], "-q") == 0) {
        options.quiet = 1;
        arg++;
    }
    if (argc - arg != 1) {
        fprintf(stderr, "usage: %s [-q] <directory>\n", argv[0]);
        return 2;
    }

    scan_summary_t summary;
    if (scan_directory(argv[arg], print_image, &options, &summary) != 0) {
        perror(argv[arg]);
        return 2;
    }

    printf("%lu image(s): %lu ok", summary.total, summary.by_verdict[IMG_OK]);
    for (int v = IMG_OK + 1; v < IMG_VERDICT_COUNT; v++) {
        if (summary.by_verdict[v] != 0) {
            printf(", %lu %s", summary.by_verdict[v], img_verdict_name((img_verdict_t)v));
        }
    }
    printf("\n");
    return summary.by_verdict[IMG_OK] == summary.total ? 0 : 1;
}
