/**
 * @file test_scan.c
 * @brief Tests for the image checker and the directory scanner. READ-ONLY: do not edit.
 *
 * Resource checks:
 *   - files: fio's open-handle counter, and independently the process's descriptor table
 *     (the lowest free descriptor number must be the same before and after);
 *   - memory: memtrack's live-block counter.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#include "check.h"
#include "fio.h"
#include "fwi_make.h"
#include "fwscan.h"
#include "memtrack.h"

#define ARCHIVE_IMAGES 150u

static char g_dir[512];       /* scratch directory with a small mixed archive */
static char g_single[512];    /* scratch directory for one-image experiments */

/* POSIX: open() returns the lowest descriptor number that is not in use. If that number has
 * gone up, something is holding descriptors that were free before. */
static int lowest_free_fd(void)
{
    int fd = open("/dev/null", O_RDONLY);
    if (fd >= 0) {
        close(fd);
    }
    return fd;
}

static int make_scratch_dir(char *out, size_t out_size, const char *tag)
{
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        base = "/tmp";
    }
    snprintf(out, out_size, "%s/fwscan-%s-XXXXXX", base, tag);
    return mkdtemp(out) != NULL ? 0 : -1;
}

static const char *in_dir(const char *dir, const char *name)
{
    static char path[800];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return path;
}

static enum fwi_defect archive_defect(unsigned n)
{
    if (n % 10 == 3) {
        return FWI_PAYLOAD_BIT_FLIP; /* 15 of 150 */
    }
    if (n % 25 == 7) {
        return FWI_CUT_IN_HEADER;    /* 6 */
    }
    if (n % 50 == 11) {
        return FWI_WRONG_MAGIC;      /* 3 */
    }
    if (n % 75 == 20) {
        return FWI_CUT_IN_PAYLOAD;   /* 2 */
    }
    if (n == 99) {
        return FWI_HEADER_BIT_FLIP;  /* 1 */
    }
    return FWI_INTACT;               /* 123 */
}

static int build_archive(void)
{
    char name[64];
    /* Written in reverse so that directory order is unlikely to be name order. */
    for (unsigned n = ARCHIVE_IMAGES; n >= 1; n--) {
        snprintf(name, sizeof name, "rel-%04u.fwi", n);
        if (fwi_write_file(in_dir(g_dir, name), 0x4100, (uint8_t)(1 + n / 100),
                           (uint8_t)(n % 100), n, 300 + (n * 53u) % 9000u,
                           archive_defect(n)) != 0) {
            return -1;
        }
    }
    FILE *notes = fopen(in_dir(g_dir, "NOTES.txt"), "w"); /* not an image: must be ignored */
    if (notes == NULL) {
        return -1;
    }
    fputs("release archive\n", notes);
    return fclose(notes);
}

static void remove_scratch(void)
{
    char name[64];
    for (unsigned n = 1; n <= ARCHIVE_IMAGES; n++) {
        snprintf(name, sizeof name, "rel-%04u.fwi", n);
        remove(in_dir(g_dir, name));
    }
    remove(in_dir(g_dir, "NOTES.txt"));
    rmdir(g_dir);
    remove(in_dir(g_single, "one.fwi"));
    rmdir(g_single);
}

/* ------------------------------------------------------------------------------------- */

struct order_ctx {
    char previous[64];
    unsigned calls;
    unsigned out_of_order;
    unsigned wrong_verdict;
};

static img_verdict_t expected_verdict(enum fwi_defect defect)
{
    switch (defect) {
    case FWI_PAYLOAD_BIT_FLIP: return IMG_BAD_PAYLOAD_CRC;
    case FWI_HEADER_BIT_FLIP: return IMG_BAD_HEADER_CRC;
    case FWI_WRONG_MAGIC: return IMG_BAD_MAGIC;
    case FWI_CUT_IN_HEADER: return IMG_TRUNCATED;
    case FWI_CUT_IN_PAYLOAD: return IMG_BAD_LENGTH;
    default: return IMG_OK;
    }
}

