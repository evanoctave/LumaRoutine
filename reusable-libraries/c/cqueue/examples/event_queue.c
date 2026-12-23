/*
 * Example: an event queue driving a main loop, with an urgent event that jumps the queue.
 *
 * A common firmware structure: interrupt handlers and timers do not act on what they detect,
 * they post a small event record and return; the main loop pops events one at a time and runs
 * the corresponding handler to completion. Ordinary events are appended with eos_cqueue_push();
 * a fault is inserted with eos_cqueue_push_front() so that it is handled before anything that
 * was already waiting.
 *
 * This demo is single-threaded, so it needs no locking. On a real target, where events are
 * posted from interrupt handlers, every queue call must be wrapped in a critical section - see
 * "Concurrency and interrupt safety" in the README.
 *
 * Build and run:  make && ./build/cqueue_event_queue
 */
#include <stdio.h>

#include "eos/compiler.h"
#include "eos/cqueue.h"

typedef enum { EVENT_BUTTON, EVENT_SAMPLE, EVENT_FAULT } event_kind_t;

typedef struct {
    event_kind_t kind;
    int value; /* button number, sample value or fault code */
} event_t;

static event_t event_storage[4]; /* an array of the element type: right size, right alignment */
static eos_cqueue_t events;
static unsigned events_lost;

static const char *kind_name(event_kind_t kind)
{
    switch (kind) {
    case EVENT_BUTTON: return "BUTTON";
    case EVENT_SAMPLE: return "SAMPLE";
    case EVENT_FAULT:  return "FAULT";
    }
    return "?";
}

static void post(event_kind_t kind, int value)
{
    event_t event = {kind, value};
    eos_status_t status = (kind == EVENT_FAULT) ? eos_cqueue_push_front(&events, &event)
                                                : eos_cqueue_push(&events, &event);

    if (status != EOS_OK) {
        events_lost++; /* a full queue is information: count it, never ignore it silently */
        printf("  post %s(%d) refused: %s\n", kind_name(kind), value, eos_status_str(status));
    }
}

/* eos_cqueue_foreach() callback: print one pending event without removing it. */
static bool print_pending(const void *element, size_t index, void *context)
{
    const event_t *event = element; /* valid cast: the storage is an event_t array */

    EOS_UNUSED(context);
    printf("  pending[%zu] = %s(%d)\n", index, kind_name(event->kind), event->value);
    return true;
}

static void dispatch_all(void)
{
    event_t event;

    while (eos_cqueue_pop(&events, &event) == EOS_OK) {
        printf("  handle %s(%d)\n", kind_name(event.kind), event.value);
    }
}

int main(void)
{
    if (eos_cqueue_init(&events, event_storage, sizeof event_storage[0],
                        EOS_ARRAY_LEN(event_storage)) != EOS_OK) {
        return 1;
    }

    printf("three ordinary events, then a fault\n");
    post(EVENT_BUTTON, 1);
    post(EVENT_SAMPLE, 512);
    post(EVENT_SAMPLE, 530);
    post(EVENT_FAULT, 7); /* goes to the front */
    (void)eos_cqueue_foreach(&events, print_pending, NULL);

    printf("the queue is full (%zu of %zu): one more event is refused\n",
           eos_cqueue_count(&events), eos_cqueue_capacity(&events));
    post(EVENT_BUTTON, 2);

    printf("main loop runs\n");
    dispatch_all();
    printf("events lost: %u\n", events_lost);
    return 0;
}
