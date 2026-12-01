#include "hi3593_tests.h"
#include "io/io_time.h"

#define LB_WORDS 8u

/* ---------------------------------------------------------------- helpers
 * SPI errors are not checked one by one: the io statuses are OR-ed and checked once at the end. */
typedef struct {
    const hi3593_t *dev;
    io_status_t st;
} acc_t;

static uint8_t rd8(acc_t *a, uint8_t op)
{
    uint8_t v = 0xEEu;
    a->st |= hi3593_read_reg(a->dev, op, &v);
    return v;
}

static void wr8(acc_t *a, uint8_t op, uint8_t v)
{
    a->st |= hi3593_write_reg(a->dev, op, v);
}

static void cmd(acc_t *a, uint8_t op)
{
    a->st |= hi3593_command(a->dev, op);
}

static void restore_defaults(acc_t *a, uint8_t aclk_div)
{
    wr8(a, HI3593_OP_W_TCR, 0x00u);
    wr8(a, HI3593_OP_W_RX1CR, 0x00u);
    wr8(a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(a, HI3593_OP_W_FLAGINT, 0x00u);
    wr8(a, HI3593_OP_W_ACLKDIV, aclk_div);
    cmd(a, HI3593_OP_SOFT_RESET);
}

/* ---------------------------------------------------------------- presence */
void hi3593_test_presence(tk_ctx_t *t, void *arg)
{
    hi3593_fixture_t *f = (hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    uint8_t tsr[3];

    f->present = false;
    for (uint32_t i = 0; i < 3u; i++) {
        tsr[i] = rd8(&a, HI3593_OP_R_TSR);
    }
    tk_info(t, "TSR = %02X %02X %02X (expected 01)", tsr[0], tsr[1], tsr[2]);

    if (!tk_check(t, a.st == IO_OK, "SPI transfer error (%d)", (int)a.st)) {
        return;
    }
    if (tsr[0] == 0xFFu) {
        tk_check(t, false, "no response: MISO always 1. Board connected? Check CS_N / MISO / GND / 3V3");
        return;
    }
    if (tsr[0] == 0x00u) {
        tk_check(t, false, "MISO stuck at 0: device supply, MISO short or missing SCK?");
        return;
    }
    tk_check(t, tsr[0] == tsr[1] && tsr[1] == tsr[2], "inconsistent reads (contact/timing?)");
    tk_check(t, (tsr[0] & HI3593_TSR_ZERO_MASK) == 0u, "TSR bits 7..3 must be zero");
    tk_check(t, tsr[0] == HI3593_TSR_IDLE, "TX FIFO must be empty (after reset)");
    f->present = !tk_failed(t);
}

/* ---------------------------------------------------------------- registers */
typedef struct {
    const char *name;
    uint8_t w;
    uint8_t r;
} reg_t;

static const reg_t s_regs[] = {
    { "TCR",     HI3593_OP_W_TCR,     HI3593_OP_R_TCR },
    { "RX1CR",   HI3593_OP_W_RX1CR,   HI3593_OP_R_RX1CR },
    { "RX2CR",   HI3593_OP_W_RX2CR,   HI3593_OP_R_RX2CR },
    { "FLAGINT", HI3593_OP_W_FLAGINT, HI3593_OP_R_FLAGINT },
};
static const uint8_t s_patterns[] = { 0x55u, 0xAAu, 0xFFu, 0x00u, 0x01u, 0x80u, 0x3Cu, 0xC3u };

void hi3593_test_registers(tk_ctx_t *t, void *arg)
{
    const hi3593_fixture_t *f = (const hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    uint32_t writes = 0u;
    uint32_t bad = 0u;

    if (!f->present) {
        tk_skip(t, "device not responding (presence test)");
        return;
    }

    for (uint32_t r = 0; r < sizeof(s_regs) / sizeof(s_regs[0]); r++) {
        for (uint32_t p = 0; p < sizeof(s_patterns); p++) {
            wr8(&a, s_regs[r].w, s_patterns[p]);
            uint8_t v = rd8(&a, s_regs[r].r);
            writes++;
            if (v != s_patterns[p]) {
                if (bad < 4u) {
                    tk_check(t, false, "%s: wrote %02X, read %02X", s_regs[r].name,
                             s_patterns[p], v);
                }
                bad++;
            }
        }
    }
    /* ACLKDIV: only valid divider values (bits 4..1) */
    for (uint8_t d = 0x00u; d <= 0x10u; d = (uint8_t)(d + 0x02u)) {
        wr8(&a, HI3593_OP_W_ACLKDIV, d);
        uint8_t v = rd8(&a, HI3593_OP_R_ACLKDIV);
        writes++;
        if (v != d) {
            if (bad < 4u) {
                tk_check(t, false, "ACLKDIV: wrote %02X, read %02X", d, v);
            }
            bad++;
        }
    }
    restore_defaults(&a, f->aclk_div);
    tk_check(t, bad == 0u, "%u/%u write/read-back errors", bad, writes);
    if (bad == 0u) {
        tk_info(t, "%u write/read-back correct (TCR, RX1CR, RX2CR, FLAGINT, ACLKDIV)", writes);
    }

    /* CS isolation: write a marker to this device's RX1CR; it must not appear in the others */
    if (f->peers != NULL && f->n_peers > 0u) {
        uint32_t leaks = 0u;
        wr8(&a, HI3593_OP_W_RX1CR, 0xA5u);
        for (uint32_t i = 0; i < f->n_peers; i++) {
            const hi3593_fixture_t *p = &f->peers[i];
            if (p->dev == f->dev || !p->present) {
                continue;
            }
            uint8_t v = 0u;
            a.st |= hi3593_read_reg(p->dev, HI3593_OP_R_RX1CR, &v);
            if (v == 0xA5u) {
                tk_check(t, false, "CS isolation: value written to %s also seen in %s",
                         f->name, p->name);
                leaks++;
            }
        }
        wr8(&a, HI3593_OP_W_RX1CR, 0x00u);
        if (leaks == 0u) {
            tk_info(t, "CS isolation: other devices unaffected");
        }
    }
    tk_check(t, a.st == IO_OK, "SPI transfer error (%d)", (int)a.st);
}

/* ---------------------------------------------------------------- internal loopback */
typedef struct {
    bool r1int_seen;
    bool r2int_seen;
} int_seen_t;

static void latch_int(const hi3593_fixture_t *f, int_seen_t *s)
{
    if (f->r1int != NULL && io_pin_read(f->r1int)) {
        s->r1int_seen = true;
    }
    if (f->r2int != NULL && io_pin_read(f->r2int)) {
        s->r2int_seen = true;
    }
}

/* Sends 0x40; measures the time until the TX FIFO is empty and until the first word reaches
 * RX1, then waits for the last word to reach the receivers. */
static void send_and_wait(acc_t *a, const hi3593_fixture_t *f, int_seen_t *s,
                          uint32_t *first_us, uint32_t *empty_us, uint32_t timeout_us)
{
    bool got_first = false;
    bool got_empty = false;
    uint32_t t0;

    *first_us = 0u;
    *empty_us = 0u;
    cmd(a, HI3593_OP_TX_SEND);
    t0 = io_time_us();
    while ((uint32_t)(io_time_us() - t0) < timeout_us && !(got_first && got_empty)) {
        latch_int(f, s);
        if (!got_first && (rd8(a, HI3593_OP_R_RX1SR) & HI3593_SR_FIFO_EMPTY) == 0u) {
            got_first = true;
            *first_us = io_time_us() - t0;
        }
        if (!got_empty && (rd8(a, HI3593_OP_R_TSR) & HI3593_SR_FIFO_EMPTY) != 0u) {
            got_empty = true;
            *empty_us = io_time_us() - t0;
        }
    }
    /* The last word may still be on the serial line after leaving the FIFO: one word time + margin */
    uint32_t extra = (*first_us != 0u) ? (*first_us * 2u + 200u) : timeout_us;
    t0 = io_time_us();
    while ((uint32_t)(io_time_us() - t0) < extra) {
        latch_int(f, s);
    }
}

/* Drains the RX FIFO and compares with expected[]. Returns the number of words received. */
static uint32_t drain(acc_t *a, hi3593_rx_t rx, const uint32_t *expected, uint32_t n,
                      uint32_t *match, uint32_t *bad_exp, uint32_t *bad_got)
{
    uint32_t count = 0u;

    *match = 0u;
    for (uint32_t guard = 0u; guard < 32u; guard++) {
        uint32_t w = 0u;
        bool got = false;
        a->st |= hi3593_rx_read(a->dev, rx, &w, &got);
        if (!got) {
            break;
        }
        if (count < n && w == expected[count]) {
            (*match)++;
        } else if (bad_exp != NULL && *bad_exp == 0u && *bad_got == 0u) {
            *bad_exp = (count < n) ? expected[count] : 0xFFFFFFFFu;
            *bad_got = w;
        }
        count++;
    }
    return count;
}

static void complement(const uint32_t *in, uint32_t *out, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        out[i] = ~in[i];
    }
}

void hi3593_test_selftest(tk_ctx_t *t, void *arg)
{
    static const uint32_t pat[LB_WORDS] = {
        0x12345678u, 0xA5A5A5A5u, 0x5A5A5A5Au, 0xFFFFFFFFu,
        0x00000001u, 0x80000000u, 0x0F0F0F0Fu, 0xDEADBE00u,
    };
    const hi3593_fixture_t *f = (const hi3593_fixture_t *)arg;
    acc_t a = { f->dev, IO_OK };
    int_seen_t ints = { false, false };
    uint32_t inv[LB_WORDS];
    uint32_t fus;
    uint32_t eus;
    uint32_t m1;
    uint32_t m2;
    uint32_t c1;
    uint32_t c2;
    uint32_t bad_exp = 0u;
    uint32_t bad_got = 0u;

    if (!f->present) {
        tk_skip(t, "device not responding (presence test)");
        return;
    }

    /* --- Setup */
    wr8(&a, HI3593_OP_W_ACLKDIV, f->aclk_div);
    cmd(&a, HI3593_OP_SOFT_RESET);
    wr8(&a, HI3593_OP_W_RX1CR, 0x00u);           /* all labels, no parity, high speed */
    wr8(&a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(&a, HI3593_OP_W_FLAGINT, 0x00u);         /* RxINT: pulse on a valid word */
    wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST);  /* TMODE = 0: waits for 0x40 */
    tk_check(t, rd8(&a, HI3593_OP_R_TCR) == HI3593_TCR_SELFTEST, "TCR read-back");

    /* --- High speed, 8 words */
    for (uint32_t i = 0; i < LB_WORDS; i++) {
        a.st |= hi3593_tx_load(f->dev, pat[i]);
    }
    tk_check(t, rd8(&a, HI3593_OP_R_TSR) == 0x00u, "TX FIFO loaded, TSR must be 0x00");

    io_delay_ms(3u);   /* with TMODE = 0 nothing may be sent before 0x40 */
    tk_check(t, (rd8(&a, HI3593_OP_R_RX1SR) & HI3593_SR_FIFO_EMPTY) != 0u &&
                (rd8(&a, HI3593_OP_R_RX2SR) & HI3593_SR_FIFO_EMPTY) != 0u,
             "words reached the receivers before 0x40 (TMODE gate)");

    send_and_wait(&a, f, &ints, &fus, &eus, 50000u);
    tk_check(t, rd8(&a, HI3593_OP_R_TSR) == HI3593_TSR_IDLE, "TX FIFO not empty after transmission");

    complement(pat, inv, LB_WORDS);
    c1 = drain(&a, HI3593_RX1, pat, LB_WORDS, &m1, &bad_exp, &bad_got);
    c2 = drain(&a, HI3593_RX2, inv, LB_WORDS, &m2, &bad_exp, &bad_got);
    tk_check(t, c1 == LB_WORDS && m1 == LB_WORDS, "RX1: %u words received, %u correct (expected %u)",
             c1, m1, LB_WORDS);
    tk_check(t, c2 == LB_WORDS && m2 == LB_WORDS, "RX2 (complement): %u words received, %u correct", c2, m2);
    if (bad_exp != 0u || bad_got != 0u) {
        tk_info(t, "first bad word: expected %08X received %08X", bad_exp, bad_got);
    }
    tk_check(t, rd8(&a, HI3593_OP_R_RX1SR) == HI3593_SR_FIFO_EMPTY &&
                rd8(&a, HI3593_OP_R_RX2SR) == HI3593_SR_FIFO_EMPTY,
             "RX FIFOs must be empty after reading");

    /* Internal ARINC clock: TFEMPTY rises when the last word enters the shifter -> 7 x 360 pulses */
    uint32_t khz = (eus != 0u) ? ((LB_WORDS - 1u) * HI3593_WORD_CLOCKS * 1000u) / eus : 0u;
    tk_info(t, "high speed: %u/%u + %u/%u words, first word %u us, internal clock ~%u kHz",
            m1, LB_WORDS, m2, LB_WORDS, fus, khz);
    tk_check(t, khz >= 900u && khz <= 1100u,
             "internal ARINC clock must be ~1000 kHz (ACLKDIV=%02X does not match the board oscillator?)",
             f->aclk_div);

    /* --- Parity: the transmitter fills bit 32 with parity; with PARITY=1 the receiver clears
     * bit 32 if the odd parity is correct and sets it otherwise (DS3593 p.10). The complement
     * stays in the same parity class. */
    {
        const uint32_t w = 0x7234ABCDu;
        const uint32_t ok1[1] = { w & 0x7FFFFFFFu };
        const uint32_t ok2[1] = { (~w) & 0x7FFFFFFFu };
        const uint32_t bad1[1] = { w | 0x80000000u };
        const uint32_t bad2[1] = { (~w) | 0x80000000u };

        wr8(&a, HI3593_OP_W_RX1CR, HI3593_RCR_PARITY);
        wr8(&a, HI3593_OP_W_RX2CR, HI3593_RCR_PARITY);

        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_TPARITY);   /* odd parity */
        a.st |= hi3593_tx_load(f->dev, w);
        send_and_wait(&a, f, &ints, &fus, &eus, 20000u);
        (void)drain(&a, HI3593_RX1, ok1, 1u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, ok2, 1u, &m2, NULL, NULL);
        tk_check(t, m1 == 1u && m2 == 1u, "odd parity: receivers must accept as correct (bit32=0)");

        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_TPARITY | HI3593_TCR_ODDEVEN);
        a.st |= hi3593_tx_load(f->dev, w);
        send_and_wait(&a, f, &ints, &fus, &eus, 20000u);
        (void)drain(&a, HI3593_RX1, bad1, 1u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, bad2, 1u, &m2, NULL, NULL);
        tk_check(t, m1 == 1u && m2 == 1u, "even parity: receivers must flag the error (bit32=1)");
    }

    /* --- Low speed (12.5 kbps), 2 words */
    {
        static const uint32_t ls[2] = { 0x3C3C3C3Cu, 0x12C3C3C3u };
        uint32_t ls_inv[2];

        complement(ls, ls_inv, 2u);
        wr8(&a, HI3593_OP_W_RX1CR, HI3593_RCR_RATE);
        wr8(&a, HI3593_OP_W_RX2CR, HI3593_RCR_RATE);
        wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST | HI3593_TCR_RATE);
        a.st |= hi3593_tx_load(f->dev, ls[0]);
        a.st |= hi3593_tx_load(f->dev, ls[1]);
        send_and_wait(&a, f, &ints, &fus, &eus, 100000u);
        (void)drain(&a, HI3593_RX1, ls, 2u, &m1, NULL, NULL);
        (void)drain(&a, HI3593_RX2, ls_inv, 2u, &m2, NULL, NULL);
        tk_check(t, m1 == 2u && m2 == 2u, "low speed: RX1 %u/2, RX2 %u/2 correct", m1, m2);
        tk_info(t, "low speed: first word %u us", fus);
    }

    /* --- Interrupt pins (informational, only if connected) */
    if (f->r1int != NULL || f->r2int != NULL) {
        tk_info(t, "R1INT pulse %s, R2INT pulse %s",
                ints.r1int_seen ? "seen" : "NOT SEEN", ints.r2int_seen ? "seen" : "NOT SEEN");
    }

    restore_defaults(&a, f->aclk_div);
    tk_check(t, a.st == IO_OK, "SPI transfer error (%d)", (int)a.st);
}

