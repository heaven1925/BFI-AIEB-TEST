/**
 * @file main.c
 * @brief Hardware integration test application (target: M2S090TS kit + AIEB). Exercises the
 *        AIEB HAL on the real hardware; every case name starts with its test case identifier.
 *
 * Run: python scripts/hw_run.py --elf build/target-sf2/tests/hardware/aieb_hw_test.elf
 * The application prints the testkit report and ends with "== SUMMARY: ... ==".
 * Cases that need external wiring report SKIP when the wiring is absent (NOT RUN).
 */
#include "aieb_hal.h"
#include "aieb_port_sf2.h"
#include "aieb_fpga_map.h"
#include "console/console.h"
#include "console/console_tee.h"
#include "io/io_time.h"
#include "testkit/testkit.h"

#define NW 8u

static aieb_hal_port_t s_port;
static io_serial_t s_tee;          /* console + RAM copy (console_tee.h, read by hw_run.py --gdb-log) */
static bool s_quiet;               /* stress variant: report failures only */

static const uint32_t s_pat[NW] = {
    0x12345678u, 0xA5A5A5A5u, 0x5A5A5A5Au, 0xFFFFFFFFu,
    0x00000001u, 0x80000000u, 0x0F0F0F0Fu, 0xDEADBE00u,
};

/* Collects up to n words of rx within timeout_ms; returns the number received. */
static uint32_t collect(aieb_a429_rx_t rx, uint32_t *buf, uint32_t n, uint32_t timeout_ms)
{
    uint32_t got = 0u;
    uint32_t t0 = io_time_ms();

    while (got < n && (uint32_t)(io_time_ms() - t0) < timeout_ms) {
        uint32_t w;
        if (aieb_hal_a429_receive(rx, &w) == AIEB_OK) {
            buf[got++] = w;
        }
    }
    return got;
}

static uint32_t count_equal(const uint32_t *a, const uint32_t *b, uint32_t n, bool complement)
{
    uint32_t m = 0u;
    for (uint32_t i = 0u; i < n; i++) {
        m += (a[i] == (complement ? ~b[i] : b[i])) ? 1u : 0u;
    }
    return m;
}

/* ------------------------------------------------------------------ HAL / presence */
static void tc_0400_presence(tk_ctx_t *t, void *arg)
{
    static const char *const name[4] = { "HI-3593 #1", "HI-3593 #2", "HI-3593 #3", "ARINC 429 IP core" };
    (void)arg;
    tk_info(t, "AIEB HAL %s, FPGA register map %s", aieb_hal_version(), AIEB_FPGA_REGMAP_VERSION);
    tk_check(t, aieb_hal_is_initialized(), "HAL not initialised");
    for (uint32_t d = 0u; d < (uint32_t)AIEB_A429_DEV_COUNT; d++) {
        aieb_a429_device_info_t info;
        aieb_status_t st = aieb_hal_a429_get_device_info((aieb_a429_device_t)d, &info);
        tk_check(t, st == AIEB_OK && info.present, "%s not detected (%s)", name[d], aieb_status_str(st));
        if (st == AIEB_OK && info.present) {
            tk_info(t, "%s: present, TX FIFO %u, RX FIFO %u, RX interrupt %s", name[d],
                    info.tx_fifo_words, info.rx_fifo_words, info.rx_interrupt ? "yes" : "no");
        }
    }
}

/* ------------------------------------------------------------------ SPI (HI-3593) */
typedef struct {
    aieb_a429_device_t dev;
    aieb_a429_tx_t tx;
    aieb_a429_rx_t rx1;
    aieb_a429_rx_t rx2;
} spi_fx_t;

static spi_fx_t s_spi[3] = {
    { AIEB_A429_DEV_SPI1, AIEB_A429_TX_SPI1, AIEB_A429_RX_SPI1_1, AIEB_A429_RX_SPI1_2 },
    { AIEB_A429_DEV_SPI2, AIEB_A429_TX_SPI2, AIEB_A429_RX_SPI2_1, AIEB_A429_RX_SPI2_2 },
    { AIEB_A429_DEV_SPI3, AIEB_A429_TX_SPI3, AIEB_A429_RX_SPI3_1, AIEB_A429_RX_SPI3_2 },
};