static void order_report(const char *name, img_verdict_t verdict, const img_info_t *info,
                         void *ctx)
{
    struct order_ctx *order = ctx;
    unsigned n = 0;
    (void)info;

    order->calls++;
    if (strcmp(order->previous, name) >= 0) {
        order->out_of_order++;
    }
    snprintf(order->previous, sizeof order->previous, "%s", name);
    if (sscanf(name, "rel-%u.fwi", &n) != 1 || verdict != expected_verdict(archive_defect(n))) {
        if (order->wrong_verdict++ < 5) {
            printf("    %s: %s", name, img_verdict_name(verdict));
            if (verdict == IMG_UNREADABLE) {
                printf(" (%s)", strerror(info->os_error));
            }
            printf(", expected %s\n", img_verdict_name(expected_verdict(archive_defect(n))));
        }
    }
}

static void check_archive_summary(const scan_summary_t *summary, const struct order_ctx *order)
{
    CHECK_EQ(ARCHIVE_IMAGES, summary->total);
    CHECK_EQ(123, summary->by_verdict[IMG_OK]);
    CHECK_EQ(15, summary->by_verdict[IMG_BAD_PAYLOAD_CRC]);
    CHECK_EQ(6, summary->by_verdict[IMG_TRUNCATED]);
    CHECK_EQ(3, summary->by_verdict[IMG_BAD_MAGIC]);
    CHECK_EQ(2, summary->by_verdict[IMG_BAD_LENGTH]);
    CHECK_EQ(1, summary->by_verdict[IMG_BAD_HEADER_CRC]);
    CHECK_EQ(0, summary->by_verdict[IMG_UNREADABLE]);
    CHECK_EQ(ARCHIVE_IMAGES, order->calls);
    CHECK_EQ(0, order->out_of_order);
    CHECK_EQ(0, order->wrong_verdict);
}

/* ------------------------------------------------------------------------------------- */

static void test_single_image_verdicts(void)
{
    static const enum fwi_defect defects[] = {
        FWI_INTACT,      FWI_PAYLOAD_BIT_FLIP, FWI_HEADER_BIT_FLIP,
        FWI_WRONG_MAGIC, FWI_CUT_IN_HEADER,    FWI_CUT_IN_PAYLOAD,
    };
    char path[800];
    snprintf(path, sizeof path, "%s", in_dir(g_single, "one.fwi"));

    for (size_t i = 0; i < sizeof defects / sizeof defects[0]; i++) {
        img_info_t info;
        CHECK_EQ(0, fwi_write_file(path, 0x41A7, 3, 12, 1000 + (uint32_t)i, 5000, defects[i]));
        img_verdict_t verdict = image_check(path, &info);
        if (verdict != expected_verdict(defects[i])) {
            printf("    defect %d: got %s\n", (int)defects[i], img_verdict_name(verdict));
        }
        CHECK_EQ(expected_verdict(defects[i]), verdict);
        if (verdict == IMG_OK) {
            CHECK_EQ(0x41A7, info.hw_id);
            CHECK_EQ(3, info.ver_major);
            CHECK_EQ(12, info.ver_minor);
            CHECK_EQ(5000, info.payload_len);
            CHECK_EQ(5024, info.file_size);
            CHECK_EQ(0x08008000u, info.load_addr);
            CHECK_EQ(0, info.os_error);
        }
    }

    img_info_t info;
    CHECK_EQ(IMG_UNREADABLE, image_check(in_dir(g_single, "no-such-file.fwi"), &info));
    CHECK_EQ(ENOENT, info.os_error);
}

static void test_scan_reports_every_image_in_name_order(void)
{
    scan_summary_t summary;
    struct order_ctx order = {0};

    CHECK_EQ(0, scan_directory(g_dir, order_report, &order, &summary));
    check_archive_summary(&summary, &order);

    errno = 0;
    CHECK_EQ(-1, scan_directory(in_dir(g_dir, "no-such-directory"), NULL, NULL, &summary));
    CHECK_EQ(ENOENT, errno);
    CHECK_EQ(0, summary.total);
}

static void test_scan_gives_back_what_it_took(void)
{
    size_t files_before = fio_open_count();
    int fd_before = lowest_free_fd();
    size_t blocks_before = mt_live_blocks();
    scan_summary_t summary;

    CHECK_EQ(0, scan_directory(g_dir, NULL, NULL, &summary));
    CHECK_EQ(ARCHIVE_IMAGES, summary.total);

    size_t files_after = fio_open_count();
    int fd_after = lowest_free_fd();
    if (files_after != files_before || fd_after != fd_before) {
        printf("    after scanning %lu images: %lu file(s) open through fio (before: %lu), "
               "lowest free descriptor %d (before: %d)\n",
               summary.total, (unsigned long)files_after, (unsigned long)files_before, fd_after,
               fd_before);
    }
    CHECK_EQ(files_before, files_after);
    CHECK_EQ(fd_before, fd_after);
    CHECK_EQ(blocks_before, mt_live_blocks());
}

