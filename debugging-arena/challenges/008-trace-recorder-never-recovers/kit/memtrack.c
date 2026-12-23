/**
 * @file memtrack.c
 * @brief Heap accounting layer (see memtrack.h). READ-ONLY part of the challenge kit.
 *
 * Each block handed out is preceded by a small header that links it into a list of live
 * blocks. Counting, listing and validating blocks are walks over that list.
 */
#include "memtrack.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MT_MAGIC_LIVE 0x4D54524BUL /* "MTRK" */
#define MT_MAGIC_DEAD 0xDEADB10CUL

/*
 * The list links are stored XOR-ed with a constant instead of as plain pointers. A leak
 * checker (LeakSanitizer, Valgrind) decides that a block is leaked when it finds no pointer to
 * it anywhere; plain links would make every forgotten block "still reachable" through this
 * list and hide the very leaks one is looking for.
 */
#define MT_LINK_MASK ((uintptr_t)0x5A5A5A5A5A5A5A5AULL)

struct mt_node {
    uintptr_t prev; /* disguised struct mt_node * */
    uintptr_t next; /* disguised struct mt_node * */
    size_t size;
    unsigned long serial;
    unsigned long magic;
};

/* The union makes the header a multiple of the strictest alignment, so the user area that
 * follows it is aligned for any type, exactly like a pointer from malloc(). */
union mt_header {
    struct mt_node node;
    max_align_t align;
};

static uintptr_t g_head = MT_LINK_MASK; /* oldest live block, disguised */
static uintptr_t g_tail = MT_LINK_MASK; /* newest live block, disguised */
static size_t g_live_blocks;
static size_t g_live_bytes;
static size_t g_peak_bytes;
static unsigned long g_total_allocs;
static long g_fail_countdown = -1;
static size_t g_quota;
static unsigned long g_break_serial;
static int g_env_checked;

static uintptr_t hide(struct mt_node *node)
{
    return (uintptr_t)node ^ MT_LINK_MASK;
}

static struct mt_node *reveal(uintptr_t link)
{
    return (struct mt_node *)(link ^ MT_LINK_MASK);
}

void mt_breakpoint(void)
{
    /* A side effect the optimiser cannot remove, so the function keeps an address. */
    static volatile unsigned long hits;
    hits++;
}

static void check_env_once(void)
{
    if (g_env_checked) {
        return;
    }
    g_env_checked = 1;
    const char *text = getenv("MT_BREAK_SERIAL");
    if (text != NULL && g_break_serial == 0) {
        g_break_serial = strtoul(text, NULL, 10);
    }
}

/* Decide whether this request must fail (injected fault or quota). */
static int must_fail(size_t size)
{
    if (g_fail_countdown == 0) {
        g_fail_countdown = -1;
        return 1;
    }
    if (g_fail_countdown > 0) {
        g_fail_countdown--;
    }
    if (g_quota != 0 && (size > g_quota || g_live_bytes > g_quota - size)) {
        return 1;
    }
    return 0;
}

static void link_block(struct mt_node *node, size_t size)
{
    node->size = size;
    node->serial = ++g_total_allocs;
    node->magic = MT_MAGIC_LIVE;
    node->next = hide(NULL);
    node->prev = g_tail;
    if (reveal(g_tail) != NULL) {
        reveal(g_tail)->next = hide(node);
    } else {
        g_head = hide(node);
    }
    g_tail = hide(node);
    g_live_blocks++;
    g_live_bytes += size;
    if (g_live_bytes > g_peak_bytes) {
        g_peak_bytes = g_live_bytes;
    }
    if (g_break_serial != 0 && node->serial == g_break_serial) {
        mt_breakpoint();
    }
}

static void unlink_block(struct mt_node *node)
{
    if (reveal(node->prev) != NULL) {
        reveal(node->prev)->next = node->next;
    } else {
        g_head = node->next;
    }
    if (reveal(node->next) != NULL) {
        reveal(node->next)->prev = node->prev;
    } else {
        g_tail = node->prev;
    }
    g_live_blocks--;
    g_live_bytes -= node->size;
    node->magic = MT_MAGIC_DEAD;
}

static struct mt_node *node_of(void *ptr)
{
    union mt_header *header = (union mt_header *)ptr - 1;
    if (header->node.magic != MT_MAGIC_LIVE) {
        fprintf(stderr, "memtrack: %p is not a live block (%s)\n", ptr,
                header->node.magic == MT_MAGIC_DEAD ? "already freed" : "not from memtrack");
        abort();
    }
    return &header->node;
}

void *mt_malloc(size_t size)
{
    check_env_once();
    if (size > SIZE_MAX - sizeof(union mt_header) || must_fail(size)) {
        return NULL;
    }
    union mt_header *header = malloc(sizeof *header + size);
    if (header == NULL) {
        return NULL;
    }
    link_block(&header->node, size);
    return header + 1;
}

void *mt_calloc(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    size_t total = count * size;
    void *ptr = mt_malloc(total);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void *mt_realloc(void *ptr, size_t size)
{
    if (ptr == NULL) {
        return mt_malloc(size);
    }
    struct mt_node *old = node_of(ptr);
    if (size == 0) {
        return NULL;
    }
    /* Build the new block first; the old one is released only once the new one exists.
     * That is what gives realloc() its "on failure the original is untouched" guarantee. */
    void *fresh = mt_malloc(size);
    if (fresh == NULL) {
        return NULL;
    }
    memcpy(fresh, ptr, old->size < size ? old->size : size);
    unlink_block(old);
    free((union mt_header *)ptr - 1);
    return fresh;
}

void mt_free(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    struct mt_node *node = node_of(ptr);
    unlink_block(node);
    free((union mt_header *)ptr - 1);
}

char *mt_strndup(const char *text, size_t len)
{
    char *copy = mt_malloc(len + 1);
    if (copy != NULL) {
        memcpy(copy, text, len);
        copy[len] = '\0';
    }
    return copy;
}

char *mt_strdup(const char *text)
{
    return mt_strndup(text, strlen(text));
}

size_t mt_live_blocks(void)
{
    return g_live_blocks;
}

size_t mt_live_bytes(void)
{
    return g_live_bytes;
}

size_t mt_peak_bytes(void)
{
    return g_peak_bytes;
}

void mt_reset_peak(void)
{
    g_peak_bytes = g_live_bytes;
}

unsigned long mt_total_allocs(void)
{
    return g_total_allocs;
}

void mt_fail_after(long successes)
{
    g_fail_countdown = successes < 0 ? -1 : successes;
}

int mt_fail_pending(void)
{
    return g_fail_countdown >= 0;
}

void mt_set_quota(size_t bytes)
{
    g_quota = bytes;
}

void mt_break_on_serial(unsigned long serial)
{
    g_break_serial = serial;
    g_env_checked = 1;
}

void mt_dump_live(FILE *out)
{
    fprintf(out, "memtrack: %lu live block(s), %lu byte(s)\n", (unsigned long)g_live_blocks,
            (unsigned long)g_live_bytes);
    for (const struct mt_node *node = reveal(g_head); node != NULL; node = reveal(node->next)) {
        const unsigned char *bytes =
            (const unsigned char *)((const union mt_header *)(const void *)node + 1);
        size_t shown = node->size < 24 ? node->size : 24;
        fprintf(out, "  #%-7lu %6lu bytes  \"", node->serial, (unsigned long)node->size);
        for (size_t i = 0; i < shown; i++) {
            fputc(bytes[i] >= 0x20 && bytes[i] < 0x7F ? bytes[i] : '.', out);
        }
        fprintf(out, "\"%s\n", node->size > shown ? "..." : "");
    }
}
