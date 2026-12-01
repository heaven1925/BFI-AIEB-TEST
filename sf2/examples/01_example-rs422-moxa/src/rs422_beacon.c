#include "rs422_beacon.h"

/* ---- small text helpers (no printf, no heap) */
static uint32_t put_str(uint8_t *buf, uint32_t pos, const char *s)
{
    while (*s != '\0' && pos < RS422_BEACON_LINE_MAX) {
        buf[pos++] = (uint8_t)*s++;
    }
    return pos;
}

/* width > 0 pads with leading zeros */
static uint32_t put_u32(uint8_t *buf, uint32_t pos, uint32_t v, uint32_t width)
{
    char tmp[10];
    uint32_t n = 0u;

    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u && n < sizeof(tmp));
    while (n < width && n < sizeof(tmp)) {
        tmp[n++] = '0';
    }
    while (n > 0u && pos < RS422_BEACON_LINE_MAX) {
        buf[pos++] = (uint8_t)tmp[--n];
    }
    return pos;
}

static void build_line(rs422_beacon_t *b, uint32_t now_ms)
{
    uint32_t p = 0u;

    p = put_str(b->line, p, b->name);
    p = put_str(b->line, p, " TX #");
    p = put_u32(b->line, p, b->seq, 5u);
    p = put_str(b->line, p, " t=");
    p = put_u32(b->line, p, now_ms, 0u);
    p = put_str(b->line, p, " ms\r\n");
    b->len = p;
    b->pos = 0u;
}

void rs422_beacon_init(rs422_beacon_t *b, const io_serial_t *port, const char *name,
                       uint32_t period_ms, uint32_t now_ms, uint32_t phase_ms)
{
    b->port = port;
    b->name = name;
    b->period_ms = (period_ms != 0u) ? period_ms : 1u;
    b->next_ms = now_ms + phase_ms;
    b->enabled = true;
    b->len = 0u;
    b->pos = 0u;
    b->seq = 0u;
    b->lines_sent = 0u;
    b->bytes_sent = 0u;
    b->skipped = 0u;
}

void rs422_beacon_enable(rs422_beacon_t *b, bool on, uint32_t now_ms)
{
    b->enabled = on;
    if (on) {
        b->next_ms = now_ms;
    }
}

void rs422_beacon_poll(rs422_beacon_t *b, uint32_t now_ms)
{
    /* Send the rest of the pending line */
    if (b->pos < b->len) {
        uint32_t n = (uint32_t)io_serial_write(b->port, &b->line[b->pos], b->len - b->pos);
        b->pos += n;
        b->bytes_sent += n;
        if (b->pos == b->len) {
            b->lines_sent++;
        }
    }

    if (!b->enabled || (int32_t)(now_ms - b->next_ms) < 0) {
        return;
    }
    b->next_ms += b->period_ms;
    if ((int32_t)(now_ms - b->next_ms) >= 0) {
        b->next_ms = now_ms + b->period_ms;   /* catch up if far behind */
    }
    if (b->pos < b->len) {
        b->skipped++;                         /* previous line still being sent */
        return;
    }
    b->seq++;
    build_line(b, now_ms);
}
