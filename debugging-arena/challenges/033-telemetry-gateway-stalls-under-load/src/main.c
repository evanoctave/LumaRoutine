/* Telemetry gateway, host soak build.
 *
 * Four device handler threads connect, send a burst of frames and disconnect, over and
 * over. One transmit thread pumps the uplink queue into a simulated cloud link. The main
 * thread prints the counters four times a second and stops the soak after six seconds.
 *
 *   usage: gateway [SECONDS]      (default 6)
 */
#include "session.h"
#include "uplink.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define DEVICE_THREADS  4
#define BURST_FRAMES    6
#define STATUS_EVERY_MS 250

static atomic_bool g_stop;
static atomic_uint g_connects;

static uint32_t clock_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static void sleep_us(long us)
{
    struct timespec ts = { us / 1000000L, (us % 1000000L) * 1000L };
    nanosleep(&ts, NULL);
}

/* Simulated cloud link: "transmitting" a frame is a checksum over its bytes; it always
 * succeeds. */
static atomic_uint g_link_checksum;

static int cloud_send(void *ctx, const uplink_frame_t *frame)
{
    unsigned sum = (unsigned)frame->sid + frame->seq;

    (void)ctx;
    for (unsigned i = 0; i < frame->len; i++) {
        sum = sum * 31u + frame->data[i];
    }
    atomic_fetch_add(&g_link_checksum, sum);
    return 0;
}

static void *transmit_main(void *arg)
{
    (void)arg;
    while (!atomic_load(&g_stop)) {
        if (uplink_pump() == 0) {
            sleep_us(50);                /* queue empty */
        }
    }
    return NULL;
}

static void *device_main(void *arg)
{
    const uint16_t device_id = (uint16_t)(1000u + *(const unsigned *)arg);
    uint8_t        payload[16] = { 0 };

    while (!atomic_load(&g_stop)) {
        const int sid = session_open(device_id);
        if (sid < 0) {
            sleep_us(100);
            continue;
        }
        atomic_fetch_add(&g_connects, 1u);
        for (uint32_t seq = 1; seq <= BURST_FRAMES; seq++) {
            payload[0] = (uint8_t)seq;
            while (uplink_enqueue(sid, seq, payload, sizeof payload) == UPLINK_E_FULL &&
                   !atomic_load(&g_stop)) {
                sleep_us(50);
            }
        }
        sleep_us(100);                   /* the device stays connected for a moment */
        (void)session_close(sid);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    pthread_t devices[DEVICE_THREADS], transmit;
    unsigned  ids[DEVICE_THREADS];
    long      seconds = 6;

    if (argc > 1) {
        seconds = strtol(argv[1], NULL, 10);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    session_init(clock_ms);
    uplink_init(cloud_send, NULL);
    printf("gateway: soak with %d device threads for %ld s\n", DEVICE_THREADS, seconds);

    if (pthread_create(&transmit, NULL, transmit_main, NULL) != 0) {
        return 1;
    }
    for (unsigned i = 0; i < DEVICE_THREADS; i++) {
        ids[i] = i;
        if (pthread_create(&devices[i], NULL, device_main, &ids[i]) != 0) {
            return 1;
        }
    }

    for (long t = STATUS_EVERY_MS; t <= seconds * 1000; t += STATUS_EVERY_MS) {
        uplink_stats_t st;
        sleep_us(STATUS_EVERY_MS * 1000L);
        uplink_get_stats(&st);
        printf("[%5ld ms] connects=%-6u sent=%-6u dropped=%-6u pending=%-2u open=%u\n", t,
               atomic_load(&g_connects), (unsigned)st.sent, (unsigned)st.dropped,
               (unsigned)st.pending, session_open_count());
    }

    atomic_store(&g_stop, true);
    for (unsigned i = 0; i < DEVICE_THREADS; i++) {
        pthread_join(devices[i], NULL);
    }
    pthread_join(transmit, NULL);

    uplink_stats_t st;
    uplink_get_stats(&st);
    printf("gateway: soak finished - %u connects, %u frames sent, %u dropped at disconnect\n",
           atomic_load(&g_connects), (unsigned)st.sent, (unsigned)st.dropped);
    return 0;
}
