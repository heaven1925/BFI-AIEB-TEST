/*
 * Abstract serial port (UART) interface.
 *
 * write/read are NON-BLOCKING: they transfer as much as the hardware accepts / holds at that
 * moment and return the count. This allows a single loop to drive several ports at once (for
 * example the RS-422 cross test: one channel transmits while the other is read). Blocking
 * helpers are declared below.
 */
#ifndef IO_SERIAL_H
#define IO_SERIAL_H

#include <stddef.h>
#include <stdint.h>
#include "io/io_status.h"

/* take_errors() bit mask */
#define IO_SERIAL_ERR_PARITY   0x01u
#define IO_SERIAL_ERR_OVERRUN  0x02u
#define IO_SERIAL_ERR_FRAMING  0x04u
#define IO_SERIAL_ERR_OTHER    0x80u

typedef struct io_serial_ops {
    size_t (*write)(void *ctx, const uint8_t *buf, size_t len);
    size_t (*read)(void *ctx, uint8_t *buf, size_t len);
    /* Returns and clears the receiver errors accumulated since the previous call. */
    uint32_t (*take_errors)(void *ctx);
} io_serial_ops_t;

typedef struct io_serial {
    const io_serial_ops_t *ops;
    void *ctx;
} io_serial_t;

static inline size_t io_serial_write(const io_serial_t *s, const uint8_t *buf, size_t len)
{
    return s->ops->write(s->ctx, buf, len);
}

static inline size_t io_serial_read(const io_serial_t *s, uint8_t *buf, size_t len)
{
    return s->ops->read(s->ctx, buf, len);
}

static inline uint32_t io_serial_take_errors(const io_serial_t *s)
{
    return s->ops->take_errors(s->ctx);
}

/* Waits until everything has been written (at most timeout_ms). */
io_status_t io_serial_write_all(const io_serial_t *s, const uint8_t *buf, size_t len,
                                uint32_t timeout_ms);

/* Discards everything pending in the receiver and clears the error flags. */
void io_serial_flush_rx(const io_serial_t *s);

#endif /* IO_SERIAL_H */
