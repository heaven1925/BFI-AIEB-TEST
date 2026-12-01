#include "rs422_monitor.h"

void rs422_monitor_init(rs422_monitor_t *m, const io_serial_t *port, const char *name,
                        uint32_t idle_ms, rs422_line_cb_t on_line, rs422_error_cb_t on_error)
{
    m->port = port;
    m->name = name;
    m->idle_ms = idle_ms;
    m->on_line = on_line;
    m->on_error = on_error;
    m->on_bytes = 0;
    m->user = 0;
    m->len = 0u;
    m->last_rx_ms = 0u;
    m->bytes = 0u;
    m->lines = 0u;
    m->err_parity = 0u;
    m->err_framing = 0u;
    m->err_overrun = 0u;
    io_serial_flush_rx(port);   /* discard leftovers from before start-up */
}

void rs422_monitor_set_bytes_cb(rs422_monitor_t *m, rs422_bytes_cb_t cb, void *user)
{
    m->on_bytes = cb;
    m->user = user;
}

static void emit(rs422_monitor_t *m)
{
    if (m->len == 0u) {
        return;
    }
    m->lines++;
    if (m->on_line != 0) {
        m->on_line(m, m->line, m->len);
    }
    m->len = 0u;
}

void rs422_monitor_poll(rs422_monitor_t *m, uint32_t now_ms)
{
    uint8_t buf[32];
    size_t n;

    while ((n = io_serial_read(m->port, buf, sizeof(buf))) > 0u) {
        m->bytes += (uint32_t)n;
        m->last_rx_ms = now_ms;
        if (m->on_bytes != 0) {
            m->on_bytes(m, buf, (uint32_t)n);
        }
        for (size_t i = 0; i < n; i++) {
            uint8_t b = buf[i];
            if (b == '\r' || b == '\n') {
                emit(m);
                continue;
            }
            m->line[m->len++] = b;
            if (m->len == RS422_MONITOR_LINE_MAX) {
                emit(m);
            }
        }
    }

    /* Peer without line terminators: a period of silence also ends the line */
    if (m->len != 0u && (uint32_t)(now_ms - m->last_rx_ms) >= m->idle_ms) {
        emit(m);
    }

    uint32_t e = io_serial_take_errors(m->port);
    if (e != 0u) {
        if ((e & IO_SERIAL_ERR_PARITY) != 0u)  { m->err_parity++; }
        if ((e & IO_SERIAL_ERR_FRAMING) != 0u) { m->err_framing++; }
        if ((e & IO_SERIAL_ERR_OVERRUN) != 0u) { m->err_overrun++; }
        if (m->on_error != 0) {
            m->on_error(m, e);
        }
    }
}