static bool spi_open(tk_ctx_t *t, const spi_fx_t *f, aieb_a429_speed_t sp, bool par_gen, bool par_chk)
{
    const aieb_a429_tx_config_t tc = { sp, par_gen, 0u };
    const aieb_a429_rx_config_t rc = { sp, par_chk };

    return tk_check(t, aieb_hal_a429_tx_open(f->tx, &tc) == AIEB_OK, "tx_open") &&
           tk_check(t, aieb_hal_a429_rx_open(f->rx1, &rc) == AIEB_OK, "rx_open RX1") &&
           tk_check(t, aieb_hal_a429_rx_open(f->rx2, &rc) == AIEB_OK, "rx_open RX2") &&
           tk_check(t, aieb_hal_a429_set_loopback(f->dev, true) == AIEB_OK, "set_loopback");
}

static void spi_close(const spi_fx_t *f)
{
    (void)aieb_hal_a429_set_loopback(f->dev, false);
    (void)aieb_hal_a429_rx_close(f->rx1);
    (void)aieb_hal_a429_rx_close(f->rx2);
    (void)aieb_hal_a429_tx_close(f->tx);
}

static void spi_selftest(tk_ctx_t *t, const spi_fx_t *f, aieb_a429_speed_t sp, uint32_t n, uint32_t tmo)
{
    uint32_t r1[NW];
    uint32_t r2[NW];
    aieb_a429_rx_status_t s1;

    if (!spi_open(t, f, sp, false, false)) {
        spi_close(f);
        return;
    }
    for (uint32_t i = 0u; i < n; i++) {
        tk_check(t, aieb_hal_a429_transmit(f->tx, s_pat[i]) == AIEB_OK, "transmit %u", i);
    }
    uint32_t c1 = collect(f->rx1, r1, n, tmo);
    uint32_t c2 = collect(f->rx2, r2, n, tmo);
    tk_check(t, c1 == n && count_equal(r1, s_pat, n, false) == n, "RX1: %u/%u words correct", count_equal(r1, s_pat, c1, false), n);
    tk_check(t, c2 == n && count_equal(r2, s_pat, n, true) == n, "RX2 (complement): %u/%u correct", count_equal(r2, s_pat, c2, true), n);
    if (aieb_hal_a429_rx_get_status(f->rx1, &s1) == AIEB_OK) {
        tk_check(t, s1.dropped == 0u && s1.bus_errors == 0u, "RX1 dropped=%u bus_errors=%u", s1.dropped, s1.bus_errors);
    }
    tk_info(t, "%s speed: RX1 %u/%u, RX2 %u/%u (interrupt-driven: words delivered by RxINT)",
            sp == AIEB_A429_SPEED_HIGH ? "high" : "low", c1, n, c2, n);
    spi_close(f);
}

static void tc_spi_hs(tk_ctx_t *t, void *arg) { spi_selftest(t, (const spi_fx_t *)arg, AIEB_A429_SPEED_HIGH, NW, 50u); }
static void tc_spi_ls(tk_ctx_t *t, void *arg) { spi_selftest(t, (const spi_fx_t *)arg, AIEB_A429_SPEED_LOW, 2u, 100u); }

static void tc_0405_spi_parity(tk_ctx_t *t, void *arg)
{
    const spi_fx_t *f = &s_spi[0];
    const uint32_t w = 0x7234ABCDu;
    uint32_t r1 = 0u;
    uint32_t r2 = 0u;

    (void)arg;
    if (spi_open(t, f, AIEB_A429_SPEED_HIGH, true, true)) {
        (void)aieb_hal_a429_transmit(f->tx, w);
        tk_check(t, collect(f->rx1, &r1, 1u, 20u) == 1u && r1 == (w & 0x7FFFFFFFu),
                 "parity generated: RX1 must flag OK (bit 32 = 0), got %08X", r1);
        tk_check(t, collect(f->rx2, &r2, 1u, 20u) == 1u && r2 == ((~w) & 0x7FFFFFFFu),
                 "parity generated: RX2 must flag OK, got %08X", r2);
    }
    spi_close(f);
    if (spi_open(t, f, AIEB_A429_SPEED_HIGH, false, true)) {
        (void)aieb_hal_a429_transmit(f->tx, 0x00000003u);           /* even parity, sent as is */
        tk_check(t, collect(f->rx1, &r1, 1u, 20u) == 1u && r1 == 0x80000003u,
                 "even parity: RX1 must flag the error (bit 32 = 1), got %08X", r1);
    }
    spi_close(f);
}

