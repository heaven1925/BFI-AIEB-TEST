#include "fake_a429ip.h"
#include <string.h>
#include "aieb_fpga_map.h"

#define MAXCH   4u
#define TXD     32u
#define RXD     64u

typedef struct {
    uint32_t w[RXD];
    uint32_t head;
    uint32_t count;
    uint32_t depth;
} fifo_t;

typedef struct {
    bool en, hs, par, hiz;
    uint32_t gap;
    bool ovf;
    fifo_t f;
    uint32_t line[FAKE_A429IP_LINE];
    uint32_t line_count;
} tx_t;

typedef struct {
    bool en, hs, par, lflt;
    uint32_t lbl[8];
    bool ovf, perr, ferr;
    fifo_t f;
} rx_t;

static struct {
    uint32_t id;
    uint32_t ntx, nrx;
    bool loopback;
    uint32_t irqen;
    uint32_t scratch;
    tx_t tx[MAXCH];
    rx_t rx[MAXCH];
} s;

static uint32_t s_window[A429IP_WINDOW_BYTES / 4u];   /* address space only; never dereferenced */
static fake_a429ip_access_t s_log[FAKE_A429IP_LOG];
static uint32_t s_log_count;

static bool push(fifo_t *q, uint32_t w)
{
    if (q->count >= q->depth) {
        return false;
    }
    q->w[(q->head + q->count) % q->depth] = w;
    q->count++;
    return true;
}

static bool pop(fifo_t *q, uint32_t *w)
{
    if (q->count == 0u) {
        return false;
    }
    *w = q->w[q->head];
    q->head = (q->head + 1u) % q->depth;
    q->count--;
    return true;
}

static void clear(fifo_t *q)
{
    q->head = 0u;
    q->count = 0u;
}

static uint32_t ones(uint32_t v)
{
    uint32_t n = 0u;
    while (v != 0u) {
        n += v & 1u;
        v >>= 1;
    }
    return n;
}

void fake_a429ip_reset(void)
{
    memset(&s, 0, sizeof(s));
    s.id = A429IP_ID_VALUE;
    s.ntx = 2u;
    s.nrx = 2u;
    for (uint32_t i = 0u; i < MAXCH; i++) {
        s.tx[i].gap = 4u;
        s.tx[i].f.depth = TXD;
        s.rx[i].f.depth = RXD;
    }
    s_log_count = 0u;
}

uintptr_t fake_a429ip_base(void) { return (uintptr_t)&s_window[0]; }
void fake_a429ip_set_id(uint32_t id) { s.id = id; }
void fake_a429ip_set_channels(uint32_t num_tx, uint32_t num_rx) { s.ntx = num_tx; s.nrx = num_rx; }
uint32_t fake_a429ip_tx_count(uint32_t ch) { return s.tx[ch].f.count; }
uint32_t fake_a429ip_rx_count(uint32_t ch) { return s.rx[ch].f.count; }

static uint32_t irqstat(void)
{
    uint32_t v = 0u;

    for (uint32_t i = 0u; i < s.nrx; i++) {
        if (s.rx[i].f.count != 0u) { v |= A429IP_IRQ_RX_DATA(i); }
        if (s.rx[i].ovf || s.rx[i].perr || s.rx[i].ferr) { v |= A429IP_IRQ_RX_ERR(i); }
    }
    for (uint32_t i = 0u; i < s.ntx; i++) {
        if (s.tx[i].f.count == 0u) { v |= A429IP_IRQ_TX_IDLE(i); }
        if (s.tx[i].ovf) { v |= A429IP_IRQ_TX_OVF(i); }
    }
    return v;
}

bool fake_a429ip_irq_line(void)
{
    return (irqstat() & s.irqen) != 0u;
}

/* Receiver input path: enable, label filter, parity check, FIFO overflow (a429_rx/a429_apb). */
static void rx_accept(uint32_t ch, uint32_t w)
{
    rx_t *r = &s.rx[ch];
    uint32_t lbl = w & 0xFFu;

    if (!r->en) {
        return;
    }
    if (r->lflt && ((r->lbl[lbl >> 5] >> (lbl & 31u)) & 1u) == 0u) {
        return;
    }
    if (r->par && (ones(w) & 1u) == 0u) {
        r->perr = true;
        return;
    }
    if (!push(&r->f, w)) {
        r->ovf = true;
    }
}

uint32_t fake_a429ip_tx_line(uint32_t ch, uint32_t max)
{
    tx_t *t = &s.tx[ch];
    uint32_t n = 0u;
    uint32_t w;

    while (n < max && t->en && pop(&t->f, &w)) {
        if (t->par) {
            uint32_t d = w & 0x7FFFFFFFu;
            w = d | (((ones(d) & 1u) == 0u) ? 0x80000000u : 0u);
        }
        if (s.loopback) {
            rx_accept(ch, w);
        } else if (t->line_count < FAKE_A429IP_LINE) {
            t->line[t->line_count++] = w;
        }
        n++;
    }
    return n;
}

bool fake_a429ip_line_pop(uint32_t ch, uint32_t *word)
{
    tx_t *t = &s.tx[ch];

    if (t->line_count == 0u) {
        return false;
    }
    *word = t->line[0];
    memmove(&t->line[0], &t->line[1], (t->line_count - 1u) * sizeof(uint32_t));
    t->line_count--;
    return true;
}

void fake_a429ip_rx_line(uint32_t ch, uint32_t word)
{
    if (!s.loopback) {
        rx_accept(ch, word);
    }
}

