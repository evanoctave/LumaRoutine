/* TLV stream: type (1), length (1), value (length bytes). */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

struct tlv {
    uint8_t type;
    uint8_t len;
    const uint8_t *value; /* points into the caller's buffer */
};

enum tlv_status { TLV_ITEM, TLV_DONE, TLV_MALFORMED };

static enum tlv_status tlv_next(const uint8_t *buf, size_t size, size_t *pos, struct tlv *out)
{
    if (*pos == size) {
        return TLV_DONE;
    }
    if (*pos > size || size - *pos < 2) {
        return TLV_MALFORMED;
    }
    uint8_t len = buf[*pos + 1];
    if (size - *pos - 2 < len) {
        return TLV_MALFORMED;
    }
    *out = (struct tlv){.type = buf[*pos], .len = len, .value = buf + *pos + 2};
    *pos += 2u + len;
    return TLV_ITEM;
}

int main(void)
{
    const uint8_t buf[] = {1, 2, 0xAA, 0xBB, 2, 0, 3, 1, 0xCC};
    size_t pos = 0, items = 0;
    struct tlv t;
    enum tlv_status st;
    while ((st = tlv_next(buf, sizeof buf, &pos, &t)) == TLV_ITEM) {
        items++;
    }
    assert(st == TLV_DONE && items == 3 && t.type == 3 && t.value[0] == 0xCC);

    pos = 0;
    assert(tlv_next(buf, 3, &pos, &t) == TLV_MALFORMED && pos == 0); /* value cut */
    assert(tlv_next(buf, 1, &pos, &t) == TLV_MALFORMED);             /* header cut */
    assert(tlv_next(buf, 0, &pos, &t) == TLV_DONE);
    printf("ex08 ok\n");
    return 0;
}