/* ------------------------------------------------------------------ PL (IP core) */
static void pl_close_all(void)
{
    (void)aieb_hal_a429_set_loopback(AIEB_A429_DEV_PL, false);
    (void)aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_PL1, NULL, 0u);
    (void)aieb_hal_a429_rx_close(AIEB_A429_RX_PL1);
    (void)aieb_hal_a429_rx_close(AIEB_A429_RX_PL2);
    (void)aieb_hal_a429_tx_close(AIEB_A429_TX_PL1);
    (void)aieb_hal_a429_tx_close(AIEB_A429_TX_PL2);
}

static bool pl_open(tk_ctx_t *t, aieb_a429_speed_t sp, bool par_gen, uint8_t gap, bool par_chk)
{
    const aieb_a429_tx_config_t tc = { sp, par_gen, gap };
    const aieb_a429_rx_config_t rc = { sp, par_chk };
    bool ok = tk_check(t, aieb_hal_a429_set_loopback(AIEB_A429_DEV_PL, true) == AIEB_OK, "loopback") &&
              tk_check(t, aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &tc) == AIEB_OK, "tx_open TX1") &&
              tk_check(t, aieb_hal_a429_tx_open(AIEB_A429_TX_PL2, &tc) == AIEB_OK, "tx_open TX2") &&
              tk_check(t, aieb_hal_a429_rx_open(AIEB_A429_RX_PL1, &rc) == AIEB_OK, "rx_open RX1") &&
              tk_check(t, aieb_hal_a429_rx_open(AIEB_A429_RX_PL2, &rc) == AIEB_OK, "rx_open RX2");
    /* receiver synchronisation (aieb_hal_arinc429.h, AIEB-FPGA-REQ-0012): the receivers accept
     * the first word after 1.5 bit times of NULL; wait 3 bit times before the first word */
    io_delay_us(sp == AIEB_A429_SPEED_HIGH ? 30u : 240u);
    return ok;
}

/* Sends n words on both transmitters; checks order/content on both receivers and the time
 * the n words of TX1 needed (expected n x (32 + gap) bit times). */
static void pl_loopback(tk_ctx_t *t, aieb_a429_speed_t sp, uint8_t gap, uint32_t n)
{
    uint32_t r1[16];
    uint32_t r2[16];
    uint32_t tx[16];
    uint32_t bit_ns = (sp == AIEB_A429_SPEED_HIGH) ? 10000u : 80000u;
    uint32_t gbits = (gap == 0u) ? 4u : gap;
    uint32_t expect_us = (n * (32u + gbits) * bit_ns) / 1000u;

    if (pl_open(t, sp, false, gap, false)) {
        for (uint32_t i = 0u; i < n; i++) {
            tx[i] = a429_make((uint8_t)(0200u + i), (uint8_t)(i & 3u), i * 0x1111u, 3u);
        }
        uint32_t t0 = io_time_us();
        for (uint32_t i = 0u; i < n; i++) {
            (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, tx[i]);
            (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL2, ~tx[i]);
        }
        uint32_t c1 = collect(AIEB_A429_RX_PL1, r1, n, 2u * expect_us / 1000u + 20u);
        uint32_t el = io_time_us() - t0;
        uint32_t c2 = collect(AIEB_A429_RX_PL2, r2, n, 20u);
        tk_check(t, c1 == n && count_equal(r1, tx, n, false) == n, "RX1: %u/%u correct", count_equal(r1, tx, c1, false), n);
        tk_check(t, c2 == n && count_equal(r2, tx, n, true) == n, "RX2: %u/%u correct", count_equal(r2, tx, c2, true), n);
        if (!s_quiet) {
            tk_info(t, "%u words: %u us measured, %u us expected (%u bit times per word)", n, el, expect_us, 32u + gbits);
        }
        if (!s_quiet || c1 != n || c2 != n) {
            aieb_a429_tx_status_t ts;
            aieb_a429_rx_status_t rs;
            if (aieb_hal_a429_tx_get_status(AIEB_A429_TX_PL1, &ts) == AIEB_OK &&
                aieb_hal_a429_rx_get_status(AIEB_A429_RX_PL1, &rs) == AIEB_OK) {
                tk_info(t, "TX1 sent %u full %u idle %u | RX1 received %u frame_err %u parity_err %u ovf %u",
                        ts.sent, ts.fifo_full, ts.idle ? 1u : 0u, rs.received, rs.frame_errors,
                        rs.parity_errors, rs.hw_overflow);
            }
        }
        tk_check(t, el >= (expect_us * 85u) / 100u && el <= (expect_us * 115u) / 100u + 200u,
                 "transfer time outside +-15%%: bit timing or gap wrong");
    }
    pl_close_all();
}

