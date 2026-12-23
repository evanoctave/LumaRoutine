/**
 * @file ex11_dbg_alloc.c
 * @brief Exercise 11: a debugging allocator - a miniature of what AddressSanitizer and
 *        Valgrind do, using only portable C.
 *
 * Every block is laid out as   [ redzone | user bytes | redzone ]   inside one malloc block.
 *   - redzones are filled with a canary byte and verified on free  -> overrun / underrun
 *   - a table of live blocks records file:line of each allocation  -> leak report,
 *                                                                     invalid free
 *   - freed blocks are filled with a pattern and parked in a small
 *     FIFO "quarantine" instead of being returned at once          -> double free,
 *                                                                     write after free
 *   - fresh blocks are filled with a non-zero pattern              -> code that relies on
 *                                                                     malloc returning zeros
 *                                                                     fails every time
 * What it cannot do, and ASan can: catch the bad access at the moment it happens, catch
 * reads, or catch a write that jumps over the redzone.
 */
#include "utest.h"

#include <stdalign.h>
#include <stdlib.h>

#define DBG_MAX_LIVE   64u  /* live blocks tracked at once; more -> dbg_malloc returns NULL */
#define DBG_QUARANTINE 8u   /* freed blocks kept before memory really goes back */
#define DBG_REDZONE    32u  /* bytes of canary on each side */
#define DBG_CANARY     0xFDu
#define DBG_FRESH      0xCDu
#define DBG_FREED      0xDDu

/* The user pointer is raw + DBG_REDZONE, so the redzone size must preserve alignment. */
_Static_assert(DBG_REDZONE % alignof(max_align_t) == 0, "redzone must keep max alignment");

enum dbg_status {
    DBG_OK = 0,
    DBG_ERR_UNDERRUN = 1,     /* bytes before the block were modified */
    DBG_ERR_OVERRUN = 2,      /* bytes after the block were modified (may be OR-ed with 1) */
    DBG_ERR_DOUBLE_FREE = 4,  /* pointer was freed recently and not allocated since */
    DBG_ERR_INVALID_FREE = 8  /* pointer was never returned by dbg_malloc */
};

struct dbg_record {
    unsigned char *raw; /* what malloc returned; NULL marks an empty slot */
    size_t size;        /* user size */
    const char *file;   /* allocation site (string literal from __FILE__) */
    int line;
};

static struct dbg_record live[DBG_MAX_LIVE];
static struct dbg_record quarantine[DBG_QUARANTINE]; /* FIFO ring of freed blocks */
static size_t quarantine_next;                        /* slot the next freed block takes */
static size_t live_count;
static unsigned long write_after_free_count;

static unsigned char *user_of(const struct dbg_record *r)
{
    return r->raw + DBG_REDZONE;
}

static int all_bytes_are(const unsigned char *p, size_t n, unsigned value)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != value) {
            return 0;
        }
    }
    return 1;
}

/* Really release a quarantined block, first checking nobody wrote to it after the free. */
static void evict(struct dbg_record *q)
{
    if (q->raw == NULL) {
        return;
    }
    if (!all_bytes_are(user_of(q), q->size, DBG_FREED)) {
        write_after_free_count++;
        fprintf(stderr, "dbg: write after free into block of %zu bytes allocated at %s:%d\n",
                q->size, q->file, q->line);
    }
    free(q->raw);
    q->raw = NULL;
}

static void *dbg_malloc_at(size_t size, const char *file, int line)
{
    if (size == 0u || size > SIZE_MAX - 2u * DBG_REDZONE) {
        return NULL;
    }
    struct dbg_record *slot = NULL;
    for (size_t i = 0; i < DBG_MAX_LIVE; i++) {
        if (live[i].raw == NULL) {
            slot = &live[i];
            break;
        }
    }
    if (slot == NULL) {
        return NULL; /* tracking table full: a bounded tool says so instead of guessing */
    }
    unsigned char *raw = malloc(size + 2u * DBG_REDZONE);
    if (raw == NULL) {
        return NULL;
    }
    memset(raw, (int)DBG_CANARY, DBG_REDZONE);
    memset(raw + DBG_REDZONE, (int)DBG_FRESH, size);
    memset(raw + DBG_REDZONE + size, (int)DBG_CANARY, DBG_REDZONE);
    slot->raw = raw;
    slot->size = size;
    slot->file = file;
    slot->line = line;
    live_count++;
    return raw + DBG_REDZONE;
}

