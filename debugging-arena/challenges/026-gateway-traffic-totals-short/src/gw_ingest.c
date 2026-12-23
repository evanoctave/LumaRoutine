#include "gw_ingest.h"

#include <stdbool.h>

#include "gw_stats.h"

gw_status_t gw_ingest(const uint8_t *buf, size_t n, gw_frame_t *out)
{
    gw_frame_t local;
    gw_frame_t *frame = (out != NULL) ? out : &local;

    gw_status_t st = gw_frame_decode(buf, n, frame);
    switch (st) {
    case GW_OK:
        gw_stats_on_frame(frame->link, frame->len, true);
        break;
    case GW_ERR_CRC:
        gw_stats_on_frame(frame->link, frame->len, false);
        break;
    case GW_ERR_FORMAT:
    default:
        gw_stats_on_format_error();
        break;
    }
    return st;
}
