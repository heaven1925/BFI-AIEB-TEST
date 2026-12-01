/*
 * Abstract SPI interface.
 *
 *   io_spi_bus_t : SPI bus (clock, MOSI, MISO). Mode and speed are set by the port layer when
 *                  the bus is initialised.
 *   io_spi_dev_t : bus + the device's chip select pin (active low). A bus may carry several
 *                  devices, each with its own CS.
 */
#ifndef IO_SPI_H
#define IO_SPI_H

#include <stddef.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_status.h"

typedef struct io_spi_bus_ops {
    /* Full-duplex transfer: len bytes are sent while len bytes are received.
     * tx == NULL sends 0x00; rx == NULL discards the received data. */
    io_status_t (*transfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len);
    /* Optional (may be NULL) bus lock. If the bus is also used from an interrupt (for example
     * reading the HI-3593 FIFO in the RxINT interrupt) it keeps one transaction (CS asserted ->
     * deasserted) from being interleaved with another. lock() returns a key that unlock()
     * restores, so the lock may be nested. */
    uint32_t (*lock)(void *ctx);
    void (*unlock)(void *ctx, uint32_t key);
} io_spi_bus_ops_t;

typedef struct io_spi_bus {
    const io_spi_bus_ops_t *ops;
    void *ctx;
} io_spi_bus_t;

typedef struct io_spi_dev {
    const io_spi_bus_t *bus;
    io_pin_t cs_n;
} io_spi_dev_t;

static inline io_status_t io_spi_transfer(const io_spi_bus_t *bus, const uint8_t *tx,
                                          uint8_t *rx, size_t len)
{
    return bus->ops->transfer(bus->ctx, tx, rx, len);
}

/* Single transaction: assert CS -> send wr[0..wr_len) -> read rd[0..rd_len) -> deassert CS.
 * For command + data devices (HI-3593: op-code followed by data). */
io_status_t io_spi_dev_write_read(const io_spi_dev_t *dev,
                                  const uint8_t *wr, size_t wr_len,
                                  uint8_t *rd, size_t rd_len);

#endif /* IO_SPI_H */
