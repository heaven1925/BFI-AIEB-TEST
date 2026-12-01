#include "io/io_spi.h"

/* @requirement AIEB-LLR-0060 */
io_status_t io_spi_dev_write_read(const io_spi_dev_t *dev,
                                  const uint8_t *wr, size_t wr_len,
                                  uint8_t *rd, size_t rd_len)
{
    io_status_t st = IO_OK;

    if (dev == NULL || dev->bus == NULL || (wr_len > 0u && wr == NULL) ||
        (rd_len > 0u && rd == NULL)) {
        return IO_ERR_PARAM;
    }

    const io_spi_bus_ops_t *ops = dev->bus->ops;
    uint32_t key = (ops->lock != NULL) ? ops->lock(dev->bus->ctx) : 0u;

    io_pin_write(&dev->cs_n, false);
    if (wr_len > 0u) {
        st = io_spi_transfer(dev->bus, wr, NULL, wr_len);
    }
    if (st == IO_OK && rd_len > 0u) {
        st = io_spi_transfer(dev->bus, NULL, rd, rd_len);
    }
    io_pin_write(&dev->cs_n, true);
    if (ops->unlock != NULL) {
        ops->unlock(dev->bus->ctx, key);
    }
    return st;
}
