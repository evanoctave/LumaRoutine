#include "block_pool.h"

#include "semihost.h"

static void pool_fault(const char *what)
{
    semihost_write0("\npool: ");
    semihost_write0(what);
    semihost_write0("\n");
    semihost_exit(71);
    for (;;) { }
}

void pool_init(block_pool_t *p, void *storage, size_t block_size, unsigned count)
{
    if (count > POOL_MAX_BLOCKS) {
        pool_fault("too many blocks");
    }
    p->storage = storage;
    p->block_size = block_size;
    p->count = count;
    p->nfree = count;
    for (unsigned i = 0; i < count; i++) {
        p->free_stack[i] = (uint8_t)(count - 1u - i);   /* block 0 is handed out first */
        p->in_use[i] = 0;
    }
}

void *pool_alloc(block_pool_t *p)
{
    if (p->nfree == 0) {
        return NULL;
    }
    unsigned i = p->free_stack[--p->nfree];
    p->in_use[i] = 1;
    return p->storage + i * p->block_size;
}

void pool_free(block_pool_t *p, void *block)
{
    size_t offset = (size_t)((unsigned char *)block - p->storage);
    size_t i = offset / p->block_size;
    if (i >= p->count || offset % p->block_size != 0) {
        pool_fault("free of a pointer that is not a block");
    }
    if (!p->in_use[i]) {
        pool_fault("double free");
    }
    p->in_use[i] = 0;
    unsigned char *bytes = block;
    for (size_t k = 0; k < p->block_size; k++) {
        bytes[k] = POOL_POISON;
    }
    p->free_stack[p->nfree++] = (uint8_t)i;
}

unsigned pool_used(const block_pool_t *p)
{
    return p->count - p->nfree;
}
