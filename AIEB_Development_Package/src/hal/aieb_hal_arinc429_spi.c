/**
 * @file aieb_hal_arinc429_spi.c
 * @brief ARINC 429 SPI backend (module AIEB_HAL_ARINC429_SPI): Holt HI-3593 over SPI.
 *
 * Uses the validated drivers hi3593 (register access) and hi3593_rxq (FIFO -> queue).
 * Each device: transmitter channel 0, receiver channels 0 (RX1) and 1 (RX2).
 * The TCR value is kept in a shadow so that speed/parity (tx_open) and SELFTEST (loopback)
 * can be changed independently.
 */
#include "aieb_hal_internal.h"
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"

#define NDEV                 AIEB_HAL_A429_SPI_DEVICES
#define NRX                  2u
#define HI3593_FIFO_WORDS    32u      /* TX FIFO and each RX FIFO (DS3593) */
#define GAP_FIXED            4u

typedef struct {
    hi3593_t dev;
    bool present;
    uint8_t tcr;                                   /* shadow of TCR */
    bool rx_open[NRX];
    hi3593_rxq_t rxq[NRX];
    uint32_t rxq_mem[NRX][AIEB_HAL_A429_RXQ_WORDS];
} spi_dev_t;

static spi_dev_t s_dev[NDEV];
static const aieb_hal_port_t *s_port;

static bool irq_mode(void)
{
    return s_port != NULL && s_port->a429_spi_rx_irq_enable != NULL;
}

/* Writes one control register and verifies it by read-back.
 * @requirement AIEB-SW-REQ-0055 */
static aieb_status_t write_verify(const hi3593_t *dev, uint8_t wr_op, uint8_t rd_op, uint8_t value)
{
    uint8_t v = 0u;

    if (hi3593_write_reg(dev, wr_op, value) != IO_OK || hi3593_read_reg(dev, rd_op, &v) != IO_OK) {
        return AIEB_ERR_BUS;
    }
    return (v == value) ? AIEB_OK : AIEB_ERR_DEVICE;
}

/* ------------------------------------------------------------------ life cycle */
/**
 * @requirement AIEB-SW-REQ-0050
 * @requirement AIEB-SW-REQ-0051
 * @requirement AIEB-SW-REQ-0052
 */
static void spi_init(const aieb_hal_port_t *port)
{
    const hi3593_config_t cfg = { port->a429_spi_aclk_div, false, false, false, false, false };

    s_port = port;
    if (port->a429_spi_master_reset != NULL) {
        hi3593_hw_reset(port->a429_spi_master_reset);
    }
    for (uint32_t i = 0u; i < NDEV; i++) {
        spi_dev_t *d = &s_dev[i];
        d->present = false;
        d->rx_open[0] = false;
        d->rx_open[1] = false;
        if (port->a429_spi_dev[i] == NULL) {
            continue;
        }
        d->dev.spi = *port->a429_spi_dev[i];
        d->tcr = HI3593_TCR_TMODE;
        d->present = (hi3593_configure(&d->dev, &cfg) == IO_OK);
        (void)hi3593_rxq_init(&d->rxq[0], &d->dev, HI3593_RX1, d->rxq_mem[0], AIEB_HAL_A429_RXQ_WORDS);
        (void)hi3593_rxq_init(&d->rxq[1], &d->dev, HI3593_RX2, d->rxq_mem[1], AIEB_HAL_A429_RXQ_WORDS);
    }
}

static void spi_deinit(void)
{
    for (uint32_t i = 0u; i < NDEV; i++) {
        s_dev[i].present = false;
    }
    s_port = NULL;
}

static void spi_get_info(uint32_t dev, aieb_a429_device_info_t *info)
{
    info->present = s_dev[dev].present;
    info->tx_channels = 1u;
    info->rx_channels = NRX;
    info->tx_fifo_words = HI3593_FIFO_WORDS;
    info->rx_fifo_words = HI3593_FIFO_WORDS;
    info->label_filter = false;
    info->gap_configurable = false;
    info->parity_error_drops_word = false;
    info->loopback_rx2_complemented = true;
    info->rx_interrupt = irq_mode();
}

/* ------------------------------------------------------------------ transmit */
/**
 * @requirement AIEB-SW-REQ-0045
 * @requirement AIEB-SW-REQ-0053
 */
static aieb_status_t spi_tx_open(uint32_t dev, uint32_t ch, const aieb_a429_tx_config_t *cfg)
{
    spi_dev_t *d = &s_dev[dev];
    uint8_t tcr = (uint8_t)(HI3593_TCR_TMODE | (d->tcr & HI3593_TCR_SELFTEST));
    aieb_status_t st;

    (void)ch;
    if (cfg->gap_bits != 0u && cfg->gap_bits != GAP_FIXED) {
        return AIEB_ERR_UNSUPPORTED;
    }
    if (cfg->speed == AIEB_A429_SPEED_LOW) {
        tcr |= HI3593_TCR_RATE;
    }
    if (cfg->parity_generate) {
        tcr |= HI3593_TCR_TPARITY;
    }
    st = write_verify(&d->dev, HI3593_OP_W_TCR, HI3593_OP_R_TCR, tcr);
    if (st == AIEB_OK) {
        d->tcr = tcr;
    }
    return st;
}

static void spi_tx_close(uint32_t dev, uint32_t ch)
{
    (void)dev;
    (void)ch;   /* words already in the device FIFO are transmitted (TMODE = 1) */
}

