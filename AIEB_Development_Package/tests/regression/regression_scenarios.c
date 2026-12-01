/**
 * @file regression_scenarios.c
 * @brief Regression scenarios (see regression_scenarios.h). Compiled twice:
 *   AIEB_REGRESSION_BASELINE defined : against the validated baseline drivers and the baseline
 *                                      application-level helpers (golden generation)
 *   otherwise                        : against the package drivers and the AIEB HAL (test)
 *
 * Scenario groups:
 *   drv_*  driver-level API, identical in both builds: full access sequence compared.
 *   hal_*  baseline board/application sequence versus the HAL: device WRITE sequences and
 *          side-effect reads (RX DATA pop, SPI FIFO reads) compared; side-effect-free register
 *          reads (ID, CFG, STAT) may differ in number and are not part of these traces.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "regression_scenarios.h"
#include "a429ip/a429ip.h"
#include "a429ip/a429ip_rxq.h"
#include "fake_a429ip.h"
#include "fake_hi3593.h"
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"
#include "mock_pin.h"
#include "ringbuf/ringbuf.h"
#include "stub_time.h"
#if defined(AIEB_REGRESSION_BASELINE)
#include "a429/a429_word.h"
#include "a429link/a429_tx.h"
#else
#include "aieb_a429_word.h"
#include "aieb_hal.h"
#endif

/* ------------------------------------------------------------------ trace sink */
static char s_trace[262144];
static size_t s_len;

void rg_trace_reset(void)
{
    s_len = 0u;
    s_trace[0] = '\0';
}

const char *rg_trace(void)
{
    return s_trace;
}

static void tr(const char *fmt, ...)
{
    va_list ap;
    int n;

    if (s_len >= sizeof(s_trace) - 1u) {
        return;
    }
    va_start(ap, fmt);
    n = vsnprintf(&s_trace[s_len], sizeof(s_trace) - s_len, fmt, ap);
    va_end(ap);
    if (n > 0) {
        s_len += (size_t)n;
        if (s_len >= sizeof(s_trace)) {
            s_len = sizeof(s_trace) - 1u;
        }
    }
}

static void dump_spi(const char *tag, const fake_hi3593_t *f)
{
    for (uint32_t i = 0u; i < f->log_count && i < FAKE_HI3593_LOG; i++) {
        const fake_hi3593_xfer_t *x = &f->log[i];
        tr("%s op=%02X", tag, x->op);
        for (uint32_t k = 0u; k < x->len; k++) {
            tr(" %02X", x->data[k]);
        }
        tr("\n");
    }
}

/* full == false: writes and RX DATA reads only */
static void dump_ip(bool full)
{
    for (uint32_t i = 0u; i < fake_a429ip_log_count(); i++) {
        const fake_a429ip_access_t *a = fake_a429ip_log(i);
        bool rx_data = !a->write && (a->offset & 0xF00u) == 0x200u && (a->offset & 0x3Fu) == 0x08u;
        if (full || a->write || rx_data) {
            tr("ip %c %03X %08X\n", a->write ? 'W' : 'R', (unsigned)a->offset, (unsigned)a->value);
        }
    }
}

static fake_hi3593_t s_spi[3];
static hi3593_t s_dev[3];

static void reset_models(void)
{
    stub_time_reset();
    mock_pin_reset();
    fake_a429ip_reset();
    for (uint32_t i = 0u; i < 3u; i++) {
        fake_hi3593_init(&s_spi[i], 8u + i);
        s_dev[i].spi = s_spi[i].dev;
    }
}

/* ------------------------------------------------------------------ driver level */
static void drv_a429_word(void)
{
    static const uint8_t labels[] = { 0000u, 0001u, 0105u, 0201u, 0240u, 0310u, 0377u };
    static const int32_t bnr[] = { 0, 1, -1, 12345, -16384, 65535, -65536 };

    for (uint32_t i = 0u; i < sizeof(labels); i++) {
        a429_word_t w = a429_make(labels[i], (uint8_t)(i & 3u), 0x5A5A5u ^ (i * 0x111u), (uint8_t)(i % 4u));
        tr("make %03o -> %08X label=%03o raw=%02X sdi=%u data=%05X ssm=%u par=%u\n", labels[i],
           (unsigned)w, a429_label(w), a429_label_raw(w), a429_sdi(w), (unsigned)a429_data(w),
           a429_ssm(w), a429_parity_ok(w) ? 1u : 0u);
    }
    for (uint32_t i = 0u; i < sizeof(bnr) / sizeof(bnr[0]); i++) {
        a429_word_t w = a429_bnr_set(0u, 17u, bnr[i]);
        tr("bnr %d -> %08X -> %d\n", (int)bnr[i], (unsigned)w, (int)a429_bnr_get(w, 17u));
    }
    for (uint32_t v = 0u; v < 80000u; v += 7919u) {
        uint32_t back = 0u;
        a429_word_t w = a429_bcd_set(0u, 5u, v);
        bool ok = a429_bcd_get(w, 5u, &back);
        tr("bcd %u -> %08X -> %u ok=%u\n", (unsigned)v, (unsigned)w, (unsigned)back, ok ? 1u : 0u);
    }
}

