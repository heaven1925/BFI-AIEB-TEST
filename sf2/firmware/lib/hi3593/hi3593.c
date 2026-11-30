#include "hi3593/hi3593.h"
#include "io/io_time.h"

/* MR darbesi: veri sayfasi en az birkac yuz ns ister; kablolu baglantida rahat bir pay. */
#define HI3593_MR_PULSE_MS   2u
#define HI3593_MR_RECOVER_MS 2u

io_status_t hi3593_command(const hi3593_t *dev, uint8_t op)
{
    return io_spi_dev_write_read(&dev->spi, &op, 1u, NULL, 0u);
}

io_status_t hi3593_write(const hi3593_t *dev, uint8_t op, const uint8_t *data, uint32_t len)
{
    uint8_t buf[1u + 4u];

    if (len > 4u || (len > 0u && data == NULL)) {
        return IO_ERR_PARAM;
    }
    buf[0] = op;
    for (uint32_t i = 0; i < len; i++) {
        buf[1u + i] = data[i];
    }
    return io_spi_dev_write_read(&dev->spi, buf, 1u + len, NULL, 0u);
}

io_status_t hi3593_read(const hi3593_t *dev, uint8_t op, uint8_t *data, uint32_t len)
{
    return io_spi_dev_write_read(&dev->spi, &op, 1u, data, len);
}

io_status_t hi3593_write_reg(const hi3593_t *dev, uint8_t op, uint8_t value)
{
    return hi3593_write(dev, op, &value, 1u);
}

io_status_t hi3593_read_reg(const hi3593_t *dev, uint8_t op, uint8_t *value)
{
    return hi3593_read(dev, op, value, 1u);
}

void hi3593_hw_reset(const io_pin_t *mr)
{
    io_pin_write(mr, true);
    io_delay_ms(HI3593_MR_PULSE_MS);
    io_pin_write(mr, false);
    io_delay_ms(HI3593_MR_RECOVER_MS);
}

io_status_t hi3593_soft_reset(const hi3593_t *dev)
{
    return hi3593_command(dev, HI3593_OP_SOFT_RESET);
}

io_status_t hi3593_tx_load(const hi3593_t *dev, uint32_t word)
{
    const uint8_t b[4] = {
        (uint8_t)(word >> 24), (uint8_t)(word >> 16), (uint8_t)(word >> 8), (uint8_t)word
    };
    return hi3593_write(dev, HI3593_OP_W_TX_FIFO, b, 4u);
}

io_status_t hi3593_tx_send(const hi3593_t *dev)
{
    return hi3593_command(dev, HI3593_OP_TX_SEND);
}

io_status_t hi3593_tx_status(const hi3593_t *dev, uint8_t *tsr)
{
    return hi3593_read_reg(dev, HI3593_OP_R_TSR, tsr);
}

io_status_t hi3593_rx_status(const hi3593_t *dev, hi3593_rx_t rx, uint8_t *sr)
{
    return hi3593_read_reg(dev, (rx == HI3593_RX1) ? HI3593_OP_R_RX1SR : HI3593_OP_R_RX2SR, sr);
}

io_status_t hi3593_rx_read(const hi3593_t *dev, hi3593_rx_t rx, uint32_t *word, bool *got)
{
    uint8_t sr;
    uint8_t b[4];
    io_status_t st;

    *got = false;
    st = hi3593_rx_status(dev, rx, &sr);
    if (st != IO_OK || (sr & HI3593_SR_FIFO_EMPTY) != 0u) {
        return st;
    }
    st = hi3593_read(dev, (rx == HI3593_RX1) ? HI3593_OP_R_RX1_FIFO : HI3593_OP_R_RX2_FIFO, b, 4u);
    if (st == IO_OK) {
        *word = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
        *got = true;
    }
    return st;
}
