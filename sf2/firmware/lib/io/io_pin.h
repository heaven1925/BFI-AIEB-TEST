/*
 * Soyut dijital pin (GPIO) arayuzu.
 *
 * Bir pin = { islem tablosu, platforma ozgu baglam, pin numarasi }. Ust katmanlar (ornegin
 * HI-3593 surucusu) yalnizca bu arayuzu bilir; hangi MCU'da, hangi GPIO biriminde oldugunu
 * port katmani (port/<platform>/) belirler.
 */
#ifndef IO_PIN_H
#define IO_PIN_H

#include <stdbool.h>
#include <stdint.h>

typedef struct io_pin_ops {
    void (*write)(void *ctx, uint32_t id, bool level);
    bool (*read)(void *ctx, uint32_t id);
} io_pin_ops_t;

typedef struct io_pin {
    const io_pin_ops_t *ops;
    void *ctx;        /* platforma ozgu (NULL olabilir) */
    uint32_t id;      /* platforma ozgu pin numarasi */
} io_pin_t;

static inline void io_pin_write(const io_pin_t *pin, bool level)
{
    pin->ops->write(pin->ctx, pin->id, level);
}

static inline bool io_pin_read(const io_pin_t *pin)
{
    return pin->ops->read(pin->ctx, pin->id);
}

#endif /* IO_PIN_H */