static int dbg_free_at(void *ptr, const char *file, int line)
{
    if (ptr == NULL) {
        return DBG_OK;
    }
    struct dbg_record *rec = NULL;
    for (size_t i = 0; i < DBG_MAX_LIVE; i++) {
        if (live[i].raw != NULL && user_of(&live[i]) == (unsigned char *)ptr) {
            rec = &live[i];
            break;
        }
    }
    if (rec == NULL) {
        /* Not live. If it sits in the quarantine it was freed before: a double free. */
        for (size_t i = 0; i < DBG_QUARANTINE; i++) {
            if (quarantine[i].raw != NULL && user_of(&quarantine[i]) == (unsigned char *)ptr) {
                fprintf(stderr, "dbg: double free at %s:%d (allocated at %s:%d)\n", file,
                        line, quarantine[i].file, quarantine[i].line);
                return DBG_ERR_DOUBLE_FREE;
            }
        }
        fprintf(stderr, "dbg: invalid free at %s:%d\n", file, line);
        return DBG_ERR_INVALID_FREE;
    }

    int status = DBG_OK;
    if (!all_bytes_are(rec->raw, DBG_REDZONE, DBG_CANARY)) {
        status |= DBG_ERR_UNDERRUN;
    }
    if (!all_bytes_are(user_of(rec) + rec->size, DBG_REDZONE, DBG_CANARY)) {
        status |= DBG_ERR_OVERRUN;
    }
    if (status != DBG_OK) {
        fprintf(stderr, "dbg: redzone damaged (status %d) in block of %zu bytes allocated "
                        "at %s:%d, detected by free at %s:%d\n",
                status, rec->size, rec->file, rec->line, file, line);
    }

    /* Park the block: poison the user bytes and delay the real free. */
    memset(user_of(rec), (int)DBG_FREED, rec->size);
    evict(&quarantine[quarantine_next]); /* oldest entry leaves to make room */
    quarantine[quarantine_next] = *rec;
    quarantine_next = (quarantine_next + 1u) % DBG_QUARANTINE;
    rec->raw = NULL;
    live_count--;
    return status;
}

#define dbg_malloc(size) dbg_malloc_at((size), __FILE__, __LINE__)
#define dbg_free(ptr)    dbg_free_at((ptr), __FILE__, __LINE__)

/** Number of blocks allocated and not yet freed. */
static size_t dbg_live(void)
{
    return live_count;
}

/** Empty the quarantine. @return how many quarantined blocks had been written after free
 *  since the last call (including ones noticed during earlier evictions). */
static unsigned long dbg_flush(void)
{
    for (size_t i = 0; i < DBG_QUARANTINE; i++) {
        evict(&quarantine[i]);
    }
    unsigned long n = write_after_free_count;
    write_after_free_count = 0;
    return n;
}

/** Print one line per leaked block. @return the number of leaked blocks. */
static size_t dbg_report(FILE *out)
{
    size_t n = 0;
    for (size_t i = 0; i < DBG_MAX_LIVE; i++) {
        if (live[i].raw != NULL) {
            fprintf(out, "dbg: leak: %zu bytes allocated at %s:%d\n", live[i].size,
                    live[i].file, live[i].line);
            n++;
        }
    }
    return n;
}

/* ---- tests ------------------------------------------------------------------------------ */

TEST(clean_use_reports_nothing)
{
    unsigned char *p = dbg_malloc(40);
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_UINT(0, (uintptr_t)p % alignof(max_align_t));
    EXPECT_EQ_UINT(DBG_FRESH, p[0]); /* not zero: catches "malloc gives zeros" bugs */
    EXPECT_EQ_UINT(DBG_FRESH, p[39]);
    memset(p, 0, 40); /* using exactly the 40 bytes is fine */
    EXPECT_EQ_UINT(1, dbg_live());
    EXPECT_EQ_INT(DBG_OK, dbg_free(p));
    EXPECT_EQ_INT(DBG_OK, dbg_free(NULL));
    EXPECT_EQ_UINT(0, dbg_live());
    EXPECT_EQ_UINT(0, dbg_flush());
}

TEST(overrun_and_underrun_are_detected_at_free)
{
    unsigned char *p = dbg_malloc(8);
    unsigned char *q = dbg_malloc(8);
    unsigned char *r = dbg_malloc(8);
    ASSERT_NOT_NULL(r);
    p[8] = 0;                 /* one past the end */
    q[-1] = 0;                /* one before the start */
    r[-1] = 0;
    r[8] = 0;
    EXPECT_EQ_INT(DBG_ERR_OVERRUN, dbg_free(p));
    EXPECT_EQ_INT(DBG_ERR_UNDERRUN, dbg_free(q));
    EXPECT_EQ_INT(DBG_ERR_OVERRUN | DBG_ERR_UNDERRUN, dbg_free(r));
    EXPECT_EQ_UINT(0, dbg_flush());
}

