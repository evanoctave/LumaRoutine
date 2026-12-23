/* Protect a small message with a CRC-16, then show that a single flipped bit is caught. */
#include <stdio.h>
#include <string.h>

#include "eos/crc.h"

int main(void)
{
    uint8_t frame[16] = "temp=21.5C"; /* payload, then 2 bytes of CRC */
    const size_t n = strlen((const char *)frame);
    uint32_t crc = 0;

    if (eos_crc_compute_table(&eos_crc_16_ccitt_false, frame, n, &crc) != EOS_OK) {
        return 1;
    }
    frame[n] = (uint8_t)(crc >> 8); /* the sender and receiver must agree on this order */
    frame[n + 1u] = (uint8_t)crc;
    printf("sent CRC 0x%04X\n", (unsigned)crc);

    frame[3] ^= 0x04u; /* line noise */

    uint32_t again = 0;
    if (eos_crc_compute_table(&eos_crc_16_ccitt_false, frame, n, &again) != EOS_OK) {
        return 1;
    }
    const uint32_t received = ((uint32_t)frame[n] << 8) | frame[n + 1u];
    printf("received 0x%04X, computed 0x%04X: %s\n", (unsigned)received, (unsigned)again,
           (again == received) ? "accepted" : "rejected");
    return (again == received) ? 1 : 0;
}
