/**
 * @file aieb_hal_arinc429.c
 * @brief ARINC 429 front end (module AIEB_HAL_ARINC429): argument validation, channel state,
 *        transmit counters and dispatch to the SPI / PL backend.
 */
#include "aieb_hal_internal.h"

/* Channel -> (backend device, channel inside the device) */
typedef struct {
    aieb_a429_device_t dev;
    uint8_t ch;
} chan_map_t;

static const chan_map_t s_tx_map[AIEB_A429_TX_COUNT] = {
    { AIEB_A429_DEV_SPI1, 0u }, { AIEB_A429_DEV_SPI2, 0u }, { AIEB_A429_DEV_SPI3, 0u },
    { AIEB_A429_DEV_PL, 0u },   { AIEB_A429_DEV_PL, 1u },
};

static const chan_map_t s_rx_map[AIEB_A429_RX_COUNT] = {
    { AIEB_A429_DEV_SPI1, 0u }, { AIEB_A429_DEV_SPI1, 1u },
    { AIEB_A429_DEV_SPI2, 0u }, { AIEB_A429_DEV_SPI2, 1u },
    { AIEB_A429_DEV_SPI3, 0u }, { AIEB_A429_DEV_SPI3, 1u },
    { AIEB_A429_DEV_PL, 0u },   { AIEB_A429_DEV_PL, 1u },
};

typedef struct {
    bool open;
    uint32_t sent;
    uint32_t fifo_full;
    uint32_t bus_errors;
} tx_state_t;

static tx_state_t s_tx[AIEB_A429_TX_COUNT];
static bool s_rx_open[AIEB_A429_RX_COUNT];

/** Backend and its device index for a device identifier. */
/* @requirement AIEB-LLR-0070 */
static const aieb_a429_backend_t *backend(aieb_a429_device_t dev, uint32_t *be_dev)
{
    if (dev == AIEB_A429_DEV_PL) {
        *be_dev = 0u;
        return &aieb_a429_pl_backend;
    }
    *be_dev = (uint32_t)dev;
    return &aieb_a429_spi_backend;
}

static bool device_present(aieb_a429_device_t dev)
{
    aieb_a429_device_info_t info;
    uint32_t d;
    const aieb_a429_backend_t *be = backend(dev, &d);

    be->get_info(d, &info);
    return info.present;
}

/** Common validation of a transmit channel; on AIEB_OK be, d and ch are set. */
static aieb_status_t tx_check(aieb_a429_tx_t tx, const aieb_a429_backend_t **be, uint32_t *d,
                              uint32_t *ch)
{
    if ((uint32_t)tx >= (uint32_t)AIEB_A429_TX_COUNT) {
        return AIEB_ERR_PARAM;
    }
    if (!aieb_hal_is_initialized()) {
        return AIEB_ERR_STATE;
    }
    *be = backend(s_tx_map[tx].dev, d);
    *ch = s_tx_map[tx].ch;
    return AIEB_OK;
}

static aieb_status_t rx_check(aieb_a429_rx_t rx, const aieb_a429_backend_t **be, uint32_t *d,
                              uint32_t *ch)
{
    if ((uint32_t)rx >= (uint32_t)AIEB_A429_RX_COUNT) {
        return AIEB_ERR_PARAM;
    }
    if (!aieb_hal_is_initialized()) {
        return AIEB_ERR_STATE;
    }
    *be = backend(s_rx_map[rx].dev, d);
    *ch = s_rx_map[rx].ch;
    return AIEB_OK;
}

static bool speed_valid(aieb_a429_speed_t s)
{
    return s == AIEB_A429_SPEED_HIGH || s == AIEB_A429_SPEED_LOW;
}

/* ------------------------------------------------------------------ life cycle */
void aieb_hal_a429_init(const aieb_hal_port_t *port)
{
    for (uint32_t i = 0u; i < (uint32_t)AIEB_A429_TX_COUNT; i++) {
        s_tx[i] = (tx_state_t){ false, 0u, 0u, 0u };
    }
    for (uint32_t i = 0u; i < (uint32_t)AIEB_A429_RX_COUNT; i++) {
        s_rx_open[i] = false;
    }
    aieb_a429_spi_backend.init(port);
    aieb_a429_pl_backend.init(port);
}