static void drv_ringbuf(void)
{
    ringbuf_t rb;
    uint32_t mem[8];
    uint32_t v = 0u;

    tr("init=%u\n", ringbuf_init(&rb, mem, 4u, 8u) ? 1u : 0u);
    for (uint32_t i = 0u; i < 11u; i++) {
        unsigned ok = ringbuf_push(&rb, &i) ? 1u : 0u;      /* sequenced: argument order is unspecified */
        tr("push %u=%u count=%u\n", (unsigned)i, ok, (unsigned)ringbuf_count(&rb));
    }
    while (ringbuf_pop(&rb, &v)) {
        tr("pop %u\n", (unsigned)v);
    }
    tr("dropped=%u\n", (unsigned)rb.dropped);
}

static void drv_hi3593(void)
{
    const hi3593_config_t cfg = { 0x04u, false, false, false, false, false };
    const hi3593_config_t cfg2 = { 0x04u, true, false, false, true, true };
    uint32_t w = 0u;
    bool got = false;
    uint8_t v = 0u;

    reset_models();
    tr("configure=%d\n", (int)hi3593_configure(&s_dev[0], &cfg));
    tr("configure2=%d\n", (int)hi3593_configure(&s_dev[1], &cfg2));
    tr("tx_load=%d\n", (int)hi3593_tx_load(&s_dev[0], 0x6000C813u));
    tr("tx_send=%d\n", (int)hi3593_tx_send(&s_dev[0]));
    tr("tsr=%d\n", (int)hi3593_tx_status(&s_dev[0], &v));
    tr("tsr value=%02X\n", v);
    fake_hi3593_rx_line(&s_spi[0], 0u, 0x12345678u);
    fake_hi3593_rx_line(&s_spi[0], 1u, 0x9ABCDEF0u);
    tr("rx1=%d\n", (int)hi3593_rx_read(&s_dev[0], HI3593_RX1, &w, &got));
    tr("rx1 word=%08X got=%u\n", (unsigned)w, got ? 1u : 0u);
    tr("rx2=%d\n", (int)hi3593_rx_read(&s_dev[0], HI3593_RX2, &w, &got));
    tr("rx2 word=%08X got=%u\n", (unsigned)w, got ? 1u : 0u);
    tr("rx1 empty=%d\n", (int)hi3593_rx_read(&s_dev[0], HI3593_RX1, &w, &got));
    tr("rx1 got=%u\n", got ? 1u : 0u);
    tr("soft_reset=%d\n", (int)hi3593_soft_reset(&s_dev[0]));
    dump_spi("spi1", &s_spi[0]);
    dump_spi("spi2", &s_spi[1]);
}

static void drv_a429ip(void)
{
    a429ip_t ip;
    const a429ip_tx_config_t tcfg = { true, true, 6u };
    const a429ip_rx_config_t rcfg = { false, true };
    uint32_t allow[8];
    uint32_t w = 0u;

    reset_models();
    a429ip_init(&ip, fake_a429ip_base());
    {
        /* one register read per statement: argument evaluation order is unspecified */
        unsigned probe = a429ip_probe(&ip) ? 1u : 0u;
        unsigned id = (unsigned)a429ip_id(&ip);
        unsigned ntx = (unsigned)a429ip_num_tx(&ip);
        unsigned nrx = (unsigned)a429ip_num_rx(&ip);
        unsigned txd = (unsigned)a429ip_tx_fifo_depth(&ip);
        unsigned rxd = (unsigned)a429ip_rx_fifo_depth(&ip);
        tr("probe=%u id=%08X ntx=%u nrx=%u txd=%u rxd=%u\n", probe, id, ntx, nrx, txd, rxd);
    }
    a429ip_reset(&ip);
    a429ip_tx_enable(&ip, 1u, &tcfg);
    tr("tx_write=%u\n", a429ip_tx_write(&ip, 1u, 0x00000102u) ? 1u : 0u);
    tr("tx_idle=%u\n", a429ip_tx_idle(&ip, 1u) ? 1u : 0u);
    a429ip_rx_enable(&ip, 0u, &rcfg);
    a429ip_label_filter_clear(allow);
    a429ip_label_filter_add(allow, 0310u);
    a429ip_rx_set_label_filter(&ip, 0u, allow, true);
    fake_a429ip_rx_line(0u, a429_make(0310u, 1u, 2u, 3u));
    tr("rx_read=%u\n", a429ip_rx_read(&ip, 0u, &w) ? 1u : 0u);
    tr("rx word=%08X\n", (unsigned)w);
    a429ip_rx_clear_errors(&ip, 0u, A429IP_RXS_PERR);
    a429ip_set_loopback(&ip, true);
    tr("loopback=%u\n", a429ip_loopback(&ip) ? 1u : 0u);
    a429ip_irq_enable(&ip, A429IP_IRQ_RX_DATA(0) | A429IP_IRQ_RX_DATA(1));
    tr("irqstat=%08X\n", (unsigned)a429ip_irq_status(&ip));
    a429ip_tx_disable(&ip, 1u);
    a429ip_rx_disable(&ip, 0u);
    a429ip_scratch_write(&ip, 0xC0FFEE00u);
    tr("scratch=%08X\n", (unsigned)a429ip_scratch_read(&ip));
    dump_ip(true);
}

