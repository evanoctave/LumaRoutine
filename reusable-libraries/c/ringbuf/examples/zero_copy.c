/*
 * Example: zero-copy filling and draining.
 *
 * Many data sources and sinks want "a pointer and a length" - read() and write() on a socket or
 * serial port, or a DMA controller that copies between a peripheral and memory on its own. With
 * the region calls they work directly on the ring's storage, without an intermediate buffer:
 *
 *     fill:   write_region -> let the source write into it -> write_commit(what it produced)
 *     drain:  read_region  -> let the sink take from it    -> read_commit(what it accepted)
 *
 * A region is always contiguous, so data that wraps around the end of the storage takes two
 * rounds. The output below shows exactly that.
 *
 * The source and the sink are simulated: device_receive() behaves like a non-blocking read()
 * (it produces at most `max` bytes, often fewer), device_send() like a non-blocking write().
 *
 * Build and run:  make && ./build/ringbuf_zero_copy
 */
#include <stdio.h>
#include <string.h>

#include "eos/ringbuf.h"

static const char message[] = "The quick brown fox jumps over the lazy dog. ";
static size_t message_position;

/* Simulated source: writes up to `max` bytes (at most 10 per call) into dst. */
static size_t device_receive(uint8_t *dst, size_t max)
{
    size_t remaining = (sizeof message - 1u) - message_position;
    size_t count = (max < 10u) ? max : 10u;

    if (count > remaining) {
        count = remaining;
    }
    memcpy(dst, message + message_position, count);
    message_position += count;
    return count;
}

/* Simulated sink: accepts up to 7 bytes per call. */
static size_t device_send(const uint8_t *src, size_t len)
{
    size_t count = (len < 7u) ? len : 7u;

    printf("    sent %zu: \"%.*s\"\n", count, (int)count, (const char *)src);
    return count;
}

/* Move as much as possible from the source into the ring. Returns bytes moved. */
static size_t fill(eos_ringbuf_t *ring)
{
    size_t total = 0;

    for (;;) {
        uint8_t *region;
        size_t space = eos_ringbuf_write_region(ring, &region);
        size_t count = (space > 0u) ? device_receive(region, space) : 0u;

        if (count == 0u) {
            return total; /* ring full or source dry */
        }
        (void)eos_ringbuf_write_commit(ring, count); /* cannot fail: count <= space */
        printf("  filled %zu at offset %zu\n", count, (size_t)(region - ring->storage));
        total += count;
    }
}

/* Move up to `budget` bytes from the ring to the sink. */
static void drain(eos_ringbuf_t *ring, size_t budget)
{
    while (budget > 0u) {
        const uint8_t *region;
        size_t available = eos_ringbuf_read_region(ring, &region);
        size_t count;

        if (available == 0u) {
            return;
        }
        count = device_send(region, (available < budget) ? available : budget);
        (void)eos_ringbuf_read_commit(ring, count); /* cannot fail: count <= available */
        budget -= count;
    }
}

int main(void)
{
    static uint8_t storage[16];
    eos_ringbuf_t ring;

    if (eos_ringbuf_init(&ring, storage, sizeof storage) != EOS_OK) {
        return 1;
    }
    /* Alternate: fill until full, drain 11 bytes. After the first round the unread data and
     * the free space no longer start at offset 0, so sooner or later each of them wraps around
     * the end of the 16-byte array and its loop needs two passes. */
    for (int round = 1; round <= 4; round++) {
        printf("round %d\n", round);
        (void)fill(&ring);
        drain(&ring, 11u);
    }
    printf("flush\n");
    drain(&ring, sizeof storage);
    return 0;
}