void fake_a429ip_rx_frame_error(uint32_t ch)
{
    s.rx[ch].ferr = true;
}

/* ------------------------------------------------------------------ register access */
static uint32_t reg_read(uint32_t off)
{
    uint32_t blk = off >> 8;
    uint32_t ch = (off >> 6) & 3u;
    uint32_t reg = (off >> 2) & 0xFu;
    uint32_t w = 0u;

    if (blk == 0u) {
        switch (off) {
        case A429IP_REG_ID:      return s.id;
        case A429IP_REG_CTRL:    return s.loopback ? 1u : 0u;
        case A429IP_REG_IRQSTAT: return irqstat();
        case A429IP_REG_IRQEN:   return s.irqen;
        case A429IP_REG_SCRATCH: return s.scratch;
        case A429IP_REG_CFG:     return s.ntx | (s.nrx << 4) | (5u << 8) | (6u << 12);
        default:                 return 0u;
        }
    }
    if (blk == 1u && ch < s.ntx) {
        tx_t *t = &s.tx[ch];
        switch (reg) {
        case 0u: return (t->en ? 1u : 0u) | (t->hs ? 2u : 0u) | (t->par ? 4u : 0u) | (t->hiz ? 16u : 0u);
        case 1u: return (t->f.count == 0u ? 1u : 0u) | (t->f.count >= t->f.depth ? 2u : 0u) |
                        (t->ovf ? A429IP_TX_STAT_OVF : 0u) | (t->f.count << 16);
        case 3u: return t->gap;
        default: return 0u;
        }
    }
    if (blk == 2u && ch < s.nrx) {
        rx_t *r = &s.rx[ch];
        switch (reg) {
        case 0u: return (r->en ? 1u : 0u) | (r->hs ? 2u : 0u) | (r->par ? 4u : 0u) | (r->lflt ? 16u : 0u);
        case 1u: return (r->f.count == 0u ? 1u : 0u) | (r->f.count >= r->f.depth ? 2u : 0u) |
                        (r->ovf ? A429IP_RX_STAT_OVF : 0u) | (r->perr ? A429IP_RX_STAT_PERR : 0u) |
                        (r->ferr ? A429IP_RX_STAT_FERR : 0u) | (r->f.count << 16);
        case 2u: (void)pop(&r->f, &w); return w;
        default: return (reg >= 4u && reg <= 11u) ? r->lbl[reg - 4u] : 0u;
        }
    }
    return 0u;
}

static void reg_write(uint32_t off, uint32_t v)
{
    uint32_t blk = off >> 8;
    uint32_t ch = (off >> 6) & 3u;
    uint32_t reg = (off >> 2) & 0xFu;

    if (blk == 0u) {
        if (off == A429IP_REG_CTRL)    { s.loopback = (v & 1u) != 0u; }
        if (off == A429IP_REG_IRQEN)   { s.irqen = v; }
        if (off == A429IP_REG_SCRATCH) { s.scratch = v; }
        return;
    }
    if (blk == 1u && ch < s.ntx) {
        tx_t *t = &s.tx[ch];
        if (reg == 0u) {
            t->en = (v & 1u) != 0u; t->hs = (v & 2u) != 0u; t->par = (v & 4u) != 0u; t->hiz = (v & 16u) != 0u;
            if ((v & 8u) != 0u) { clear(&t->f); }
        } else if (reg == 1u) {
            if ((v & A429IP_TX_STAT_OVF) != 0u) { t->ovf = false; }
        } else if (reg == 2u) {
            if (!push(&t->f, v)) { t->ovf = true; }
        } else if (reg == 3u) {
            t->gap = v & 0xFFu;
        }
        return;
    }
    if (blk == 2u && ch < s.nrx) {
        rx_t *r = &s.rx[ch];
        if (reg == 0u) {
            r->en = (v & 1u) != 0u; r->hs = (v & 2u) != 0u; r->par = (v & 4u) != 0u; r->lflt = (v & 16u) != 0u;
            if ((v & 8u) != 0u) { clear(&r->f); }
        } else if (reg == 1u) {
            if ((v & A429IP_RX_STAT_OVF) != 0u)  { r->ovf = false; }
            if ((v & A429IP_RX_STAT_PERR) != 0u) { r->perr = false; }
            if ((v & A429IP_RX_STAT_FERR) != 0u) { r->ferr = false; }
        } else if (reg >= 4u && reg <= 11u) {
            r->lbl[reg - 4u] = v;
        }
    }
}

static uint32_t offset_of(const volatile uint32_t *addr)
{
    return (uint32_t)((uintptr_t)addr - fake_a429ip_base());
}

static void log_access(bool write, uint32_t off, uint32_t v)
{
    if (s_log_count < FAKE_A429IP_LOG) {
        s_log[s_log_count] = (fake_a429ip_access_t){ write, off, v };
    }
    s_log_count++;
}

uint32_t aieb_test_reg_read32(const volatile uint32_t *addr)
{
    uint32_t off = offset_of(addr);
    uint32_t v = reg_read(off);

    log_access(false, off, v);
    return v;
}

void aieb_test_reg_write32(volatile uint32_t *addr, uint32_t value)
{
    uint32_t off = offset_of(addr);

    log_access(true, off, value);
    reg_write(off, value);
}

uint32_t fake_a429ip_log_count(void) { return s_log_count; }
const fake_a429ip_access_t *fake_a429ip_log(uint32_t i) { return (i < s_log_count && i < FAKE_A429IP_LOG) ? &s_log[i] : NULL; }
void fake_a429ip_clear_log(void) { s_log_count = 0u; }