static void drv_rxq(void)
{
    a429ip_t ip;
    a429ip_rxq_t q;
    uint32_t mem[16];
    a429ip_rxq_t *const list[1] = { &q };
    const a429ip_rx_config_t rcfg = { true, true };
    hi3593_rxq_t hq;
    uint32_t hmem[16];
    uint32_t w = 0u;

    reset_models();
    a429ip_init(&ip, fake_a429ip_base());
    tr("ipq init=%u\n", a429ip_rxq_init(&q, &ip, 1u, mem, 16u) ? 1u : 0u);
    a429ip_rx_enable(&ip, 1u, &rcfg);
    for (uint32_t i = 0u; i < 5u; i++) {
        fake_a429ip_rx_line(1u, a429_make(0201u, 0u, i, 0u));
    }
    fake_a429ip_rx_line(1u, 0u);                              /* parity error */
    tr("ipq service=%u\n", (unsigned)a429ip_rxq_service(list, 1u));
    tr("ipq count=%u perr=%u\n", (unsigned)a429ip_rxq_count(&q), (unsigned)q.err_parity);
    while (a429ip_rxq_pop(&q, &w)) {
        tr("ipq pop %08X\n", (unsigned)w);
    }
    tr("hq init=%u\n", hi3593_rxq_init(&hq, &s_dev[2], HI3593_RX2, hmem, 16u) ? 1u : 0u);
    for (uint32_t i = 0u; i < 4u; i++) {
        fake_hi3593_rx_line(&s_spi[2], 1u, 0xA0000000u + i);
    }
    tr("hq service=%u\n", (unsigned)hi3593_rxq_service(&hq));
    while (hi3593_rxq_pop(&hq, &w)) {
        tr("hq pop %08X\n", (unsigned)w);
    }
    dump_ip(true);
    dump_spi("spi3", &s_spi[2]);
}

/* ------------------------------------------------------------------ HAL versus baseline */
#if !defined(AIEB_REGRESSION_BASELINE)
static aieb_hal_port_t s_port;
static const io_pin_t s_mr = MOCK_PIN(16);

static void hal_up(void)
{
    memset(&s_port, 0, sizeof(s_port));
    for (uint32_t i = 0u; i < 3u; i++) {
        s_port.a429_spi_dev[i] = &s_spi[i].dev;
    }
    s_port.a429_spi_master_reset = &s_mr;
    s_port.a429_spi_aclk_div = 0x04u;
    s_port.a429_pl_base = fake_a429ip_base();
    if (aieb_hal_is_initialized()) {
        (void)aieb_hal_deinit();
    }
    (void)aieb_hal_init(&s_port);
}
#else
static const io_pin_t s_mr = MOCK_PIN(16);
#endif

static void clear_logs(void)
{
    for (uint32_t i = 0u; i < 3u; i++) {
        fake_hi3593_clear_log(&s_spi[i]);
    }
    fake_a429ip_clear_log();
}

/* Initialisation: baseline board_init() + example hi3593_configure() versus aieb_hal_init(). */
static void hal_init_sequence(void)
{
    reset_models();
#if defined(AIEB_REGRESSION_BASELINE)
    {
        const hi3593_config_t cfg = { 0x04u, false, false, false, false, false };
        a429ip_t ip;
        hi3593_hw_reset(&s_mr);
        a429ip_init(&ip, fake_a429ip_base());
        if (a429ip_probe(&ip)) {
            a429ip_reset(&ip);
        }
        for (uint32_t i = 0u; i < 3u; i++) {
            (void)hi3593_configure(&s_dev[i], &cfg);
        }
    }
#else
    hal_up();
#endif
    for (uint32_t i = 0u; i < mock_pin_writes(); i++) {
        tr("mr %u\n", mock_pin_event(i)->level ? 1u : 0u);
    }
    dump_spi("spi1", &s_spi[0]);
    dump_spi("spi2", &s_spi[1]);
    dump_spi("spi3", &s_spi[2]);
    dump_ip(false);
}

