/**
 * @file osal_demo.c
 * @brief A sampling thread hands readings to the main thread: the mutex protects the shared
 *        data, the counting semaphore says "there is something to read".
 *
 * Only eos/osal.h is used, so the same source builds for any port that has threads. This is
 * the pattern the OSAL exists for: write and test the logic on the host, move it to an RTOS
 * later by swapping the port.
 *
 * Run: ./build/osal_demo
 */
#include <stdint.h>
#include <stdio.h>

#include "eos/osal.h"

enum { SAMPLE_COUNT = 5, SAMPLE_PERIOD_MS = 20, SLOTS = 4 };

struct mailbox {
    eos_osal_mutex_t lock;  /* protects slots[], head and count */
    eos_osal_sem_t readable; /* one unit per unread sample */
    int32_t slots[SLOTS];
    unsigned head;
    unsigned count;
};

static void mailbox_post(struct mailbox *box, int32_t value)
{
    (void)eos_osal_mutex_lock(&box->lock);
    if (box->count < SLOTS) {
        box->slots[(box->head + box->count) % SLOTS] = value;
        box->count++;
    }
    (void)eos_osal_mutex_unlock(&box->lock);
    /* Give AFTER unlocking: the reader it wakes can take the mutex straight away. */
    (void)eos_osal_sem_give(&box->readable);
}

/* Returns EOS_OK and a value, or EOS_ERR_TIMEOUT when nothing arrived in time. */
static eos_status_t mailbox_fetch(struct mailbox *box, int32_t *value, uint32_t timeout_ms)
{
    const eos_status_t st = eos_osal_sem_take(&box->readable, timeout_ms);
    if (st != EOS_OK) {
        return st;
    }
    (void)eos_osal_mutex_lock(&box->lock);
    *value = box->slots[box->head];
    box->head = (box->head + 1u) % SLOTS;
    box->count--;
    (void)eos_osal_mutex_unlock(&box->lock);
    return EOS_OK;
}

static void sampler_thread(void *arg)
{
    struct mailbox *box = (struct mailbox *)arg;
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        eos_osal_sleep_ms(SAMPLE_PERIOD_MS);
        mailbox_post(box, 2000 + (i * 15)); /* stand-in for a sensor reading, in 0.01 degC */
    }
}

int main(void)
{
    static struct mailbox box; /* static: zero-initialised, and outlives the thread */
    eos_osal_thread_t sampler;
    const eos_osal_thread_attr_t attr = {"sampler", 4096u, EOS_OSAL_PRIORITY_DEFAULT};

    if ((eos_osal_mutex_init(&box.lock) != EOS_OK) ||
        (eos_osal_sem_init(&box.readable, 0, SLOTS) != EOS_OK) ||
        (eos_osal_thread_create(&sampler, &attr, sampler_thread, &box) != EOS_OK)) {
        fprintf(stderr, "setup failed\n");
        return 1;
    }
    printf("started thread \"%s\"\n", eos_osal_thread_name(&sampler));

    int received = 0;
    while (received < SAMPLE_COUNT) {
        int32_t centi_degrees = 0;
        const eos_status_t st = mailbox_fetch(&box, &centi_degrees, 1000u);
        if (st == EOS_OK) {
            received++;
            printf("sample %d: %ld.%02ld degC\n", received, (long)(centi_degrees / 100),
                   (long)(centi_degrees % 100));
        } else {
            printf("no sample within 1 s: %s\n", eos_status_str(st));
            break;
        }
    }

    /* The sampler has stopped; a further fetch must time out instead of blocking forever. */
    int32_t unused = 0;
    printf("after the last sample: %s\n", eos_status_name(mailbox_fetch(&box, &unused, 50u)));

    (void)eos_osal_thread_join(&sampler);
    (void)eos_osal_sem_destroy(&box.readable);
    (void)eos_osal_mutex_destroy(&box.lock);
    return (received == SAMPLE_COUNT) ? 0 : 1;
}