static void tc_0406_pl_hs(tk_ctx_t *t, void *arg) { (void)arg; pl_loopback(t, AIEB_A429_SPEED_HIGH, 0u, 16u); }
static void tc_0407_pl_ls(tk_ctx_t *t, void *arg) { (void)arg; pl_loopback(t, AIEB_A429_SPEED_LOW, 0u, 4u); }
static void tc_0411_pl_gap(tk_ctx_t *t, void *arg) { (void)arg; pl_loopback(t, AIEB_A429_SPEED_HIGH, 16u, 8u); }

static void tc_0408_pl_label_filter(tk_ctx_t *t, void *arg)
{
    const uint8_t keep[1] = { 0310u };
    uint32_t r[4];

    (void)arg;
    if (pl_open(t, AIEB_A429_SPEED_HIGH, false, 0u, false) &&
        tk_check(t, aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_PL1, keep, 1u) == AIEB_OK, "label filter")) {
        (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, a429_make(0310u, 0u, 1u, 0u));
        (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, a429_make(0311u, 0u, 2u, 0u));
        (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, a429_make(0310u, 0u, 3u, 0u));
        uint32_t c = collect(AIEB_A429_RX_PL1, r, 3u, 20u);
        tk_check(t, c == 2u && a429_data(r[0]) == 1u && a429_data(r[1]) == 3u,
                 "filter 310: expected 2 words (data 1, 3), got %u", c);
    }
    pl_close_all();
}

static void tc_0409_pl_parity_check(tk_ctx_t *t, void *arg)
{
    aieb_a429_rx_status_t st;
    uint32_t r[2];

    (void)arg;
    if (pl_open(t, AIEB_A429_SPEED_HIGH, false, 0u, true)) {
        (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, 0x00000003u);     /* even: dropped */
        (void)aieb_hal_a429_transmit(AIEB_A429_TX_PL1, 0x00000007u);     /* odd: kept */
        uint32_t c = collect(AIEB_A429_RX_PL1, r, 2u, 20u);
        tk_check(t, c == 1u && r[0] == 0x00000007u, "only the odd-parity word expected (got %u)", c);
        tk_check(t, aieb_hal_a429_rx_get_status(AIEB_A429_RX_PL1, &st) == AIEB_OK && st.parity_errors == 1u,
                 "parity_errors = %u (expected 1)", st.parity_errors);
    }
    pl_close_all();
}

static void tc_0410_pl_fifo_full(tk_ctx_t *t, void *arg)
{
    aieb_a429_tx_status_t st;
    uint32_t ok = 0u;
    uint32_t full = 0u;

    (void)arg;
    if (pl_open(t, AIEB_A429_SPEED_LOW, false, 0u, false)) {
        for (uint32_t i = 0u; i < 40u; i++) {
            aieb_status_t s = aieb_hal_a429_transmit(AIEB_A429_TX_PL1, i);
            ok += (s == AIEB_OK) ? 1u : 0u;
            full += (s == AIEB_ERR_FULL) ? 1u : 0u;
        }
        tk_check(t, ok >= 32u && ok <= 34u && ok + full == 40u, "accepted %u, FIFO full %u", ok, full);
        tk_check(t, aieb_hal_a429_tx_get_status(AIEB_A429_TX_PL1, &st) == AIEB_OK && st.fifo_full == full,
                 "fifo_full counter %u", st.fifo_full);
        tk_info(t, "low speed, 40 words written back-to-back: %u accepted, %u rejected with AIEB_ERR_FULL", ok, full);
    }
    pl_close_all();
}

/* ------------------------------------------------------------------ RS-422 */
static void tc_0412_rs422_baud(tk_ctx_t *t, void *arg)
{
    static const uint32_t bauds[2] = { 115200u, 921600u };

    (void)arg;
    for (uint32_t ch = 0u; ch < 2u; ch++) {
        for (uint32_t b = 0u; b < 2u; b++) {
            const aieb_rs422_config_t c = { bauds[b] };
            uint32_t actual = 0u;
            aieb_status_t st = aieb_hal_rs422_open((aieb_rs422_t)ch, &c, &actual);
            uint32_t dev = (actual > bauds[b]) ? actual - bauds[b] : bauds[b] - actual;
            tk_check(t, st == AIEB_OK && dev * 100u <= bauds[b], "CH%u %u baud: %s, actual %u",
                     ch + 2u, bauds[b], aieb_status_str(st), actual);
            (void)aieb_hal_rs422_close((aieb_rs422_t)ch);
        }
    }
}

