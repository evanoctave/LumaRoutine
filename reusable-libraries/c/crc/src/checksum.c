/* Simple checksums. See include/eos/checksum.h. */
#include "eos/checksum.h"

static int bad_args(const void *data, size_t len, const void *out)
{
    return (out == NULL) || ((data == NULL) && (len != 0u));
}

eos_status_t eos_crc_sum8(const void *data, size_t len, uint8_t *out)
{
    if (bad_args(data, len, out)) {
        return EOS_ERR_ARG;
    }
    const uint8_t *p = data;
    uint8_t sum = 0u;
    for (size_t i = 0u; i < len; i++) {
        sum = (uint8_t)(sum + p[i]);
    }
    *out = sum;
    return EOS_OK;
}

eos_status_t eos_crc_xor8(const void *data, size_t len, uint8_t *out)
{
    if (bad_args(data, len, out)) {
        return EOS_ERR_ARG;
    }
    const uint8_t *p = data;
    uint8_t acc = 0u;
    for (size_t i = 0u; i < len; i++) {
        acc = (uint8_t)(acc ^ p[i]);
    }
    *out = acc;
    return EOS_OK;
}

eos_status_t eos_crc_fletcher16(const void *data, size_t len, uint16_t *out)
{
    if (bad_args(data, len, out)) {
        return EOS_ERR_ARG;
    }
    const uint8_t *p = data;
    uint32_t a = 0u;
    uint32_t b = 0u;
    for (size_t i = 0u; i < len; i++) {
        /* Both sums stay below 255, so one conditional subtraction replaces a division
         * (division is slow or emulated on small cores). */
        a += p[i];
        if (a >= 255u) {
            a -= 255u;
        }
        b += a;
        if (b >= 255u) {
            b -= 255u;
        }
    }
    *out = (uint16_t)((b << 8) | a);
    return EOS_OK;
}

eos_status_t eos_crc_internet(const void *data, size_t len, uint16_t *out)
{
    if (bad_args(data, len, out)) {
        return EOS_ERR_ARG;
    }
    const uint8_t *p = data;
    uint32_t sum = 0u;
    for (size_t i = 0u; i < len; i += 2u) {
        const uint32_t hi = p[i];
        const uint32_t lo = ((len - i) > 1u) ? p[i + 1u] : 0u;
        sum += (hi << 8) | lo;
        sum = (sum & 0xFFFFu) + (sum >> 16); /* end-around carry, every time: cannot overflow */
        if ((len - i) <= 2u) {
            break; /* i += 2 could wrap when len is SIZE_MAX */
        }
    }
    *out = (uint16_t)~sum;
    return EOS_OK;
}
