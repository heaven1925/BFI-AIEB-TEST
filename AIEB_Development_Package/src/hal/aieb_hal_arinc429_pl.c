/**
 * @file aieb_hal_arinc429_pl.c
 * @brief ARINC 429 PL backend (module AIEB_HAL_ARINC429_PL): ARINC 429 IP core in the FPGA
 *        with HI-8596 line drivers and HI-8591 line receivers.
 *
 * Uses the validated drivers a429ip (registers) and a429ip_rxq (FIFO -> queue, error counters).
 * Single device (index 0); transmitter channels 0..1, receiver channels 0..1.
 */
#include "aieb_hal_internal.h"
#include "a429ip/a429ip.h"
#include "a429ip/a429ip_rxq.h"

#define NTX  AIEB_HAL_A429_PL_TX
#define NRX  AIEB_HAL_A429_PL_RX

static a429ip_t s_ip;
static bool s_present;
static uint32_t s_ntx;
static uint32_t s_nrx;
static bool s_rx_open[NRX];
static a429ip_rxq_t s_rxq[NRX];
static uint32_t s_rxq_mem[NRX][AIEB_HAL_A429_RXQ_WORDS];
static const aieb_hal_port_t *s_port;

static bool irq_mode(void)
{
    return s_port != NULL && s_port->a429_pl_irq_enable != NULL;
}

static uint32_t min_u32(uint32_t a, uint32_t b)
{
    return (a < b) ? a : b;
}

/* IRQEN = RX_DATA bits of the open receivers; the line is enabled while at least one is open.
 * @requirement AIEB-SW-REQ-0078 */
static void update_irq(void)
{
    uint32_t mask = 0u;

    if (!irq_mode()) {
        return;
    }
    for (uint32_t ch = 0u; ch < NRX; ch++) {
        if (s_rx_open[ch]) {
            mask |= A429IP_IRQ_RX_DATA(ch);
        }
    }
    a429ip_irq_enable(&s_ip, mask);
    s_port->a429_pl_irq_enable(mask != 0u);
}

/* ------------------------------------------------------------------ life cycle */
/**
 * @requirement AIEB-SW-REQ-0070
 * @requirement AIEB-SW-REQ-0071
 * @requirement AIEB-SW-REQ-0081
 */
static void pl_init(const aieb_hal_port_t *port)
{
    s_port = port;
    s_present = false;
    s_ntx = 0u;
    s_nrx = 0u;
    for (uint32_t ch = 0u; ch < NRX; ch++) {
        s_rx_open[ch] = false;
    }
    if (port->a429_pl_base == 0u) {
        return;
    }
    a429ip_init(&s_ip, port->a429_pl_base);
    if (!a429ip_probe(&s_ip)) {
        return;
    }
    a429ip_reset(&s_ip);
    s_ntx = min_u32(a429ip_num_tx(&s_ip), NTX);
    s_nrx = min_u32(a429ip_num_rx(&s_ip), NRX);
    for (uint32_t ch = 0u; ch < s_nrx; ch++) {
        (void)a429ip_rxq_init(&s_rxq[ch], &s_ip, ch, s_rxq_mem[ch], AIEB_HAL_A429_RXQ_WORDS);
    }
    if (port->a429_pl_irq_enable != NULL) {
        port->a429_pl_irq_enable(false);
    }
    s_present = (s_ntx == NTX && s_nrx == NRX);
}

static void pl_deinit(void)
{
    if (s_present) {
        a429ip_reset(&s_ip);                 /* channels off, lines at NULL, interrupt off */
        if (irq_mode()) {
            s_port->a429_pl_irq_enable(false);
        }
    }
    s_present = false;
    s_port = NULL;
}

/** @requirement AIEB-SW-REQ-0080 */
static void pl_get_info(uint32_t dev, aieb_a429_device_info_t *info)
{
    (void)dev;
    info->present = s_present;
    info->tx_channels = s_ntx;
    info->rx_channels = s_nrx;
    info->tx_fifo_words = s_present ? a429ip_tx_fifo_depth(&s_ip) : 0u;
    info->rx_fifo_words = s_present ? a429ip_rx_fifo_depth(&s_ip) : 0u;
    info->label_filter = true;
    info->gap_configurable = true;
    info->parity_error_drops_word = true;
    info->loopback_rx2_complemented = false;
    info->rx_interrupt = irq_mode();
}

