/* Encode a sensor report as versioned TLV records, then decode it and skip unknown types. */
#include <inttypes.h>
#include <stdio.h>

#include "eos/serialize.h"

enum { REC_TIME_MS = 1, REC_TEMP_CENTI_C = 2, REC_NAME = 3, REC_FROM_THE_FUTURE = 200 };

int main(void)
{
    uint8_t buf[64];
    uint8_t field[4];
    eos_serialize_writer_t w;
    eos_serialize_writer_init(&w, buf, sizeof buf);

    eos_serialize_put_u8(&w, 1u); /* format version */
    eos_serialize_store_be32(field, 123456u);
    eos_serialize_tlv_put(&w, REC_TIME_MS, field, 4u);
    eos_serialize_store_be16(field, (uint16_t)(int16_t)-525); /* -5.25 C */
    eos_serialize_tlv_put(&w, REC_TEMP_CENTI_C, field, 2u);
    eos_serialize_tlv_put(&w, REC_FROM_THE_FUTURE, "??", 2u);
    eos_serialize_tlv_put(&w, REC_NAME, "roof", 4u);
    if (eos_serialize_writer_status(&w) != EOS_OK) { /* one check covers every call above */
        return 1;
    }
    printf("encoded %zu bytes\n", eos_serialize_writer_length(&w));

    eos_serialize_reader_t r;
    uint8_t version = 0;
    eos_serialize_reader_init(&r, buf, eos_serialize_writer_length(&w));
    if ((eos_serialize_get_u8(&r, &version) != EOS_OK) || (version != 1u)) {
        return 1;
    }

    eos_serialize_tlv_t t;
    eos_status_t st;
    while ((st = eos_serialize_tlv_next(&r, &t)) == EOS_OK) {
        /* A record's length is input too: check it before loading from the value. */
        if ((t.type == REC_TIME_MS) && (t.length == 4u)) {
            printf("time %" PRIu32 " ms\n", eos_serialize_load_be32(t.value));
        } else if ((t.type == REC_TEMP_CENTI_C) && (t.length == 2u)) {
            const int64_t raw = eos_serialize_load_be16(t.value);
            const int centi = (int)((raw < 0x8000) ? raw : raw - 0x10000);
            printf("temperature %d centi-degC\n", centi);
        } else if (t.type == REC_NAME) {
            printf("name %.*s\n", (int)t.length, (const char *)t.value);
        } else {
            printf("skipped type %u (%u bytes)\n", (unsigned)t.type, (unsigned)t.length);
        }
    }
    return (st == EOS_ERR_NOT_FOUND) ? 0 : 1;
}
