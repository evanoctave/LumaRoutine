/* work.h - four small operations, each of which makes the compiler call a library routine. */
#ifndef WORK_H
#define WORK_H

#include <stdint.h>

struct sample {
    uint32_t id;
    uint8_t  payload[252];                  /* 256 bytes in total */
};

extern struct sample g_last;

void     record(const struct sample *s);                 /* -> memcpy            */
void     make_blank(struct sample *out, uint32_t id);    /* -> memset            */
uint32_t average_ns(uint64_t total_ns, uint32_t count);  /* -> __aeabi_uldivmod  */
float    scale(float x);                                 /* -> __aeabi_fmul or VMUL.F32 */

#endif /* WORK_H */
