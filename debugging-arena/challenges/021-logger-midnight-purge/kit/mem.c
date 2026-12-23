/* Debug heap, see mem.h.  This file is part of the test kit: read it, do not edit it. */
#define _DEFAULT_SOURCE   /* glibc: MAP_ANON, sigaction with -std=c11 */
#define _DARWIN_C_SOURCE  /* macOS: MAP_ANON with -std=c11 */

#include "mem.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned mem_watch_serial = 0;

static size_t g_live;
static size_t g_total;

/* A real, never-inlined function so that a debugger always has somewhere to stop.  The empty
 * asm statement is the documented GCC/Clang way to keep calls to it from being removed. */
__attribute__((noinline)) void mem_watch_hit(unsigned serial, void *ptr)
{
    (void)serial;
    (void)ptr;
    __asm__("");
}

#ifdef MEM_PASSTHROUGH
/* ------------------------------------------------------------------ plain C library heap */

void *mem_alloc(size_t size)
{
    void *p = malloc(size != 0 ? size : 1);
    if (p != NULL) {
        g_live++;
        g_total++;
    }
    return p;
}

void mem_free(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    g_live--;
    free(ptr);
}

#else
/* ------------------------------------------------------------------ page-per-block heap */

#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

struct block {
    unsigned char *map;      /* start of the mapping                       */
    size_t         data_len; /* bytes of the mapping that hold the block   */
    size_t         map_len;  /* data_len + one guard page                  */
    unsigned char *user;     /* pointer handed to the caller               */
    size_t         size;     /* size the caller asked for                  */
    unsigned       serial;   /* 1, 2, 3 ... in allocation order            */
    int            live;     /* 1 until mem_free()                         */
};

static struct block *g_blocks;     /* bookkeeping lives on the ordinary C heap */
static size_t        g_nblocks;
static size_t        g_capacity;
static size_t        g_page;

static void say(const char *text)
{
    size_t len = strlen(text);
    while (len > 0) {
        ssize_t n = write(STDERR_FILENO, text, len);
        if (n <= 0) {
            break;
        }
        text += n;
        len -= (size_t)n;
    }
}

static struct block *find_by_user(const void *ptr)
{
    for (size_t i = g_nblocks; i-- > 0; ) {
        if (g_blocks[i].user == (const unsigned char *)ptr) {
            return &g_blocks[i];
        }
    }
    return NULL;
}

static struct block *find_containing(const void *addr)
{
    const unsigned char *a = addr;
    for (size_t i = g_nblocks; i-- > 0; ) {
        const struct block *b = &g_blocks[i];
        if (a >= b->map && a < b->map + b->map_len) {
            return &g_blocks[i];
        }
    }
    return NULL;
}

/* Runs on SIGSEGV/SIGBUS.  snprintf() is not formally async-signal-safe; for a debug aid that
 * reports a fault the program itself caused synchronously, that is an accepted compromise. */
static void on_fault(int sig, siginfo_t *info, void *context)
{
    char line[200];
    const struct block *b = find_containing(info->si_addr);
    (void)context;

    if (b == NULL) {
        (void)snprintf(line, sizeof line,
                       "\nmem: fault at address %p, which is not inside any block of this heap\n",
                       info->si_addr);
    } else if (!b->live) {
        long off = (long)((const unsigned char *)info->si_addr - b->user);
        (void)snprintf(line, sizeof line,
                       "\nmem: access to FREED block #%u (%zu bytes) at offset %ld, address %p\n",
                       b->serial, b->size, off, info->si_addr);
    } else {
        long off = (long)((const unsigned char *)info->si_addr - b->user);
        (void)snprintf(line, sizeof line,
                       "\nmem: access outside live block #%u (%zu bytes) at offset %ld, address %p\n",
                       b->serial, b->size, off, info->si_addr);
    }
    say(line);

    /* Let the faulting instruction run again with the default action: the process dies from
     * the original signal, so a debugger or the shell sees an honest SIGSEGV/SIGBUS. */
    (void)signal(sig, SIG_DFL);
}

static void install_handler(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO;
    (void)sigemptyset(&sa.sa_mask);
    (void)sigaction(SIGSEGV, &sa, NULL);
    (void)sigaction(SIGBUS, &sa, NULL);   /* macOS reports protection faults as SIGBUS */
}

void *mem_alloc(size_t size)
{
    if (g_page == 0) {
        g_page = (size_t)sysconf(_SC_PAGESIZE);
        install_handler();
    }
    if (size == 0) {
        size = 1;
    }
    if (size > SIZE_MAX / 2) {
        return NULL;
    }
    if (g_nblocks == g_capacity) {
        size_t cap = g_capacity != 0 ? g_capacity * 2 : 256;
        struct block *grown = realloc(g_blocks, cap * sizeof *grown);
        if (grown == NULL) {
            return NULL;
        }
        g_blocks = grown;
        g_capacity = cap;
    }

    size_t rounded = (size + 15u) & ~(size_t)15u;              /* keep max_align_t alignment */
    size_t data_len = (rounded + g_page - 1) / g_page * g_page;
    size_t map_len = data_len + g_page;
    unsigned char *map = mmap(NULL, map_len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (map == MAP_FAILED) {
        return NULL;
    }
    (void)mprotect(map + data_len, g_page, PROT_NONE);         /* guard page behind the block */

    struct block *b = &g_blocks[g_nblocks++];
    b->map = map;
    b->data_len = data_len;
    b->map_len = map_len;
    b->user = map + data_len - rounded;                        /* block ends at the guard page */
    b->size = size;
    b->serial = (unsigned)(g_total + 1);
    b->live = 1;
    memset(map, 0xCD, data_len);                               /* "never initialised" pattern */

    g_live++;
    g_total++;
    if (mem_watch_serial != 0 && b->serial == mem_watch_serial) {
        mem_watch_hit(b->serial, b->user);
    }
    return b->user;
}

void mem_free(void *ptr)
{
    char line[200];
    if (ptr == NULL) {
        return;
    }
    struct block *b = find_by_user(ptr);
    if (b == NULL) {
        const struct block *inside = find_containing(ptr);
        if (inside != NULL) {
            (void)snprintf(line, sizeof line,
                           "\nmem: mem_free(%p): pointer is inside block #%u but is not its start\n",
                           ptr, inside->serial);
        } else {
            (void)snprintf(line, sizeof line,
                           "\nmem: mem_free(%p): pointer was never returned by this heap\n", ptr);
        }
        say(line);
        abort();
    }
    if (!b->live) {
        (void)snprintf(line, sizeof line,
                       "\nmem: DOUBLE FREE of block #%u (%zu bytes), address %p\n",
                       b->serial, b->size, ptr);
        say(line);
        abort();
    }
    if (mem_watch_serial != 0 && b->serial == mem_watch_serial) {
        mem_watch_hit(b->serial, b->user);
    }
    b->live = 0;
    g_live--;
    /* Keep the address range reserved for ever, but take away every access right. */
    (void)mprotect(b->map, b->map_len, PROT_NONE);
}

#endif /* MEM_PASSTHROUGH */

/* ------------------------------------------------------------------ common helpers */

void *mem_calloc(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    size_t total = count * size;
    void *p = mem_alloc(total);
    if (p != NULL) {
        memset(p, 0, total);
    }
    return p;
}

char *mem_strdup(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = mem_alloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

size_t mem_live(void)
{
    return g_live;
}

size_t mem_total(void)
{
    return g_total;
}
