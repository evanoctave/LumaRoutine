#include "gw_stats.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

/* One row per link plus the counter for input that belongs to no link. */
static struct {
    gw_link_stats_t link[GW_MAX_LINKS];
    uint64_t format_errors;
} s_stats;

/* Protects every read and every write of s_stats: the receive workers that update the
 * counters as well as the management commands that read or clear them. */
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;

void gw_stats_init(void)
{
    gw_stats_reset();
}

void gw_stats_on_frame(unsigned link, size_t len, bool crc_ok)
{
    if (link >= GW_MAX_LINKS) {
        gw_stats_on_format_error();
        return;
    }
    gw_link_stats_t *ls = &s_stats.link[link];

    /* Every receive worker comes through here, so each update of a row is a critical
     * section: `x++` and `x += n` are a load, an add and a store, and min/max are a
     * compare followed by a store. */
    pthread_mutex_lock(&s_lock);
    if (!crc_ok) {
        ls->crc_errors++;
    } else {
        if (ls->frames == 0u || len < ls->min_len) {
            ls->min_len = (uint32_t)len;
        }
        if (len > ls->max_len) {
            ls->max_len = (uint32_t)len;
        }
        ls->frames++;
        ls->bytes += len;
    }
    pthread_mutex_unlock(&s_lock);
}

void gw_stats_on_format_error(void)
{
    pthread_mutex_lock(&s_lock);
    s_stats.format_errors++;
    pthread_mutex_unlock(&s_lock);
}

int gw_stats_snapshot(unsigned link, gw_link_stats_t *out)
{
    if (link >= GW_MAX_LINKS || out == NULL) {
        return -1;
    }
    pthread_mutex_lock(&s_lock);
    *out = s_stats.link[link];
    pthread_mutex_unlock(&s_lock);
    return 0;
}

void gw_stats_totals(gw_link_stats_t *out)
{
    gw_link_stats_t sum;
    memset(&sum, 0, sizeof sum);

    pthread_mutex_lock(&s_lock);
    for (unsigned i = 0; i < GW_MAX_LINKS; i++) {
        const gw_link_stats_t *ls = &s_stats.link[i];
        if (ls->frames != 0u) {
            if (sum.frames == 0u || ls->min_len < sum.min_len) {
                sum.min_len = ls->min_len;
            }
            if (ls->max_len > sum.max_len) {
                sum.max_len = ls->max_len;
            }
        }
        sum.frames += ls->frames;
        sum.bytes += ls->bytes;
        sum.crc_errors += ls->crc_errors;
    }
    pthread_mutex_unlock(&s_lock);

    *out = sum;
}

uint64_t gw_stats_format_errors(void)
{
    pthread_mutex_lock(&s_lock);
    uint64_t n = s_stats.format_errors;
    pthread_mutex_unlock(&s_lock);
    return n;
}

void gw_stats_reset(void)
{
    pthread_mutex_lock(&s_lock);
    memset(&s_stats, 0, sizeof s_stats);
    pthread_mutex_unlock(&s_lock);
}

int gw_stats_format(char *buf, size_t cap)
{
    gw_link_stats_t rows[GW_MAX_LINKS];
    uint64_t format_errors;

    pthread_mutex_lock(&s_lock);
    memcpy(rows, s_stats.link, sizeof rows);
    format_errors = s_stats.format_errors;
    pthread_mutex_unlock(&s_lock);

    int total = snprintf(buf, cap, "link     frames       bytes  crc_err  min  max\n");
    for (unsigned i = 0; i < GW_MAX_LINKS; i++) {
        if (rows[i].frames == 0u && rows[i].crc_errors == 0u) {
            continue;                                   /* idle links are not listed */
        }
        size_t used = (total < 0 || (size_t)total >= cap) ? cap : (size_t)total;
        int n = snprintf(buf + used, cap - used, "%4u %10llu %11llu %8llu %4u %4u\n", i,
                         (unsigned long long)rows[i].frames, (unsigned long long)rows[i].bytes,
                         (unsigned long long)rows[i].crc_errors, (unsigned)rows[i].min_len,
                         (unsigned)rows[i].max_len);
        if (n < 0) {
            return n;
        }
        total += n;
    }
    size_t used = (total < 0 || (size_t)total >= cap) ? cap : (size_t)total;
    int n = snprintf(buf + used, cap - used, "unparseable input: %llu\n",
                     (unsigned long long)format_errors);
    return (n < 0) ? n : total + n;
}
