/**
 * @file bounce_wave.h
 * @brief One synthetic, deterministic button waveform shared by the demo and the tests.
 *
 * It is a MODEL of a bouncing contact, sampled once per millisecond: '1' = contact closed.
 * The durations are plausible for a small tactile switch but were chosen by hand, not measured.
 *
 *   t = 0..9     idle, open
 *   t = 10..11   a 2 ms noise spike (nobody touched the button)
 *   t = 12..29   idle
 *   t = 30..37   press: contact bounces for 8 ms
 *   t = 38..79   held closed, except a 1 ms dropout at t = 60
 *   t = 80..86   release: contact bounces for 7 ms
 *   t = 87..119  idle, open
 *
 * A human would say: the button was pressed exactly once.
 */
#ifndef ENGOS_BOUNCE_WAVE_H
#define ENGOS_BOUNCE_WAVE_H

#define BOUNCE_WAVE \
    "0000000000" "11" "000000000000000000" \
    "10110101"   "1111111111111111111111" "0" "1111111111111111111" \
    "0100100"    "000000000000000000000000000000000"

#define BOUNCE_WAVE_LEN ((int)(sizeof(BOUNCE_WAVE) - 1u))

#endif /* ENGOS_BOUNCE_WAVE_H */