/* Transmit path: baseline a429_tx_send() (example 02..05) versus aieb_hal_a429_transmit(). */
static void hal_tx_path(void)
{
    reset_models();
#if defined(AIEB_REGRESSION_BASELINE)
    a429ip_t ip;
    a429_tx_t ts;
    a429_tx_t tp;
    const a429ip_tx_config_t tcfg = { true, false, 4u };
    a429ip_init(&ip, fake_a429ip_base());
    a429ip_tx_enable(&ip, 0u, &tcfg);
    (void)hi3593_write_reg(&s_dev[0], 0x08u, 0x20u);
    a429_tx_init_hi3593(&ts, &s_dev[0]);
    a429_tx_init_a429ip(&tp, &ip, 0u);
#else
    const aieb_a429_tx_config_t cfg = { AIEB_A429_SPEED_HIGH, false, 0u };
    hal_up();
    (void)aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &cfg);
    (void)aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &cfg);
#endif
    clear_logs();
    s_spi[0].tx_hold = true;
    for (uint32_t i = 0u; i < 34u; i++) {
        uint32_t w = a429_make(0201u, 0u, i, 3u);
#if defined(AIEB_REGRESSION_BASELINE)
        bool a = a429_tx_send(&ts, w);
        bool b = a429_tx_send(&tp, w);
#else
        bool a = aieb_hal_a429_transmit(AIEB_A429_TX_SPI1, w) == AIEB_OK;
        bool b = aieb_hal_a429_transmit(AIEB_A429_TX_PL1, w) == AIEB_OK;
#endif
        tr("send %u spi=%u pl=%u\n", (unsigned)i, a ? 1u : 0u, b ? 1u : 0u);
    }
    dump_spi("spi1", &s_spi[0]);
    dump_ip(false);
}

/* Receive path: baseline rxq service + pop versus aieb_hal_a429_receive() (polled). */
static void hal_rx_path(void)
{
    uint32_t w = 0u;

    reset_models();
#if defined(AIEB_REGRESSION_BASELINE)
    a429ip_t ip;
    a429ip_rxq_t q;
    static uint32_t mem[128];
    a429ip_rxq_t *const list[1] = { &q };
    hi3593_rxq_t hq;
    static uint32_t hmem[128];
    const a429ip_rx_config_t rcfg = { true, false };
    a429ip_init(&ip, fake_a429ip_base());
    (void)a429ip_rxq_init(&q, &ip, 1u, mem, 128u);
    a429ip_rx_enable(&ip, 1u, &rcfg);
    (void)hi3593_rxq_init(&hq, &s_dev[1], HI3593_RX1, hmem, 128u);
#else
    const aieb_a429_rx_config_t cfg = { AIEB_A429_SPEED_HIGH, false };
    hal_up();
    (void)aieb_hal_a429_rx_open(AIEB_A429_RX_PL2, &cfg);
    (void)aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_1, &cfg);
#endif
    clear_logs();
    for (uint32_t i = 0u; i < 3u; i++) {
        fake_a429ip_rx_line(1u, a429_make(0202u, 0u, i, 0u));
        fake_hi3593_rx_line(&s_spi[1], 0u, a429_make(0203u, 0u, i, 0u));
    }
#if defined(AIEB_REGRESSION_BASELINE)
    (void)a429ip_rxq_service(list, 1u);
    (void)hi3593_rxq_service(&hq);
    for (uint32_t i = 0u; i < 3u; i++) {
        (void)a429ip_rxq_pop(&q, &w);
        tr("pl %08X\n", (unsigned)w);
        (void)hi3593_rxq_pop(&hq, &w);
        tr("spi %08X\n", (unsigned)w);
    }
#else
    for (uint32_t i = 0u; i < 3u; i++) {
        (void)aieb_hal_a429_receive(AIEB_A429_RX_PL2, &w);
        tr("pl %08X\n", (unsigned)w);
        (void)aieb_hal_a429_receive(AIEB_A429_RX_SPI2_1, &w);
        tr("spi %08X\n", (unsigned)w);
    }
#endif
    dump_spi("spi2", &s_spi[1]);
    dump_ip(false);
}

const rg_scenario_t rg_scenarios[] = {
    { "drv_a429_word", drv_a429_word },
    { "drv_ringbuf", drv_ringbuf },
    { "drv_hi3593", drv_hi3593 },
    { "drv_a429ip", drv_a429ip },
    { "drv_rxq", drv_rxq },
    { "hal_init_sequence", hal_init_sequence },
    { "hal_tx_path", hal_tx_path },
    { "hal_rx_path", hal_rx_path },
};
const size_t rg_scenario_count = sizeof(rg_scenarios) / sizeof(rg_scenarios[0]);