static void test_one_check_gives_back_what_it_took(void)
{
    static const enum fwi_defect defects[] = {
        FWI_INTACT,      FWI_PAYLOAD_BIT_FLIP, FWI_HEADER_BIT_FLIP,
        FWI_WRONG_MAGIC, FWI_CUT_IN_HEADER,    FWI_CUT_IN_PAYLOAD,
    };
    char path[800];
    unsigned left_open = 0;
    snprintf(path, sizeof path, "%s", in_dir(g_single, "one.fwi"));

    for (size_t i = 0; i < sizeof defects / sizeof defects[0]; i++) {
        img_info_t info;
        CHECK_EQ(0, fwi_write_file(path, 0x41A7, 3, 12, 2000 + (uint32_t)i, 700, defects[i]));
        size_t files_before = fio_open_count();
        int fd_before = lowest_free_fd();
        (void)image_check(path, &info);
        if (fio_open_count() != files_before || lowest_free_fd() != fd_before) {
            left_open++;
        }
    }
    size_t files_before = fio_open_count();
    img_info_t info;
    (void)image_check(in_dir(g_single, "no-such-file.fwi"), &info);
    if (fio_open_count() != files_before) {
        left_open++;
    }
    if (left_open != 0) {
        printf("    %u of 7 single image checks left a file open\n", left_open);
    }
    CHECK_EQ(0, left_open);
}

/* The nightly job runs with the server's default descriptor limit and an archive that keeps
 * growing. Here: a limit of 64 descriptors and 150 images, scanned three times. */
static void test_archive_larger_than_descriptor_limit(void)
{
    struct rlimit saved;
    struct rlimit low;

    CHECK_EQ(0, getrlimit(RLIMIT_NOFILE, &saved));
    low = saved;
    low.rlim_cur = 64;
    CHECK_EQ(0, setrlimit(RLIMIT_NOFILE, &low));

    for (int pass = 1; pass <= 3; pass++) {
        scan_summary_t summary;
        int result = scan_directory(g_dir, NULL, NULL, &summary);
        if (result != 0) {
            printf("    pass %d: scan_directory failed: %s\n", pass, strerror(errno));
        } else if (summary.by_verdict[IMG_UNREADABLE] != 0) {
            printf("    pass %d: %lu of %lu images reported UNREADABLE\n", pass,
                   summary.by_verdict[IMG_UNREADABLE], summary.total);
        }
        CHECK_EQ(0, result);
        if (result != 0) {
            break;
        }
        CHECK_EQ(ARCHIVE_IMAGES, summary.total);
        CHECK_EQ(0, summary.by_verdict[IMG_UNREADABLE]);
        CHECK_EQ(123, summary.by_verdict[IMG_OK]);
        if (summary.by_verdict[IMG_UNREADABLE] != 0) {
            break;
        }
    }

    CHECK_EQ(0, setrlimit(RLIMIT_NOFILE, &saved));
}

int main(void)
{
    /* Give the process room, so that a failure is reported by a check and not by the test's
     * own file handling falling over (macOS starts with a soft limit of 256). */
    struct rlimit limit;
    if (getrlimit(RLIMIT_NOFILE, &limit) == 0 && limit.rlim_cur < 1024) {
        limit.rlim_cur = limit.rlim_max < 1024 ? limit.rlim_max : 1024;
        (void)setrlimit(RLIMIT_NOFILE, &limit);
    }

    if (make_scratch_dir(g_dir, sizeof g_dir, "archive") != 0 ||
        make_scratch_dir(g_single, sizeof g_single, "single") != 0 || build_archive() != 0) {
        perror("test_scan: cannot create scratch files");
        remove_scratch();
        return 2;
    }

    RUN(test_single_image_verdicts);
    RUN(test_scan_reports_every_image_in_name_order);
    RUN(test_scan_gives_back_what_it_took);
    RUN(test_one_check_gives_back_what_it_took);
    RUN(test_archive_larger_than_descriptor_limit);

    remove_scratch();
    return check_report();
}