/** @requirement AIEB-SW-REQ-0005 */
void aieb_hal_a429_deinit(void)
{
    for (uint32_t i = 0u; i < (uint32_t)AIEB_A429_RX_COUNT; i++) {
        if (s_rx_open[i]) {
            (void)aieb_hal_a429_rx_close((aieb_a429_rx_t)i);
        }
    }
    for (uint32_t i = 0u; i < (uint32_t)AIEB_A429_TX_COUNT; i++) {
        if (s_tx[i].open) {
            (void)aieb_hal_a429_tx_close((aieb_a429_tx_t)i);
        }
    }
    aieb_a429_spi_backend.deinit();
    aieb_a429_pl_backend.deinit();
}

/* ------------------------------------------------------------------ device */
/** @requirement AIEB-SW-REQ-0035 */
aieb_status_t aieb_hal_a429_get_device_info(aieb_a429_device_t dev, aieb_a429_device_info_t *info)
{
    uint32_t d;

    if ((uint32_t)dev >= (uint32_t)AIEB_A429_DEV_COUNT || info == NULL) {
        return AIEB_ERR_PARAM;
    }
    if (!aieb_hal_is_initialized()) {
        return AIEB_ERR_STATE;
    }
    const aieb_a429_backend_t *be = backend(dev, &d);   /* sets d before it is used */

    be->get_info(d, info);
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0033
 * @requirement AIEB-SW-REQ-0034
 */
aieb_status_t aieb_hal_a429_set_loopback(aieb_a429_device_t dev, bool enable)
{
    uint32_t d;

    if ((uint32_t)dev >= (uint32_t)AIEB_A429_DEV_COUNT) {
        return AIEB_ERR_PARAM;
    }
    if (!aieb_hal_is_initialized()) {
        return AIEB_ERR_STATE;
    }
    if (!device_present(dev)) {
        return AIEB_ERR_DEVICE;
    }
    const aieb_a429_backend_t *be = backend(dev, &d);   /* sets d before it is used */

    return be->loopback(d, enable);
}

/* ------------------------------------------------------------------ transmit */
/**
 * @requirement AIEB-SW-REQ-0012
 * @requirement AIEB-SW-REQ-0014
 * @requirement AIEB-SW-REQ-0015
 * @requirement AIEB-SW-REQ-0016
 * @requirement AIEB-SW-REQ-0017
 * @requirement AIEB-SW-REQ-0044
 */
aieb_status_t aieb_hal_a429_tx_open(aieb_a429_tx_t tx, const aieb_a429_tx_config_t *cfg)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = tx_check(tx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (cfg == NULL || !speed_valid(cfg->speed) || (cfg->gap_bits != 0u && cfg->gap_bits < 4u)) {
        return AIEB_ERR_PARAM;
    }
    if (s_tx[tx].open) {
        return AIEB_ERR_STATE;
    }
    if (!device_present(s_tx_map[tx].dev)) {
        return AIEB_ERR_DEVICE;
    }
    st = be->tx_open(d, ch, cfg);
    if (st == AIEB_OK) {
        s_tx[tx] = (tx_state_t){ true, 0u, 0u, 0u };
    }
    return st;
}

/** @requirement AIEB-SW-REQ-0038 */
aieb_status_t aieb_hal_a429_tx_close(aieb_a429_tx_t tx)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = tx_check(tx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (!s_tx[tx].open) {
        return AIEB_ERR_STATE;
    }
    be->tx_close(d, ch);
    s_tx[tx].open = false;
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0018
 * @requirement AIEB-SW-REQ-0019
 * @requirement AIEB-SW-REQ-0020
 * @requirement AIEB-SW-REQ-0021
 * @requirement AIEB-SW-REQ-0022
 */
aieb_status_t aieb_hal_a429_transmit(aieb_a429_tx_t tx, uint32_t word)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = tx_check(tx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (!s_tx[tx].open) {
        return AIEB_ERR_STATE;
    }
    st = be->tx_write(d, ch, word);
    if (st == AIEB_OK) {
        s_tx[tx].sent++;
    } else if (st == AIEB_ERR_FULL) {
        s_tx[tx].fifo_full++;
    } else {
        s_tx[tx].bus_errors++;
    }
    return st;
}

/** @requirement AIEB-SW-REQ-0031 */
aieb_status_t aieb_hal_a429_tx_get_status(aieb_a429_tx_t tx, aieb_a429_tx_status_t *st)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t rc;

    if (st == NULL) {
        return AIEB_ERR_PARAM;
    }
    rc = tx_check(tx, &be, &d, &ch);
    if (rc != AIEB_OK) {
        return rc;
    }
    st->open = s_tx[tx].open;
    st->idle = s_tx[tx].open ? be->tx_idle(d, ch) : true;
    st->sent = s_tx[tx].sent;
    st->fifo_full = s_tx[tx].fifo_full;
    st->bus_errors = s_tx[tx].bus_errors;
    return AIEB_OK;
}

/* ------------------------------------------------------------------ receive */
/**
 * @requirement AIEB-SW-REQ-0013
 * @requirement AIEB-SW-REQ-0023
 */
aieb_status_t aieb_hal_a429_rx_open(aieb_a429_rx_t rx, const aieb_a429_rx_config_t *cfg)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = rx_check(rx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (cfg == NULL || !speed_valid(cfg->speed)) {
        return AIEB_ERR_PARAM;
    }
    if (s_rx_open[rx]) {
        return AIEB_ERR_STATE;
    }
    if (!device_present(s_rx_map[rx].dev)) {
        return AIEB_ERR_DEVICE;
    }
    st = be->rx_open(d, ch, cfg);
    if (st == AIEB_OK) {
        s_rx_open[rx] = true;
    }
    return st;
}

/**
 * @requirement AIEB-SW-REQ-0038
 * @requirement AIEB-SW-REQ-0039
 */
aieb_status_t aieb_hal_a429_rx_close(aieb_a429_rx_t rx)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = rx_check(rx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (!s_rx_open[rx]) {
        return AIEB_ERR_STATE;
    }
    be->rx_close(d, ch);
    s_rx_open[rx] = false;
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0024
 * @requirement AIEB-SW-REQ-0025
 * @requirement AIEB-SW-REQ-0026
 * @requirement AIEB-SW-REQ-0027
 * @requirement AIEB-SW-REQ-0037
 */
aieb_status_t aieb_hal_a429_receive(aieb_a429_rx_t rx, uint32_t *word)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st;

    if (word == NULL) {
        return AIEB_ERR_PARAM;
    }
    st = rx_check(rx, &be, &d, &ch);
    if (st != AIEB_OK) {
        return st;
    }
    if (!s_rx_open[rx]) {
        return AIEB_ERR_STATE;
    }
    if (be->rx_pop(d, ch, word)) {
        return AIEB_OK;
    }
    be->rx_poll(d, ch);
    return be->rx_pop(d, ch, word) ? AIEB_OK : AIEB_ERR_EMPTY;
}

/** @requirement AIEB-SW-REQ-0030 */
aieb_status_t aieb_hal_a429_rx_get_status(aieb_a429_rx_t rx, aieb_a429_rx_status_t *st)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_a429_rx_counters_t c = { 0u, 0u, 0u, 0u, 0u, 0u, 0u };
    aieb_status_t rc;

    if (st == NULL) {
        return AIEB_ERR_PARAM;
    }
    rc = rx_check(rx, &be, &d, &ch);
    if (rc != AIEB_OK) {
        return rc;
    }
    if (s_rx_open[rx]) {
        be->rx_counters(d, ch, &c);
    }
    st->open = s_rx_open[rx];
    st->queued = c.queued;
    st->received = c.received;
    st->dropped = c.dropped;
    st->hw_overflow = c.hw_overflow;
    st->parity_errors = c.parity_errors;
    st->frame_errors = c.frame_errors;
    st->bus_errors = c.bus_errors;
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0032 */
aieb_status_t aieb_hal_a429_rx_flush(aieb_a429_rx_t rx)
{
    const aieb_a429_backend_t *be;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = rx_check(rx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if (!s_rx_open[rx]) {
        return AIEB_ERR_STATE;
    }
    be->rx_flush(d, ch);
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0040
 * @requirement AIEB-SW-REQ-0041
 * @requirement AIEB-SW-REQ-0042
 * @requirement AIEB-SW-REQ-0043
 */
aieb_status_t aieb_hal_a429_rx_set_label_filter(aieb_a429_rx_t rx, const uint8_t *labels,
                                                uint32_t count)
{
    const aieb_a429_backend_t *be;
    aieb_a429_device_info_t info;
    uint32_t d;
    uint32_t ch;
    aieb_status_t st = rx_check(rx, &be, &d, &ch);

    if (st != AIEB_OK) {
        return st;
    }
    if ((count > 0u && labels == NULL) || count > 256u) {
        return AIEB_ERR_PARAM;
    }
    be->get_info(d, &info);
    if (!info.label_filter) {
        return AIEB_ERR_UNSUPPORTED;       /* capability of the backend, independent of presence */
    }
    if (!info.present) {
        return AIEB_ERR_DEVICE;
    }
    return be->rx_label_filter(d, ch, labels, count);
}
