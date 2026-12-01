#include "a429ip_tests.h"
#include "a429/a429_word.h"
#include "io/io_time.h"

/* Word time = (32 bits + gap) bit times; gap = 4 bits (core default) */
#define WORD_BITS_WITH_GAP   36u
#define HS_BIT_NS            10000u      /* 100 kbit/s */
#define LS_BIT_NS            80000u      /* 12.5 kbit/s */
#define HS_WORDS             8u
#define LS_WORDS             4u
#define TIMING_TOL_PCT       15u

static const a429ip_tx_config_t TX_HS = { true, false, 4u };
static const a429ip_tx_config_t TX_LS = { false, false, 4u };
static const a429ip_rx_config_t RX_HS = { true, false };
static const a429ip_rx_config_t RX_LS = { false, false };

/* After a receiver is enabled it synchronises on the first gap: it needs 1.5 bit times of NULL
 * before the first word, otherwise that word is ignored. Wait 3 bit times. */
static void rx_settle(bool high_speed)
{
    io_delay_us(high_speed ? 30u : 240u);
}

static bool require_present(tk_ctx_t *t, const a429ip_fixture_t *fx)
{
    if (!fx->present) {
        tk_skip(t, "ARINC 429 IP core not present (presence test failed)");
        return false;
    }
    return true;
}

/* Drains every receiver FIFO and clears the error flags */
static void flush_rx(const a429ip_fixture_t *fx)
{
    for (uint32_t r = 0; r < fx->n_rx; r++) {
        uint32_t w;
        for (uint32_t i = 0; i < 256u && a429ip_rx_read(fx->dev, r, &w); i++) {
        }
        a429ip_rx_clear_errors(fx->dev, r, A429IP_RXS_ERRORS);
    }
}

/* Waits until the transmitter is idle and the last word has been decoded (gap detection);
 * returns the elapsed time in us, or 0 on timeout. */
static uint32_t wait_tx_done(const a429ip_t *d, uint32_t ch, uint32_t t0_us, uint32_t timeout_ms,
                             bool high_speed)
{
    uint32_t start_ms = io_time_ms();
    while (!a429ip_tx_idle(d, ch)) {
        if (io_time_ms() - start_ms > timeout_ms) {
            return 0u;
        }
    }
    uint32_t elapsed = io_time_us() - t0_us;
    /* the receiver closes a word after 1.5 bit times of NULL: allow it to finish */
    io_delay_us(high_speed ? 50u : 400u);
    return (elapsed != 0u) ? elapsed : 1u;
}

static uint32_t test_word(uint32_t ch, uint32_t i)
{
    static const uint8_t labels[] = { 0201u, 0202u, 0310u, 0001u, 0105u, 0240u, 0377u, 0017u };
    return a429_make(labels[i % 8u], (uint8_t)((ch + i) & 3u), (0x12345u + 0x1111u * i + 0x10000u * ch) & 0x7FFFFu,
                     (uint8_t)(i & 3u));
}

/* ------------------------------------------------------------------ presence */
void a429ip_test_presence(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;
    static const uint32_t patterns[] = { 0x00000000u, 0xFFFFFFFFu, 0xA5A5A5A5u, 0x5A5A5A5Au, 0x12345678u };
    uint32_t id = a429ip_id(fx->dev);

    fx->present = false;
    tk_info(t, "ID=0x%08X CFG: %u TX, %u RX, TX FIFO %u, RX FIFO %u words", id,
            a429ip_num_tx(fx->dev), a429ip_num_rx(fx->dev), a429ip_tx_fifo_depth(fx->dev),
            a429ip_rx_fifo_depth(fx->dev));
    if (!tk_check(t, id == A429IP_ID_VALUE, "ID 0x%08X, expected 0x%08X (bitstream without the IP core?)",
                  id, A429IP_ID_VALUE)) {
        return;
    }
    tk_check(t, a429ip_num_tx(fx->dev) == fx->n_tx && a429ip_num_rx(fx->dev) == fx->n_rx,
             "channel count %u TX / %u RX, expected %u / %u", a429ip_num_tx(fx->dev),
             a429ip_num_rx(fx->dev), fx->n_tx, fx->n_rx);
    for (uint32_t i = 0; i < TK_COUNT(patterns); i++) {
        a429ip_scratch_write(fx->dev, patterns[i]);
        uint32_t v = a429ip_scratch_read(fx->dev);
        tk_check(t, v == patterns[i], "SCRATCH wrote 0x%08X read 0x%08X", patterns[i], v);
    }
    for (uint32_t b = 0; b < 32u; b++) {
        a429ip_scratch_write(fx->dev, 1u << b);
        if (!tk_check(t, a429ip_scratch_read(fx->dev) == (1u << b), "SCRATCH walking one: bit %u", b)) {
            break;
        }
    }
    a429ip_reset(fx->dev);
    fx->present = !tk_failed(t);
}

