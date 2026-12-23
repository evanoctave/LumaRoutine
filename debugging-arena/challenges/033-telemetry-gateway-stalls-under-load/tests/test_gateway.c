/* Tests for the telemetry gateway. Do not edit: `make test` must pass with this file
 * unchanged.
 *
 * Threads are steered with the two things the application itself supplies to the modules,
 * the millisecond clock and the transport, so that one particular overlap of "a frame is
 * being transmitted" and "a device disconnects" happens on every run.
 */
#include "session.h"
#include "uplink.h"
#include "harness.h"

#include <stdatomic.h>
#include <stdlib.h>

static atomic_uint g_now;
static atomic_uint g_sent_by_sid[SESSION_MAX];
static atomic_int  g_in_transport;
static atomic_int  g_overlaps;
static int         g_fail_next;

static gate_t g_on_wire          = GATE_INITIALIZER;  /* a frame is inside the transport */
static gate_t g_closer_read_time = GATE_INITIALIZER;  /* the closing thread is under way */
static gate_t g_close_done       = GATE_INITIALIZER;
static gate_t g_pump_done        = GATE_INITIALIZER;
static int    g_choreograph;

static _Thread_local int tl_is_closer;

static uint32_t test_clock(void)
{
    if (tl_is_closer) {
        gate_open(&g_closer_read_time);
    }
    return atomic_fetch_add(&g_now, 1u);
}

static int test_send(void *ctx, const uplink_frame_t *frame)
{
    (void)ctx;
    if (atomic_fetch_add(&g_in_transport, 1) != 0) {
        atomic_fetch_add(&g_overlaps, 1);
    }
    if (g_choreograph) {
        g_choreograph = 0;
        gate_open(&g_on_wire);
        /* A slow link: give the other thread time to disconnect its device. Every wait
         * here has a time limit, so the transport itself can never hang. */
        (void)gate_wait(&g_closer_read_time, 1000);
        (void)gate_wait(&g_close_done, 300);
    } else {
        h_sleep_ms(1);
    }
    int rc = 0;
    if (g_fail_next) {
        g_fail_next = 0;
        rc = -1;
    } else {
        atomic_fetch_add(&g_sent_by_sid[frame->sid], 1u);
    }
    atomic_fetch_sub(&g_in_transport, 1);
    return rc;
}

static void reset(void)
{
    session_init(test_clock);
    uplink_init(test_send, NULL);
    for (int i = 0; i < SESSION_MAX; i++) {
        atomic_store(&g_sent_by_sid[i], 0u);
    }
}

static void enqueue_n(int sid, uint32_t n)
{
    static const uint8_t payload[4] = { 1, 2, 3, 4 };
    for (uint32_t seq = 1; seq <= n; seq++) {
        CHECK(uplink_enqueue(sid, seq, payload, sizeof payload) == UPLINK_OK);
    }
}

static void test_queue_and_sessions(void)
{
    session_info_t ia, ib;
    uplink_stats_t st;

    h_begin("frames are delivered in order and counted per session");
    reset();
    const int a = session_open(10);
    const int b = session_open(11);
    CHECK(a >= 0 && b >= 0 && a != b);
    enqueue_n(a, 3);
    enqueue_n(b, 2);
    g_fail_next = 1;
    CHECK(uplink_pump() == UPLINK_E_SEND);
    uplink_get_stats(&st);
    CHECK(st.pending == 5u && st.sent == 0u && st.send_errors == 1u);
    CHECK(uplink_pump() == 1);
    CHECK(session_close(a) == SESSION_OK);
    CHECK(session_close(a) == SESSION_E_CLOSED);
    while (uplink_pump() == 1) { }
    CHECK(session_get_info(a, &ia) == SESSION_OK && session_get_info(b, &ib) == SESSION_OK);
    CHECK(ia.delivered == 1u && ia.dropped_on_close == 2u);
    CHECK(ib.delivered == 2u && ib.last_delivered_seq == 2u);
    CHECK(atomic_load(&g_sent_by_sid[a]) == 1u);
    CHECK(atomic_load(&g_sent_by_sid[b]) == 2u);
    h_end();
}

