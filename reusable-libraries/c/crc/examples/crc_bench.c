/* Host throughput of CRC-32: bit-at-a-time vs 16-entry vs 256-entry table. Hosted (clock()).
 * Build optimised before believing the numbers: cmake -DCMAKE_BUILD_TYPE=Release. */
#include <stdio.h>
#include <time.h>

#include "eos/crc.h"

#define BUF_BYTES 65536u
#define ROUNDS 200u

static uint8_t buf[BUF_BYTES];

static int bench(const char *label, const eos_crc_preset_t *preset, int bitwise)
{
    eos_crc_t c;
    uint32_t crc = 0;
    const eos_status_t st = bitwise ? eos_crc_init(&c, &preset->params)
                                    : eos_crc_init_table(&c, preset);
    if (st != EOS_OK) {
        return 1;
    }
    const clock_t start = clock();
    for (unsigned i = 0; i < ROUNDS; i++) {
        if (eos_crc_update(&c, buf, sizeof buf) != EOS_OK) {
            return 1;
        }
    }
    const double s = (double)(clock() - start) / CLOCKS_PER_SEC;
    if (eos_crc_final(&c, &crc) != EOS_OK) {
        return 1;
    }
    const double mib = (double)BUF_BYTES * ROUNDS / (1024.0 * 1024.0);
    /* Printing the CRC also stops the compiler from discarding the work. */
    printf("%-22s %8.1f MiB/s  (crc 0x%08X)\n", label, (s > 0.0) ? mib / s : 0.0, (unsigned)crc);
    return 0;
}

int main(void)
{
    for (size_t i = 0; i < sizeof buf; i++) {
        buf[i] = (uint8_t)(i * 31u + 7u);
    }
    return bench("bitwise (no table)", &eos_crc_32_iso_hdlc, 1) |
           bench("nibble table (64 B)", &eos_crc_32_iso_hdlc_nibble, 0) |
           bench("byte table (1 KiB)", &eos_crc_32_iso_hdlc, 0);
}