TEST(double_free_and_invalid_free_are_told_apart)
{
    int on_stack = 0;
    unsigned char *p = dbg_malloc(16);
    ASSERT_NOT_NULL(p);
    EXPECT_EQ_INT(DBG_ERR_INVALID_FREE, dbg_free(&on_stack));
    EXPECT_EQ_INT(DBG_ERR_INVALID_FREE, dbg_free(p + 1)); /* interior pointer */
    EXPECT_EQ_UINT(1, dbg_live());
    EXPECT_EQ_INT(DBG_OK, dbg_free(p));
    EXPECT_EQ_INT(DBG_ERR_DOUBLE_FREE, dbg_free(p));
    EXPECT_EQ_UINT(0, dbg_live());
    EXPECT_EQ_UINT(0, dbg_flush());
}

TEST(write_after_free_is_detected_when_the_quarantine_drains)
{
    unsigned char *p = dbg_malloc(24);
    unsigned char *q = dbg_malloc(24);
    ASSERT_NOT_NULL(q);
    EXPECT_EQ_INT(DBG_OK, dbg_free(p));
    EXPECT_EQ_INT(DBG_OK, dbg_free(q));
    EXPECT_EQ_UINT(DBG_FREED, p[0]); /* reads of freed memory see the poison pattern */
    p[5] = 0x42;                     /* the bug: a dangling pointer is written through */
    EXPECT_EQ_UINT(1, dbg_flush());  /* p was modified after free, q was not */
    EXPECT_EQ_UINT(0, dbg_flush());
}

TEST(quarantine_overflow_evicts_oldest_and_still_checks_it)
{
    unsigned char *first = dbg_malloc(8);
    ASSERT_NOT_NULL(first);
    EXPECT_EQ_INT(DBG_OK, dbg_free(first));
    first[0] = 1; /* write after free, then push it out of the quarantine */
    for (size_t i = 0; i < DBG_QUARANTINE; i++) {
        EXPECT_EQ_INT(DBG_OK, dbg_free(dbg_malloc(8)));
    }
    EXPECT_EQ_UINT(1, dbg_flush()); /* counted when it was evicted */
}

TEST(leaks_are_counted_and_reported_with_their_origin)
{
    void *a = dbg_malloc(10);
    void *b = dbg_malloc(20);
    ASSERT_NOT_NULL(b);
    EXPECT_EQ_UINT(2, dbg_live());
    EXPECT_EQ_UINT(2, dbg_report(stdout)); /* prints file:line of both allocations */
    EXPECT_EQ_INT(DBG_OK, dbg_free(a));
    EXPECT_EQ_INT(DBG_OK, dbg_free(b));
    EXPECT_EQ_UINT(0, dbg_report(stdout));
    EXPECT_EQ_UINT(0, dbg_flush());
}

TEST(table_full_and_bad_sizes_return_null)
{
    void *held[DBG_MAX_LIVE];
    for (size_t i = 0; i < DBG_MAX_LIVE; i++) {
        held[i] = dbg_malloc(4);
        ASSERT_NOT_NULL(held[i]);
    }
    EXPECT_NULL(dbg_malloc(4)); /* table full */
    for (size_t i = 0; i < DBG_MAX_LIVE; i++) {
        EXPECT_EQ_INT(DBG_OK, dbg_free(held[i]));
    }
    EXPECT_NULL(dbg_malloc(0));
    EXPECT_NULL(dbg_malloc(SIZE_MAX));
    EXPECT_EQ_UINT(0, dbg_live());
    EXPECT_EQ_UINT(0, dbg_flush());
}

int main(void)
{
    RUN_TEST(clean_use_reports_nothing);
    RUN_TEST(overrun_and_underrun_are_detected_at_free);
    RUN_TEST(double_free_and_invalid_free_are_told_apart);
    RUN_TEST(write_after_free_is_detected_when_the_quarantine_drains);
    RUN_TEST(quarantine_overflow_evicts_oldest_and_still_checks_it);
    RUN_TEST(leaks_are_counted_and_reported_with_their_origin);
    RUN_TEST(table_full_and_bad_sizes_return_null);
    return UTEST_REPORT();
}