/* ------------------------------------------------------------------ loopback */
static void loopback_pair(tk_ctx_t *t, const a429ip_fixture_t *fx, uint32_t ch, bool hs)
{
    const a429ip_t *d = fx->dev;
    uint32_t n = hs ? HS_WORDS : LS_WORDS;
    uint32_t sent[HS_WORDS];
    const char *spd = hs ? "100k" : "12.5k";

    flush_rx(fx);
    for (uint32_t r = 0; r < fx->n_rx; r++) {
        a429ip_rx_enable(d, r, hs ? &RX_HS : &RX_LS);
    }
    rx_settle(hs);
    /* The FIFO is filled right after enabling (much faster than one word time), so the words go
     * out back to back and the elapsed time is n word times. */
    for (uint32_t i = 0; i < n; i++) {
        sent[i] = test_word(ch, i);
    }
    uint32_t t0 = io_time_us();
    a429ip_tx_enable(d, ch, hs ? &TX_HS : &TX_LS);
    for (uint32_t i = 0; i < n; i++) {
        (void)a429ip_tx_write(d, ch, sent[i]);
    }
    uint32_t us = wait_tx_done(d, ch, t0, 200u, hs);
    if (!tk_check(t, us != 0u, "TX%u @ %s: transmitter did not finish", ch + 1u, spd)) {
        return;
    }

    uint32_t got = 0u, wrong = 0u;
    uint32_t w;
    while (a429ip_rx_read(d, ch, &w)) {
        if (got < n && w != sent[got]) {
            if (wrong == 0u) {
                tk_info(t, "TX%u @ %s word %u: sent %08X received %08X", ch + 1u, spd, got, sent[got], w);
            }
            wrong++;
        }
        got++;
    }
    uint32_t st = a429ip_rx_status(d, ch);
    tk_check(t, got == n && wrong == 0u, "TX%u -> RX%u @ %s: %u/%u words, %u wrong", ch + 1u, ch + 1u,
             spd, got, n, wrong);
    tk_check(t, (st & A429IP_RXS_ERRORS) == 0u, "RX%u @ %s error flags 0x%03X", ch + 1u, spd,
             st & A429IP_RXS_ERRORS);
    for (uint32_t r = 0; r < fx->n_rx; r++) {
        if (r != ch) {
            uint32_t other = A429IP_STAT_COUNT(a429ip_rx_status(d, r));
            tk_check(t, other == 0u, "RX%u received %u words from TX%u (cross-talk)", r + 1u, other, ch + 1u);
        }
    }

    /* Timing: n words of 36 bit times (the last gap is included in "idle") */
    uint32_t expect_us = (n * WORD_BITS_WITH_GAP * (hs ? HS_BIT_NS : LS_BIT_NS)) / 1000u;
    uint32_t tol = expect_us * TIMING_TOL_PCT / 100u;
    tk_info(t, "TX%u @ %s: %u words in %u us (expected %u us)", ch + 1u, spd, n, us, expect_us);
    tk_check(t, us + tol >= expect_us && us <= expect_us + tol,
             "TX%u @ %s word timing %u us, expected %u us +/- %u%%", ch + 1u, spd, us, expect_us,
             TIMING_TOL_PCT);
    a429ip_tx_disable(d, ch);
}