static uint32_t rs422_path(aieb_rs422_t tx, aieb_rs422_t rx, uint32_t *bad)
{
    uint8_t frame[32];
    uint8_t got[32];
    uint32_t n = 0u;
    uint32_t t0;

    for (uint32_t i = 0u; i < sizeof(frame); i++) {
        frame[i] = (uint8_t)(0xA5u ^ (i * 37u));
    }
    (void)aieb_hal_rs422_flush_rx(rx);
    (void)aieb_hal_rs422_write_all(tx, frame, sizeof(frame), 50u);
    t0 = io_time_ms();
    while (n < sizeof(frame) && (uint32_t)(io_time_ms() - t0) < 50u) {
        size_t k = 0u;
        if (aieb_hal_rs422_read(rx, &got[n], sizeof(frame) - n, &k) == AIEB_OK) {
            n += (uint32_t)k;
        }
    }
    *bad = 0u;
    for (uint32_t i = 0u; i < n; i++) {
        *bad += (got[i] != frame[i]) ? 1u : 0u;
    }
    return n;
}

static void tc_0413_rs422_cross(tk_ctx_t *t, void *arg)
{
    const aieb_rs422_config_t c = { 115200u };
    uint32_t bad23 = 0u;
    uint32_t bad32 = 0u;

    (void)arg;
    if (aieb_hal_rs422_open(AIEB_RS422_CH2, &c, NULL) != AIEB_OK ||
        aieb_hal_rs422_open(AIEB_RS422_CH3, &c, NULL) != AIEB_OK) {
        tk_check(t, false, "rs422_open failed");
    } else {
        uint32_t n23 = rs422_path(AIEB_RS422_CH2, AIEB_RS422_CH3, &bad23);
        uint32_t n32 = rs422_path(AIEB_RS422_CH3, AIEB_RS422_CH2, &bad32);
        if (n23 == 0u && n32 == 0u) {
            tk_skip(t, "no data on either path: RS-422 cross cable (CH2 <-> CH3) not fitted");
        } else {
            tk_check(t, n23 == 32u && bad23 == 0u, "CH2 -> CH3: %u/32 bytes, %u wrong", n23, bad23);
            tk_check(t, n32 == 32u && bad32 == 0u, "CH3 -> CH2: %u/32 bytes, %u wrong", n32, bad32);
        }
    }
    (void)aieb_hal_rs422_close(AIEB_RS422_CH2);
    (void)aieb_hal_rs422_close(AIEB_RS422_CH3);
}

/* ------------------------------------------------------------------ platform delays */
static void tc_0415_delay_minimum(tk_ctx_t *t, void *arg)
{
    uint32_t short_ms = 0u;
    uint32_t short_us = 0u;
    uint32_t min_ms = 0xFFFFFFFFu;
    uint32_t min_us = 0xFFFFFFFFu;

    (void)arg;
    for (uint32_t i = 0u; i < 50u; i++) {
        io_delay_us(37u * i % 1000u);                 /* vary the phase against the 1 ms tick */
        uint32_t t0 = io_time_us();
        io_delay_ms(1u);
        uint32_t d_ms = io_time_us() - t0;
        t0 = io_time_us();
        io_delay_us(100u);
        uint32_t d_us = io_time_us() - t0;
        short_ms += (d_ms < 1000u) ? 1u : 0u;
        short_us += (d_us < 100u) ? 1u : 0u;
        min_ms = (d_ms < min_ms) ? d_ms : min_ms;
        min_us = (d_us < min_us) ? d_us : min_us;
    }
    tk_info(t, "io_delay_ms(1): shortest %u us; io_delay_us(100): shortest %u us (50 samples)", min_ms, min_us);
    tk_check(t, short_ms == 0u && short_us == 0u, "delays shorter than requested: %u (ms), %u (us)", short_ms, short_us);
}

/* ------------------------------------------------------------------ re-initialisation */
static void tc_0414_reinit(tk_ctx_t *t, void *arg)
{
    aieb_a429_device_info_t info;

    (void)arg;
    tk_check(t, aieb_hal_deinit() == AIEB_OK, "deinit");
    tk_check(t, !aieb_hal_is_initialized(), "still initialised after deinit");
    tk_check(t, aieb_hal_init(&s_port) == AIEB_OK, "re-init");
    tk_check(t, aieb_hal_a429_get_device_info(AIEB_A429_DEV_SPI1, &info) == AIEB_OK && info.present,
             "HI-3593 #1 not present after re-init");
    tk_check(t, aieb_hal_a429_get_device_info(AIEB_A429_DEV_PL, &info) == AIEB_OK && info.present,
             "IP core not present after re-init");
}

