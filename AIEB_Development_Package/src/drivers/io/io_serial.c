#include "io/io_serial.h"
#include "io/io_time.h"

/* @requirement AIEB-LLR-0061 */
io_status_t io_serial_write_all(const io_serial_t *s, const uint8_t *buf, size_t len,
                                uint32_t timeout_ms)
{
    uint32_t t0 = io_time_ms();
    size_t done = 0u;

    while (done < len) {
        done += io_serial_write(s, &buf[done], len - done);
        if (done < len && (uint32_t)(io_time_ms() - t0) > timeout_ms) {
            return IO_ERR_TIMEOUT;
        }
    }
    return IO_OK;
}

/* @requirement AIEB-LLR-0062 */
void io_serial_flush_rx(const io_serial_t *s)
{
    uint8_t tmp[16];

    while (io_serial_read(s, tmp, sizeof(tmp)) > 0u) {
    }
    (void)io_serial_take_errors(s);
}
