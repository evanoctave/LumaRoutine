/* pool.c - free blocks form a singly linked list threaded through the blocks themselves. */
#include "pool.h"

#include <stdint.h>

size_t pool_init(pool_t *p, void *storage, size_t storage_len, size_t block_size)
{
    if (p == NULL || storage == NULL || block_size < sizeof(pool_link_t) ||
        block_size % sizeof(void *) != 0u || (uintptr_t)storage % sizeof(void *) != 0u) {
        return 0;
    }
    p->block_size = block_size;
    p->capacity = storage_len / block_size;
    p->in_use = 0;
    p->free_head = NULL;

    /* push from the last block down, so that allocation starts at the bottom */
    unsigned char *base = storage;
    for (size_t i = p->capacity; i > 0u; i--) {
        pool_link_t *link = (pool_link_t *)(void *)(base + (i - 1u) * block_size);
        link->next = p->free_head;
        p->free_head = link;
    }
    return p->capacity;
}

void *pool_alloc(pool_t *p)
{
    pool_link_t *head = p->free_head;
    if (head == NULL) {
        return NULL;
    }
    p->free_head = head->next;
    p->in_use++;
    return head;
}

void pool_free(pool_t *p, void *block)
{
    if (block == NULL) {
        return;
    }
    pool_link_t *link = block;
    link->next = p->free_head;
    p->free_head = link;
    p->in_use--;
}