static void *pump_once_main(void *arg)
{
    *(int *)arg = uplink_pump();
    gate_open(&g_pump_done);
    return NULL;
}

static void *close_main(void *arg)
{
    tl_is_closer = 1;
    (void)gate_wait(&g_on_wire, -1);
    (void)session_close(*(const int *)arg);
    gate_open(&g_close_done);
    return NULL;
}

static void test_disconnect_during_transmission(void)
{
    pthread_t      pump, closer;
    session_info_t ia, ib;
    uplink_stats_t st;
    int            pumped = 0;

    h_begin("a device disconnects while one of its frames is being transmitted");
    reset();
    int a = session_open(20);
    int b = session_open(21);
    enqueue_n(a, 3);
    enqueue_n(b, 2);
    g_choreograph = 1;
    CHECK(pthread_create(&closer, NULL, close_main, &a) == 0);
    CHECK(pthread_create(&pump, NULL, pump_once_main, &pumped) == 0);

    const int pump_ok = gate_wait(&g_pump_done, 3000);
    const int close_ok = gate_wait(&g_close_done, pump_ok ? 3000 : 100);
    if (!pump_ok || !close_ok) {
        printf("  FAIL: after 3 s, uplink_pump() has %s and session_close() has %s.\n",
               pump_ok ? "returned" : "not returned", close_ok ? "returned" : "not returned");
        printf("\nFAILED: the gateway stops when a disconnect overlaps a transmission\n");
        fflush(stdout);
        _exit(1);
    }
    pthread_join(pump, NULL);
    pthread_join(closer, NULL);

    CHECK(pumped == 1);
    CHECK(session_get_info(a, &ia) == SESSION_OK);
    CHECK(!ia.open);
    CHECK(ia.delivered == 1u);               /* the frame already on the wire counts */
    while (uplink_pump() == 1) { }
    CHECK(atomic_load(&g_sent_by_sid[a]) == 1u);   /* nothing else of it was sent */
    CHECK(session_get_info(b, &ib) == SESSION_OK && ib.delivered == 2u);
    uplink_get_stats(&st);
    CHECK(st.pending == 0u && st.sent == 3u && st.dropped == 2u);
    h_end();
}

static atomic_bool g_stop_pumps;

static void *pumper_main(void *arg)
{
    (void)arg;
    while (!atomic_load(&g_stop_pumps)) {
        if (uplink_pump() == 0) {
            h_sleep_ms(1);
        }
    }
    return NULL;
}

static void test_two_transmit_threads(void)
{
    pthread_t      p[2];
    session_info_t info;
    uplink_stats_t st;

    h_begin("two transmit threads never use the transport together");
    reset();
    atomic_store(&g_overlaps, 0);
    const int a = session_open(30);
    enqueue_n(a, 40);
    for (int i = 0; i < 2; i++) {
        CHECK(pthread_create(&p[i], NULL, pumper_main, NULL) == 0);
    }
    for (int i = 0; i < 2000; i++) {
        uplink_get_stats(&st);
        if (st.sent >= 40u) {
            break;
        }
        h_sleep_ms(2);
    }
    atomic_store(&g_stop_pumps, true);
    for (int i = 0; i < 2; i++) {
        pthread_join(p[i], NULL);
    }
    uplink_get_stats(&st);
    CHECK(atomic_load(&g_overlaps) == 0);
    CHECK(st.sent == 40u && st.pending == 0u);
    CHECK(atomic_load(&g_sent_by_sid[a]) == 40u);
    CHECK(session_get_info(a, &info) == SESSION_OK && info.delivered == 40u);
    h_end();
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    h_watchdog(8);
    test_queue_and_sessions();
    test_disconnect_during_transmission();
    test_two_transmit_threads();
    return h_finish();
}