/* ------------------------------------------------------------------ transmit */
/** @requirement AIEB-SW-REQ-0072 */
static aieb_status_t pl_tx_open(uint32_t dev, uint32_t ch, const aieb_a429_tx_config_t *cfg)
{
    const a429ip_tx_config_t c = {
        cfg->speed == AIEB_A429_SPEED_HIGH, cfg->parity_generate,
        (cfg->gap_bits == 0u) ? (uint8_t)A429IP_GAP_MIN : cfg->gap_bits
    };

    (void)dev;
    a429ip_tx_enable(&s_ip, ch, &c);
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0073 */
static void pl_tx_close(uint32_t dev, uint32_t ch)
{
    (void)dev;
    a429ip_tx_disable(&s_ip, ch);
}

static aieb_status_t pl_tx_write(uint32_t dev, uint32_t ch, uint32_t word)
{
    (void)dev;
    return a429ip_tx_write(&s_ip, ch, word) ? AIEB_OK : AIEB_ERR_FULL;
}

static bool pl_tx_idle(uint32_t dev, uint32_t ch)
{
    (void)dev;
    return a429ip_tx_idle(&s_ip, ch);
}

/* ------------------------------------------------------------------ receive */
/**
 * @requirement AIEB-SW-REQ-0023
 * @requirement AIEB-SW-REQ-0074
 */
static aieb_status_t pl_rx_open(uint32_t dev, uint32_t ch, const aieb_a429_rx_config_t *cfg)
{
    const a429ip_rx_config_t c = { cfg->speed == AIEB_A429_SPEED_HIGH, cfg->parity_check };

    (void)dev;
    a429ip_rx_enable(&s_ip, ch, &c);           /* clears the hardware FIFO and error flags */
    a429ip_rxq_clear(&s_rxq[ch]);
    s_rx_open[ch] = true;
    update_irq();
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0075 */
static void pl_rx_close(uint32_t dev, uint32_t ch)
{
    (void)dev;
    s_rx_open[ch] = false;
    update_irq();
    a429ip_rx_disable(&s_ip, ch);
    a429ip_rxq_clear(&s_rxq[ch]);
}

/**
 * @requirement AIEB-SW-REQ-0037
 * @requirement AIEB-SW-REQ-0076
 * @requirement AIEB-SW-REQ-0077
 */
static void pl_rx_poll(uint32_t dev, uint32_t ch)
{
    a429ip_rxq_t *const q[1] = { &s_rxq[ch] };

    (void)dev;
    if (!irq_mode()) {
        (void)a429ip_rxq_service(q, 1u);
    }
}

static bool pl_rx_pop(uint32_t dev, uint32_t ch, uint32_t *word)
{
    (void)dev;
    return a429ip_rxq_pop(&s_rxq[ch], word);
}

static void pl_rx_counters(uint32_t dev, uint32_t ch, aieb_a429_rx_counters_t *c)
{
    const a429ip_rxq_t *q = &s_rxq[ch];

    (void)dev;
    c->queued = a429ip_rxq_count(q);
    c->received = q->words;
    c->dropped = a429ip_rxq_dropped(q);
    c->hw_overflow = q->err_overflow;
    c->parity_errors = q->err_parity;
    c->frame_errors = q->err_frame;
    c->bus_errors = 0u;
}

static void pl_rx_flush(uint32_t dev, uint32_t ch)
{
    (void)dev;
    a429ip_rxq_clear(&s_rxq[ch]);
}

/**
 * @requirement AIEB-SW-REQ-0040
 * @requirement AIEB-SW-REQ-0041
 */
static aieb_status_t pl_rx_label_filter(uint32_t dev, uint32_t ch, const uint8_t *labels, uint32_t n)
{
    uint32_t allow[A429IP_RX_LBL_COUNT];

    (void)dev;
    if (n == 0u) {
        for (uint32_t k = 0u; k < A429IP_RX_LBL_COUNT; k++) {
            allow[k] = 0xFFFFFFFFu;
        }
    } else {
        a429ip_label_filter_clear(allow);
        for (uint32_t i = 0u; i < n; i++) {
            a429ip_label_filter_add(allow, labels[i]);
        }
    }
    a429ip_rx_set_label_filter(&s_ip, ch, allow, n != 0u);
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0079 */
static aieb_status_t pl_loopback(uint32_t dev, bool enable)
{
    (void)dev;
    a429ip_set_loopback(&s_ip, enable);
    return AIEB_OK;
}

/* ------------------------------------------------------------------ interrupt entry */
/**
 * @requirement AIEB-SW-REQ-0078
 * @requirement AIEB-SW-REQ-0141
 */
void aieb_hal_a429_pl_isr(void)
{
    if (!s_present) {
        return;
    }
    for (uint32_t ch = 0u; ch < NRX; ch++) {
        if (s_rx_open[ch]) {
            a429ip_rxq_t *const q[1] = { &s_rxq[ch] };
            (void)a429ip_rxq_service(q, 1u);
        }
    }
}

const aieb_a429_backend_t aieb_a429_pl_backend = {
    pl_init, pl_deinit, pl_get_info,
    pl_tx_open, pl_tx_close, pl_tx_write, pl_tx_idle,
    pl_rx_open, pl_rx_close, pl_rx_poll, pl_rx_pop, pl_rx_counters, pl_rx_flush,
    pl_rx_label_filter,
    pl_loopback,
};
