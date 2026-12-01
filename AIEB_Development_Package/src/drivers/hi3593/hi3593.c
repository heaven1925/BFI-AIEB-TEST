#include "hi3593/hi3593.h"
#include "io/io_time.h"

/* MR pulse: the data sheet requires a few hundred ns at least; generous margin for wiring. */
#define HI3593_MR_PULSE_MS   2u
#define HI3593_MR_RECOVER_MS 2u

/* @requirement AIEB-LLR-0030 */
io_status_t hi3593_command(const hi3593_t *dev, uint8_t op)
{
    return io_spi_dev_write_read(&dev->spi, &op, 1u, NULL, 0u);
}

/* @requirement AIEB-LLR-0030 @requirement AIEB-LLR-0031 */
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

/* @requirement AIEB-LLR-0030 */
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

/* @requirement AIEB-LLR-0035 */
void hi3593_hw_reset(const io_pin_t *mr)
{
    io_pin_write(mr, true);
    io_delay_ms(HI3593_MR_PULSE_MS);
    io_pin_write(mr, false);
    io_delay_ms(HI3593_MR_RECOVER_MS);
}

/* @requirement AIEB-LLR-0036 */
io_status_t hi3593_soft_reset(const hi3593_t *dev)
{
    return hi3593_command(dev, HI3593_OP_SOFT_RESET);
}

/* @requirement AIEB-LLR-0032 */
io_status_t hi3593_configure(const hi3593_t *dev, const hi3593_config_t *cfg)
{
    uint8_t tcr = HI3593_TCR_TMODE;
    uint8_t rcr = 0u;
    uint8_t v = 0u;
    io_status_t st;

    if (cfg->low_speed)        { tcr |= HI3593_TCR_RATE;   rcr |= HI3593_RCR_RATE; }
    if (cfg->tx_label_flip)    { tcr |= HI3593_TCR_TFLIP; }
    if (cfg->tx_hw_parity)     { tcr |= HI3593_TCR_TPARITY; }
    if (cfg->rx_label_flip)    { rcr |= HI3593_RCR_RFLIP; }
    if (cfg->rx_parity_check)  { rcr |= HI3593_RCR_PARITY; }

    st = hi3593_soft_reset(dev);
    st |= hi3593_write_reg(dev, HI3593_OP_W_ACLKDIV, cfg->aclk_div);
    st |= hi3593_write_reg(dev, HI3593_OP_W_TCR, tcr);
    st |= hi3593_write_reg(dev, HI3593_OP_W_RX1CR, rcr);
    st |= hi3593_write_reg(dev, HI3593_OP_W_RX2CR, rcr);
    st |= hi3593_write_reg(dev, HI3593_OP_W_FLAGINT, 0x00u);
    if (st != IO_OK) {
        return IO_ERR_BUS;
    }
    if (hi3593_read_reg(dev, HI3593_OP_R_TCR, &v) != IO_OK || v != tcr ||
        hi3593_read_reg(dev, HI3593_OP_R_RX1CR, &v) != IO_OK || v != rcr ||
        hi3593_read_reg(dev, HI3593_OP_R_RX2CR, &v) != IO_OK || v != rcr) {
        return IO_ERR_DEVICE;
    }
    return IO_OK;
}

/* @requirement AIEB-LLR-0033 */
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

/* @requirement AIEB-LLR-0034 */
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
