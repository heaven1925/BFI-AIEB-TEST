#include "mock_serial.h"
#include <string.h>

static size_t ms_write(void *ctx, const uint8_t *buf, size_t len)
{
    mock_serial_t *m = (mock_serial_t *)ctx;
    size_t space = (m->tx_capacity > m->tx_len) ? m->tx_capacity - m->tx_len : 0u;
    size_t n = (len < space) ? len : space;

    m->write_calls++;
    if (m->tx_per_call != 0u && n > m->tx_per_call) {
        n = m->tx_per_call;
    }
    memcpy(&m->tx[m->tx_len], buf, n);
    m->tx_len += n;
    return n;
}

static size_t ms_read(void *ctx, uint8_t *buf, size_t len)
{
    mock_serial_t *m = (mock_serial_t *)ctx;
    size_t avail = m->rx_len - m->rx_pos;
    size_t n = (len < avail) ? len : avail;

    m->read_calls++;
    memcpy(buf, &m->rx[m->rx_pos], n);
    m->rx_pos += n;
    return n;
}

static uint32_t ms_take_errors(void *ctx)
{
    mock_serial_t *m = (mock_serial_t *)ctx;
    uint32_t e = m->errors;

    m->take_error_calls++;
    m->errors = 0u;
    return e;
}

const io_serial_ops_t mock_serial_ops = { ms_write, ms_read, ms_take_errors };

void mock_serial_init(mock_serial_t *m, io_serial_t *port)
{
    memset(m, 0, sizeof(*m));
    m->tx_capacity = MOCK_SERIAL_BUF;
    port->ops = &mock_serial_ops;
    port->ctx = m;
}

void mock_serial_inject_rx(mock_serial_t *m, const uint8_t *data, size_t len)
{
    size_t space = MOCK_SERIAL_BUF - m->rx_len;
    size_t n = (len < space) ? len : space;

    memcpy(&m->rx[m->rx_len], data, n);
    m->rx_len += n;
}

void mock_serial_drain_tx(mock_serial_t *m)
{
    m->tx_len = 0u;
}