#if defined(AIEB_HW_STRESS)
/* Stress variant (target aieb_hw_stress): repeats the high-speed / low-speed internal loopback
 * pair to measure the reproducibility of a sporadic low-speed failure. Only failing iterations
 * are reported (the RAM log holds 8 KB). */
static void tc_stress(tk_ctx_t *t, void *arg)
{
    uint32_t failures = 0u;

    (void)arg;
    s_quiet = true;
    for (uint32_t k = 0u; k < AIEB_HW_STRESS; k++) {
        bool before = tk_failed(t);
        pl_loopback(t, AIEB_A429_SPEED_HIGH, 0u, 16u);
        pl_loopback(t, AIEB_A429_SPEED_LOW, 0u, 4u);
        if (tk_failed(t) && !before) {
            tk_info(t, "first failing iteration: %u", k);
        }
        failures += (tk_failed(t) && !before) ? 1u : 0u;
    }
    s_quiet = false;
    tk_info(t, "%u iterations of (16 words HS + 4 words LS) on TX1/TX2 -> RX1/RX2", AIEB_HW_STRESS);
}
#endif

int main(void)
{
    static const tk_case_t cases[] = {
        { "AIEB-TC-0400 HAL init and device presence", tc_0400_presence, NULL },
        { "AIEB-TC-0401 HI-3593 #1 SELFTEST loopback, high speed, RxINT", tc_spi_hs, (void *)&s_spi[0] },
        { "AIEB-TC-0402 HI-3593 #2 SELFTEST loopback, high speed, RxINT", tc_spi_hs, (void *)&s_spi[1] },
        { "AIEB-TC-0403 HI-3593 #3 SELFTEST loopback, high speed, RxINT", tc_spi_hs, (void *)&s_spi[2] },
        { "AIEB-TC-0404 HI-3593 #1 SELFTEST loopback, low speed", tc_spi_ls, (void *)&s_spi[0] },
        { "AIEB-TC-0405 HI-3593 parity generation and check", tc_0405_spi_parity, NULL },
        { "AIEB-TC-0406 IP core internal loopback, high speed, timing", tc_0406_pl_hs, NULL },
        { "AIEB-TC-0407 IP core internal loopback, low speed, timing", tc_0407_pl_ls, NULL },
        { "AIEB-TC-0408 IP core label filter", tc_0408_pl_label_filter, NULL },
        { "AIEB-TC-0409 IP core receive parity check", tc_0409_pl_parity_check, NULL },
        { "AIEB-TC-0410 IP core transmit FIFO full", tc_0410_pl_fifo_full, NULL },
        { "AIEB-TC-0411 IP core inter-word gap 16 bit times", tc_0411_pl_gap, NULL },
        { "AIEB-TC-0412 RS-422 baud rates 115200 / 921600", tc_0412_rs422_baud, NULL },
        { "AIEB-TC-0413 RS-422 external cross loopback CH2 <-> CH3", tc_0413_rs422_cross, NULL },
        { "AIEB-TC-0414 HAL deinit and re-init on hardware", tc_0414_reinit, NULL },
        { "AIEB-TC-0415 platform delay minimum duration", tc_0415_delay_minimum, NULL },
    };
    tk_summary_t sum = { 0u, 0u, 0u };
    aieb_status_t st;

    aieb_port_sf2_init(&s_port);
    console_tee_init(&s_tee, aieb_port_sf2_console());
    console_init(&s_tee);
    console_printf("\r\n== AIEB HAL hardware test (AIEB-TC-0400..0416) ==\r\n");
    st = aieb_hal_init(&s_port);
    console_printf("aieb_hal_init: %s\r\n", aieb_status_str(st));
#if defined(AIEB_HW_STRESS)
    {
        static const tk_case_t stress[] = { { "AIEB-TC-0416 IP core loopback HS/LS pairs, 100 iterations", tc_stress, NULL } };
        (void)cases;
        tk_run_suite("AIEB HAL stress", stress, TK_COUNT(stress), &sum);
    }
#else
    tk_run_suite("AIEB HAL on hardware", cases, TK_COUNT(cases), &sum);
#endif
    tk_print_summary(&sum);
    console_tee_mark_done();
    for (;;) {
    }
}
