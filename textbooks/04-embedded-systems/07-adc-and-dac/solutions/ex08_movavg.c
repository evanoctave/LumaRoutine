/* Exercise 8: constant-time moving average with a running sum. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define MA_MAX 64u

typedef struct {
    int16_t ring[MA_MAX];
    int32_t sum;      /* |sum| <= 64 * 32768: fits easily */
    uint32_t window;  /* 1 .. MA_MAX */
    uint32_t filled;
    uint32_t next;
} movavg;

static int movavg_init(movavg *m, uint32_t window)
{
    if (window == 0u || window > MA_MAX) {
        return -1;
    }
    *m = (movavg){.window = window};
    return 0;
}

static int16_t movavg_step(movavg *m, int16_t x)
{
    if (m->filled == m->window) {
        m->sum -= m->ring[m->next]; /* oldest sample leaves */
    } else {
        m->filled++;
    }
    m->ring[m->next] = x;
    m->sum += x;
    m->next = (m->next + 1u) % m->window;

    int32_t n = (int32_t)m->filled;
    int32_t half = m->sum >= 0 ? n / 2 : -(n / 2);
    return (int16_t)((m->sum + half) / n);
}

int main(void)
{
    movavg m;
    assert(movavg_init(&m, 0) != 0);
    assert(movavg_init(&m, MA_MAX + 1u) != 0);
    assert(movavg_init(&m, 4) == 0);
    assert(movavg_step(&m, 10) == 10);
    assert(movavg_step(&m, 20) == 15);
    assert(movavg_step(&m, 30) == 20);
    assert(movavg_step(&m, 40) == 25);
    assert(movavg_step(&m, 50) == 35); /* 10 has left the window */
    assert(movavg_init(&m, 2) == 0);
    assert(movavg_step(&m, -1) == -1);
    assert(movavg_step(&m, -2) == -2); /* -1.5 rounds away from zero */
    assert(movavg_init(&m, MA_MAX) == 0);
    for (int i = 0; i < 1000; i++) {
        assert(movavg_step(&m, INT16_MIN) == INT16_MIN);
    }
    puts("ex08: all assertions passed");
    return 0;
}