/* ---------------------------------------------------------------- interrupt-driven reception */
void hi3593_test_irq_rx(tk_ctx_t *t, void *arg)
{
    static const uint32_t pat[LB_WORDS] = {
        0x01234567u, 0x89ABCDEFu, 0x55AA55AAu, 0xAA55AA55u,
        0x00FF00FFu, 0xFF00FF00u, 0x13579BDFu, 0x2468ACE0u,
    };
    const hi3593_irq_fixture_t *x = (const hi3593_irq_fixture_t *)arg;
    const hi3593_fixture_t *f = x->base;
    acc_t a = { f->dev, IO_OK };
    uint32_t got[2] = { 0u, 0u };
    uint32_t match[2] = { 0u, 0u };
    uint32_t t0;

    if (!f->present) {
        tk_skip(t, "device not responding (presence test)");
        return;
    }

    /* Setup: SELFTEST, high speed, RxINT pulse on a valid word (FLAGINT = 0) */
    wr8(&a, HI3593_OP_W_ACLKDIV, f->aclk_div);
    cmd(&a, HI3593_OP_SOFT_RESET);
    wr8(&a, HI3593_OP_W_RX1CR, 0x00u);
    wr8(&a, HI3593_OP_W_RX2CR, 0x00u);
    wr8(&a, HI3593_OP_W_FLAGINT, 0x00u);
    wr8(&a, HI3593_OP_W_TCR, HI3593_TCR_SELFTEST);
    hi3593_rxq_clear(x->rxq[0]);
    hi3593_rxq_clear(x->rxq[1]);
    x->irq_ctl(x->idx, true);

    for (uint32_t i = 0; i < LB_WORDS; i++) {
        a.st |= hi3593_tx_load(f->dev, pat[i]);
    }
    cmd(&a, HI3593_OP_TX_SEND);

    /* Only the queues are inspected; the main loop does not touch SPI. 8 words take ~3 ms. */
    t0 = io_time_ms();
    while ((uint32_t)(io_time_ms() - t0) < 50u &&
           (hi3593_rxq_count(x->rxq[0]) < LB_WORDS || hi3593_rxq_count(x->rxq[1]) < LB_WORDS)) {
    }
    x->irq_ctl(x->idx, false);

    for (uint32_t r = 0; r < 2u; r++) {
        uint32_t w;
        while (hi3593_rxq_pop(x->rxq[r], &w)) {
            uint32_t exp = (r == 0u) ? pat[got[r] % LB_WORDS] : ~pat[got[r] % LB_WORDS];
            if (got[r] < LB_WORDS && w == exp) {
                match[r]++;
            }
            got[r]++;
        }
    }
    tk_info(t, "RX1: %u words (%u correct), %u interrupts   RX2: %u words (%u correct), %u interrupts",
            got[0], match[0], x->rxq[0]->services, got[1], match[1], x->rxq[1]->services);
    tk_check(t, x->rxq[0]->services > 0u && x->rxq[1]->services > 0u,
             "no RxINT interrupt (R1INT/R2INT line, FPGA GPIO interrupt?)");
    tk_check(t, got[0] == LB_WORDS && match[0] == LB_WORDS, "RX1 queue: %u/%u correct", match[0], LB_WORDS);
    tk_check(t, got[1] == LB_WORDS && match[1] == LB_WORDS, "RX2 queue (complement): %u/%u correct", match[1], LB_WORDS);
    tk_check(t, hi3593_rxq_dropped(x->rxq[0]) == 0u && hi3593_rxq_dropped(x->rxq[1]) == 0u,
             "queue overflow");
    tk_check(t, x->rxq[0]->spi_errors == 0u && x->rxq[1]->spi_errors == 0u, "SPI error in the interrupt");

    restore_defaults(&a, f->aclk_div);
    tk_check(t, a.st == IO_OK, "SPI transfer error (%d)", (int)a.st);
}
