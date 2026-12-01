/*
 * Abstract digital pin (GPIO) interface.
 *
 * A pin is { operations table, platform-specific context, pin number }. Upper layers (for
 * example the HI-3593 driver) only know this interface; the port layer (port/<platform>/)
 * decides which MCU and which GPIO block the pin belongs to.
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
    void *ctx;        /* platform specific (may be NULL) */
    uint32_t id;      /* platform-specific pin number */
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