/**
 * @requirement AIEB-SW-REQ-0056
 * @requirement AIEB-SW-REQ-0057
 */
static aieb_status_t spi_tx_write(uint32_t dev, uint32_t ch, uint32_t word)
{
    const hi3593_t *h = &s_dev[dev].dev;
    uint8_t tsr = 0u;

    (void)ch;
    if (hi3593_tx_status(h, &tsr) != IO_OK) {
        return AIEB_ERR_BUS;
    }
    if ((tsr & HI3593_SR_FIFO_FULL) != 0u) {
        return AIEB_ERR_FULL;
    }
    return (hi3593_tx_load(h, word) == IO_OK) ? AIEB_OK : AIEB_ERR_BUS;
}

static bool spi_tx_idle(uint32_t dev, uint32_t ch)
{
    uint8_t tsr = 0u;

    (void)ch;
    return hi3593_tx_status(&s_dev[dev].dev, &tsr) == IO_OK && (tsr & HI3593_SR_FIFO_EMPTY) != 0u;
}

/* ------------------------------------------------------------------ receive */
/**
 * @requirement AIEB-SW-REQ-0023
 * @requirement AIEB-SW-REQ-0036
 * @requirement AIEB-SW-REQ-0054
 */
static aieb_status_t spi_rx_open(uint32_t dev, uint32_t ch, const aieb_a429_rx_config_t *cfg)
{
    spi_dev_t *d = &s_dev[dev];
    uint8_t rcr = 0u;
    aieb_status_t st;

    if (cfg->speed == AIEB_A429_SPEED_LOW) {
        rcr |= HI3593_RCR_RATE;
    }
    if (cfg->parity_check) {
        rcr |= HI3593_RCR_PARITY;
    }
    st = (ch == 0u) ? write_verify(&d->dev, HI3593_OP_W_RX1CR, HI3593_OP_R_RX1CR, rcr)
                    : write_verify(&d->dev, HI3593_OP_W_RX2CR, HI3593_OP_R_RX2CR, rcr);
    if (st != AIEB_OK) {
        return st;
    }
    /* Discard words received before the open: drain the device FIFO, then empty the queue. */
    (void)hi3593_rxq_service(&d->rxq[ch]);
    hi3593_rxq_clear(&d->rxq[ch]);
    d->rx_open[ch] = true;
    if (irq_mode()) {
        s_port->a429_spi_rx_irq_enable(dev, ch, true);
    }
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0039 */
static void spi_rx_close(uint32_t dev, uint32_t ch)
{
    spi_dev_t *d = &s_dev[dev];

    if (irq_mode()) {
        s_port->a429_spi_rx_irq_enable(dev, ch, false);
    }
    d->rx_open[ch] = false;
    hi3593_rxq_clear(&d->rxq[ch]);
}

/** @requirement AIEB-SW-REQ-0037 */
static void spi_rx_poll(uint32_t dev, uint32_t ch)
{
    if (!irq_mode()) {
        (void)hi3593_rxq_service(&s_dev[dev].rxq[ch]);
    }
}

static bool spi_rx_pop(uint32_t dev, uint32_t ch, uint32_t *word)
{
    return hi3593_rxq_pop(&s_dev[dev].rxq[ch], word);
}

static void spi_rx_counters(uint32_t dev, uint32_t ch, aieb_a429_rx_counters_t *c)
{
    const hi3593_rxq_t *q = &s_dev[dev].rxq[ch];

    c->queued = hi3593_rxq_count(q);
    c->received = q->words;
    c->dropped = hi3593_rxq_dropped(q);
    c->hw_overflow = 0u;
    c->parity_errors = 0u;
    c->frame_errors = 0u;
    c->bus_errors = q->spi_errors;
}

static void spi_rx_flush(uint32_t dev, uint32_t ch)
{
    hi3593_rxq_clear(&s_dev[dev].rxq[ch]);
}

/** @requirement AIEB-SW-REQ-0059 */
/* @requirement AIEB-LLR-0071 */
static aieb_status_t spi_loopback(uint32_t dev, bool enable)
{
    spi_dev_t *d = &s_dev[dev];
    uint8_t tcr = enable ? (uint8_t)(d->tcr | HI3593_TCR_SELFTEST)
                         : (uint8_t)(d->tcr & (0xFFu ^ HI3593_TCR_SELFTEST));
    aieb_status_t st = write_verify(&d->dev, HI3593_OP_W_TCR, HI3593_OP_R_TCR, tcr);

    if (st == AIEB_OK) {
        d->tcr = tcr;
    }
    return st;
}

/* ------------------------------------------------------------------ interrupt entry */
/**
 * @requirement AIEB-SW-REQ-0060
 * @requirement AIEB-SW-REQ-0141
 */
void aieb_hal_a429_spi_rx_isr(uint32_t device, uint32_t receiver)
{
    if (device >= NDEV || receiver >= NRX || s_port == NULL || !s_dev[device].rx_open[receiver]) {
        return;
    }
    (void)hi3593_rxq_service(&s_dev[device].rxq[receiver]);
}

const aieb_a429_backend_t aieb_a429_spi_backend = {
    spi_init, spi_deinit, spi_get_info,
    spi_tx_open, spi_tx_close, spi_tx_write, spi_tx_idle,
    spi_rx_open, spi_rx_close, spi_rx_poll, spi_rx_pop, spi_rx_counters, spi_rx_flush,
    NULL,                       /* label filter: not supported (get_info.label_filter = false) */
    spi_loopback,
};
