/* Field-service report. Format: include/report.h. */
#include "report.h"
#include "board.h"
#include "events.h"
#include "pump.h"

#define REPORT_MAX_BYTES 1024u   /* header + REPORT_EVENTS lines + trailer, with room to spare */

struct text {
    char  *p;
    size_t len, cap;
};

static void add_char(struct text *t, char c)
{
    if (t->len < t->cap) {
        t->p[t->len++] = c;
    }
}

static void add_str(struct text *t, const char *s)
{
    while (*s != '\0') {
        add_char(t, *s++);
    }
}

static void add_u32(struct text *t, uint32_t v)
{
    char digits[10];
    unsigned n = 0;
    do {
        digits[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v != 0u);
    while (n > 0u) {
        add_char(t, digits[--n]);
    }
}

static void add_volume(struct text *t, uint32_t volume_x10)
{
    add_u32(t, volume_x10 / 10u);
    add_char(t, '.');
    add_u32(t, volume_x10 % 10u);
    add_str(t, " ml");
}

static void add_hex16(struct text *t, uint16_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int shift = 12; shift >= 0; shift -= 4) {
        add_char(t, hex[(v >> (unsigned)shift) & 0xFu]);
    }
}

static uint16_t crc16(uint16_t crc, const char *data, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)((uint16_t)(uint8_t)data[i] << 8);
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static const char *kind_name(uint16_t kind)
{
    switch (kind) {
    case EVENT_BOOT:    return "boot";
    case EVENT_DOSE:    return "dose";
    case EVENT_REFUSED: return "refused";
    default:            return "?";
    }
}

static void add_header(struct text *t, uint32_t time_s)
{
    const pump_status_t *s = pump_status();
    add_str(t, "=== DOSER SERVICE REPORT ===\n");
    add_str(t, "uptime:      ");
    add_u32(t, time_s);
    add_str(t, " s\ncalibration: ");
    add_u32(t, s->steps_per_ml);
    add_str(t, " steps/ml\ndelivered:   ");
    add_volume(t, s->total_x10);
    add_str(t, " in ");
    add_u32(t, s->doses);
    add_str(t, " doses\npeak press.: ");
    add_u32(t, (uint32_t)s->peak_pressure);
    add_str(t, " kPa\nmean press.: ");
    add_u32(t, pump_mean_pressure());
    add_str(t, " kPa\nevents held: ");
    add_u32(t, (uint32_t)events_count());
    add_str(t, "\n--- newest first ---\n");
}

static void add_event(struct text *t, const event_t *e)
{
    add_char(t, '#');
    add_u32(t, e->sequence);
    add_str(t, " t=");
    add_u32(t, e->time_s);
    add_char(t, ' ');
    add_str(t, kind_name(e->kind));
    add_char(t, ' ');
    add_volume(t, e->volume_x10);
    add_str(t, " steps=");
    add_u32(t, e->steps);
    add_str(t, " tag=");
    for (unsigned i = 0; i < sizeof e->tag && e->tag[i] != '\0'; i++) {
        add_char(t, e->tag[i]);
    }
    add_char(t, '\n');
}

void report_send(uint32_t time_s)
{
    char text[REPORT_MAX_BYTES];
    struct text t = { text, 0, sizeof text };

    add_header(&t, time_s);
    for (size_t age = 0; age < REPORT_EVENTS; age++) {
        const event_t *e = events_recent(age);
        if (e == 0) {
            break;
        }
        add_event(&t, e);
    }

    uint16_t crc = crc16(0xFFFFu, t.p, t.len);
    add_str(&t, "crc ");
    add_hex16(&t, crc);
    add_char(&t, '\n');

    board_write(t.p, t.len);
}
