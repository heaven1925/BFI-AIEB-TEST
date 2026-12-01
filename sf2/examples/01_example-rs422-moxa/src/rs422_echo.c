#include "rs422_echo.h"

void rs422_echo_init(rs422_echo_t *e, const io_serial_t *port, bool enabled)
{
    e->port = port;
    e->enabled = enabled;
    e->bytes = 0u;
    e->dropped = 0u;
}

void rs422_echo_feed(rs422_echo_t *e, const uint8_t *data, uint32_t len)
{
    if (!e->enabled || len == 0u) {
        return;
    }
    uint32_t n = (uint32_t)io_serial_write(e->port, data, len);
    e->bytes += n;
    e->dropped += len - n;
}
