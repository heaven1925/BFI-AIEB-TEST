/*
 * Soyut seri port (UART) arayuzu.
 *
 * write/read BLOKLAMAZ: donanimin o an kabul ettigi / elindeki kadarini aktarir ve sayisini
 * dondurur. Boylece tek bir dongude birden cok port ayni anda surulebilir (ornegin RS-422
 * capraz testi: bir kanal gonderirken digeri okunur). Bloklayan yardimcilar asagidadir.
 */
#ifndef IO_SERIAL_H
#define IO_SERIAL_H

#include <stddef.h>
#include <stdint.h>
#include "io/io_status.h"

/* take_errors() bit maskesi */
#define IO_SERIAL_ERR_PARITY   0x01u
#define IO_SERIAL_ERR_OVERRUN  0x02u
#define IO_SERIAL_ERR_FRAMING  0x04u
#define IO_SERIAL_ERR_OTHER    0x80u

typedef struct io_serial_ops {
    size_t (*write)(void *ctx, const uint8_t *buf, size_t len);
    size_t (*read)(void *ctx, uint8_t *buf, size_t len);
    /* Son cagridan beri biriken alici hatalarini dondurur ve temizler. */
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

/* Tumunu gonderene kadar bekler (en fazla timeout_ms). */
io_status_t io_serial_write_all(const io_serial_t *s, const uint8_t *buf, size_t len,
                                uint32_t timeout_ms);

/* Alicida bekleyen her seyi atar, hata bayraklarini temizler. */
void io_serial_flush_rx(const io_serial_t *s);

#endif /* IO_SERIAL_H */