void a429ip_test_loopback(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;

    if (!require_present(t, fx)) {
        return;
    }
    a429ip_reset(fx->dev);
    a429ip_set_loopback(fx->dev, true);
    for (uint32_t ch = 0; ch < fx->n_tx && ch < fx->n_rx; ch++) {
        loopback_pair(t, fx, ch, true);
        loopback_pair(t, fx, ch, false);
    }
    a429ip_reset(fx->dev);
}

/* ------------------------------------------------------------------ parity */
static bool send_one(const a429ip_fixture_t *fx, uint32_t ch, uint32_t word)
{
    uint32_t t0 = io_time_us();
    if (!a429ip_tx_write(fx->dev, ch, word)) {
        return false;
    }
    return wait_tx_done(fx->dev, ch, t0, 50u, true) != 0u;
}

void a429ip_test_parity(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;
    const a429ip_t *d = fx->dev;
    const a429ip_rx_config_t check_on = { true, true };
    uint32_t good = a429_make(0152u, 1u, 0x0ABCDu, 3u);
    uint32_t bad = good ^ 0x80000000u;           /* even parity */
    uint32_t w = 0u;

    if (!require_present(t, fx)) {
        return;
    }
    a429ip_reset(d);
    a429ip_set_loopback(d, true);
    a429ip_tx_enable(d, 0u, &TX_HS);

    a429ip_rx_enable(d, 0u, &check_on);
    rx_settle(true);
    send_one(fx, 0u, bad);
    uint32_t st = a429ip_rx_status(d, 0u);
    tk_check(t, A429IP_STAT_COUNT(st) == 0u && (st & A429IP_RXS_PERR) != 0u,
             "check on: bad-parity word dropped and PERR set (count %u, flags 0x%03X)",
             A429IP_STAT_COUNT(st), st & A429IP_RXS_ERRORS);
    a429ip_rx_clear_errors(d, 0u, A429IP_RXS_ERRORS);
    tk_check(t, (a429ip_rx_status(d, 0u) & A429IP_RXS_PERR) == 0u, "PERR cleared by writing 1");
    send_one(fx, 0u, good);
    tk_check(t, a429ip_rx_read(d, 0u, &w) && w == good, "check on: good word delivered (%08X)", w);

    a429ip_rx_enable(d, 0u, &RX_HS);              /* check off */
    rx_settle(true);
    send_one(fx, 0u, bad);
    bool got = a429ip_rx_read(d, 0u, &w);
    tk_check(t, got && w == bad && !a429_parity_ok(w),
             "check off: bad-parity word delivered as is and a429_parity_ok() = false (%08X)", w);
    a429ip_reset(d);
}

/* ------------------------------------------------------------------ label filter */
void a429ip_test_label_filter(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;
    const a429ip_t *d = fx->dev;
    static const uint8_t labels[] = { 0201u, 0202u, 0310u, 0001u, 0377u };
    uint32_t allow[8];
    uint32_t w;

    if (!require_present(t, fx)) {
        return;
    }
    a429ip_reset(d);
    a429ip_set_loopback(d, true);
    a429ip_tx_enable(d, 0u, &TX_HS);
    a429ip_rx_enable(d, 0u, &RX_HS);
    rx_settle(true);
    a429ip_label_filter_clear(allow);
    a429ip_label_filter_add(allow, 0201u);
    a429ip_label_filter_add(allow, 0310u);
    a429ip_rx_set_label_filter(d, 0u, allow, true);

    for (uint32_t i = 0; i < TK_COUNT(labels); i++) {
        send_one(fx, 0u, a429_make(labels[i], 0u, i, 0u));
    }
    uint32_t got = 0u, bad = 0u;
    while (a429ip_rx_read(d, 0u, &w)) {
        uint8_t l = a429_label(w);
        if (l != 0201u && l != 0310u) {
            bad++;
        }
        got++;
    }
    tk_check(t, got == 2u && bad == 0u, "filter {201, 310}: %u words passed, %u not allowed", got, bad);

    a429ip_rx_set_label_filter(d, 0u, allow, false);
    for (uint32_t i = 0; i < TK_COUNT(labels); i++) {
        send_one(fx, 0u, a429_make(labels[i], 0u, i, 0u));
    }
    got = 0u;
    while (a429ip_rx_read(d, 0u, &w)) {
        got++;
    }
    tk_check(t, got == TK_COUNT(labels), "filter off: %u/%u words passed", got, (uint32_t)TK_COUNT(labels));
    a429ip_reset(d);
}

