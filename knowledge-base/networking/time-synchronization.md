---
id: kb-time-synchronization
title: "Time synchronization"
type: note
domain: networking
tags: [networking, time, ntp, distributed-systems]
difficulty: 3
status: draft
prerequisites: [kb-udp]
next: [kb-clock-skew-and-logical-clocks]
verified: false
updated: 2026-12-23
aliases: [NTP, PTP, clock synchronization]
sources: [tb-6-17-distributed-systems-fundamentals]
---

# Time synchronization

Time synchronization corrects a computer's clock against a reference by exchanging timestamped messages over a network. The Network Time Protocol (NTP, RFC 5905, [[udp|UDP]] port 123) is the usual choice for hosts and devices; the Precision Time Protocol (PTP, IEEE 1588) reaches much finer accuracy on a LAN with hardware timestamping.

## The four-timestamp estimate

```text
client  t1 ----------\                     /---------- t4
                      \                   /
server                 t2 ------------- t3
```

$$\theta = \frac{(t_2 - t_1) + (t_3 - t_4)}{2} \qquad \delta = (t_4 - t_1) - (t_3 - t_2)$$

$\theta$ is the amount to add to the client clock and $\delta$ the round-trip network delay. The formula assumes both directions take equal time. Asymmetry appears directly as error, at most $\delta/2$.

```c
#include <assert.h>
#include <stdint.h>

/* all timestamps in microseconds; t1,t4 client clock, t2,t3 server clock */
static int64_t ntp_offset(int64_t t1, int64_t t2, int64_t t3, int64_t t4)
{
    return ((t2 - t1) + (t3 - t4)) / 2;
}

int main(void)
{
    /* client is 5000 us behind, 200 us each way, 100 us in the server */
    assert(ntp_offset(1000, 6200, 6300, 1500) == 5000);
    return 0;
}
```

## Step versus slew

A **step** jumps the clock; a **slew** speeds it up or slows it slightly until it agrees, keeping it monotonic. Measure timeouts and intervals with a monotonic clock (`CLOCK_MONOTONIC` on POSIX, a hardware timer in firmware), never wall-clock time.

```sh
timedatectl          # systemd: is the clock synchronized?
chronyc tracking     # if chrony is the client
```

## Pitfalls

- A microcontroller with no battery-backed real-time clock has no valid date at boot, which breaks [[tls-basics|certificate]] validation. Wait for the first sync (ESP-IDF provides SNTP, the simple NTP client).
- NTP timestamps count from 1900, Unix time from 1970: the difference is 2 208 988 800 s. The 32-bit NTP seconds field wraps in 2036.
- Storing local time. Store UTC and convert only for display.
- A signed 32-bit Unix time overflows in January 2038 ([[integer-overflow-in-c]]).
- Assuming synchronized means identical. Some error always remains, so do not order events across machines by timestamps alone ([[clock-skew-and-logical-clocks]]).
- Plain NTP is unauthenticated; Network Time Security exists when that matters.

## Related

[[clock-skew-and-logical-clocks]] · [[udp]] · [[tls-basics]] · [[crystal-oscillators]] · [[timers-and-counters]] · [[snippet-millis-timeout-wraparound]] · [[moc-networking]]