/* ------------------------------------------------------------------ TX FIFO */
void a429ip_test_tx_fifo(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;
    const a429ip_t *d = fx->dev;
    uint32_t depth;

    if (!require_present(t, fx)) {
        return;
    }
    depth = a429ip_tx_fifo_depth(d);
    for (uint32_t ch = 0; ch < fx->n_tx; ch++) {
        uint32_t accepted = 0u;
        a429ip_tx_disable(d, ch);
        for (uint32_t i = 0; i < depth + 4u; i++) {
            if (a429ip_tx_write(d, ch, test_word(ch, i))) {
                accepted++;
            }
        }
        uint32_t st = a429ip_tx_status(d, ch);
        tk_check(t, accepted == depth && (st & A429IP_TXS_FULL) != 0u && (st & A429IP_TXS_OVF) == 0u,
                 "TX%u: %u words accepted (depth %u), full %u, overflow flag %u", ch + 1u, accepted,
                 depth, (st & A429IP_TXS_FULL) ? 1u : 0u, (st & A429IP_TXS_OVF) ? 1u : 0u);
        tk_check(t, A429IP_STAT_COUNT(st) == depth, "TX%u count %u", ch + 1u, A429IP_STAT_COUNT(st));
        a429ip_tx_disable(d, ch);
        st = a429ip_tx_status(d, ch);
        tk_check(t, (st & A429IP_TXS_EMPTY) != 0u, "TX%u emptied by disable (STAT 0x%08X)", ch + 1u, st);
    }
}

/* ------------------------------------------------------------------ interrupt RX */
void a429ip_test_irq_rx(tk_ctx_t *t, void *arg)
{
    a429ip_fixture_t *fx = (a429ip_fixture_t *)arg;
    const a429ip_t *d = fx->dev;
    const uint32_t n = 16u;

    if (!require_present(t, fx)) {
        return;
    }
    a429ip_reset(d);
    a429ip_set_loopback(d, true);
    for (uint32_t ch = 0; ch < fx->n_rx; ch++) {
        a429ip_rxq_clear(fx->rxq[ch]);
        a429ip_rx_enable(d, ch, &RX_HS);
    }
    rx_settle(true);
    fx->irq_ctl(true);
    for (uint32_t ch = 0; ch < fx->n_tx; ch++) {
        a429ip_tx_enable(d, ch, &TX_HS);
        for (uint32_t i = 0; i < n; i++) {
            (void)a429ip_tx_write(d, ch, test_word(ch, i));
        }
    }
    uint32_t t0 = io_time_ms();
    for (uint32_t ch = 0; ch < fx->n_tx; ch++) {
        while (!a429ip_tx_idle(d, ch) && io_time_ms() - t0 < 100u) {
        }
    }
    io_delay_us(100u);
    fx->irq_ctl(false);

    for (uint32_t ch = 0; ch < fx->n_rx && ch < fx->n_tx; ch++) {
        a429ip_rxq_t *q = fx->rxq[ch];
        uint32_t got = 0u, wrong = 0u, w;
        while (a429ip_rxq_pop(q, &w)) {
            if (w != test_word(ch, got)) {
                wrong++;
            }
            got++;
        }
        tk_info(t, "RX%u: %u words via interrupt, errors ovf %u parity %u frame %u", ch + 1u, q->words,
                q->err_overflow, q->err_parity, q->err_frame);
        tk_check(t, got == n && wrong == 0u, "RX%u queue: %u/%u words, %u wrong", ch + 1u, got, n, wrong);
        tk_check(t, A429IP_STAT_COUNT(a429ip_rx_status(d, ch)) == 0u, "RX%u hardware FIFO drained by the interrupt",
                 ch + 1u);
        tk_check(t, q->err_overflow == 0u && q->err_frame == 0u && a429ip_rxq_dropped(q) == 0u,
                 "RX%u no errors / drops", ch + 1u);
    }
    a429ip_reset(d);
}
