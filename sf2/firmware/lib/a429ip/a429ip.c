#include "a429ip/a429ip.h"
#include "a429/a429_word.h"

/* Register word offsets (byte offset / 4) */
#define R_ID        (0x000u / 4u)
#define R_CTRL      (0x004u / 4u)
#define R_IRQSTAT   (0x008u / 4u)
#define R_IRQEN     (0x00Cu / 4u)
#define R_SCRATCH   (0x010u / 4u)
#define R_CFG       (0x014u / 4u)

#define TX_BASE(ch) ((0x100u + (ch) * 0x40u) / 4u)
#define RX_BASE(ch) ((0x200u + (ch) * 0x40u) / 4u)
#define C_CTRL      0u
#define C_STAT      1u
#define C_DATA      2u
#define C_GAP       3u
#define C_LBL0      4u

/* CTRL bits (TX and RX) */
#define CTRL_EN     (1u << 0)
#define CTRL_HS     (1u << 1)
#define CTRL_PAR    (1u << 2)     /* TX: parity generation, RX: parity check */
#define CTRL_CLR    (1u << 3)     /* self-clearing: empties the FIFO */
#define CTRL_X4     (1u << 4)     /* TX: Hi-Z when idle (not used on the AIEB), RX: label filter */

#define GAP_MIN     4u

static inline uint32_t rd(const a429ip_t *d, uint32_t r) { return d->regs[r]; }
static inline void wr(const a429ip_t *d, uint32_t r, uint32_t v) { d->regs[r] = v; }

void a429ip_init(a429ip_t *d, uintptr_t base)
{
    d->regs = (volatile uint32_t *)base;
}

uint32_t a429ip_id(const a429ip_t *d)          { return rd(d, R_ID); }
bool a429ip_probe(const a429ip_t *d)           { return rd(d, R_ID) == A429IP_ID_VALUE; }
uint32_t a429ip_num_tx(const a429ip_t *d)      { return rd(d, R_CFG) & 0xFu; }
uint32_t a429ip_num_rx(const a429ip_t *d)      { return (rd(d, R_CFG) >> 4) & 0xFu; }
uint32_t a429ip_tx_fifo_depth(const a429ip_t *d) { return 1u << ((rd(d, R_CFG) >> 8) & 0xFu); }
uint32_t a429ip_rx_fifo_depth(const a429ip_t *d) { return 1u << ((rd(d, R_CFG) >> 12) & 0xFu); }
void a429ip_scratch_write(const a429ip_t *d, uint32_t v) { wr(d, R_SCRATCH, v); }
uint32_t a429ip_scratch_read(const a429ip_t *d) { return rd(d, R_SCRATCH); }

void a429ip_reset(const a429ip_t *d)
{
    static const uint32_t open_filter[8] = {
        0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
        0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu
    };

    wr(d, R_IRQEN, 0u);
    wr(d, R_CTRL, 0u);
    for (uint32_t ch = 0; ch < A429IP_MAX_CH; ch++) {
        if (ch < a429ip_num_tx(d)) {
            a429ip_tx_disable(d, ch);
            wr(d, TX_BASE(ch) + C_GAP, GAP_MIN);
        }
        if (ch < a429ip_num_rx(d)) {
            a429ip_rx_disable(d, ch);
            a429ip_rx_set_label_filter(d, ch, open_filter, false);
        }
    }
}

void a429ip_set_loopback(const a429ip_t *d, bool on)
{
    wr(d, R_CTRL, on ? 1u : 0u);
}

bool a429ip_loopback(const a429ip_t *d)
{
    return (rd(d, R_CTRL) & 1u) != 0u;
}

/* ------------------------------------------------------------------ TX */
void a429ip_tx_enable(const a429ip_t *d, uint32_t ch, const a429ip_tx_config_t *cfg)
{
    uint32_t c = CTRL_EN | (cfg->high_speed ? CTRL_HS : 0u) | (cfg->parity_gen ? CTRL_PAR : 0u);

    wr(d, TX_BASE(ch) + C_GAP, (cfg->gap_bits < GAP_MIN) ? GAP_MIN : cfg->gap_bits);
    wr(d, TX_BASE(ch) + C_CTRL, c | CTRL_CLR);
    wr(d, TX_BASE(ch) + C_STAT, A429IP_TXS_OVF);
}

void a429ip_tx_disable(const a429ip_t *d, uint32_t ch)
{
    wr(d, TX_BASE(ch) + C_CTRL, CTRL_CLR);
    wr(d, TX_BASE(ch) + C_STAT, A429IP_TXS_OVF);
}

bool a429ip_tx_write(const a429ip_t *d, uint32_t ch, uint32_t word)
{
    if ((rd(d, TX_BASE(ch) + C_STAT) & A429IP_TXS_FULL) != 0u) {
        return false;
    }
    wr(d, TX_BASE(ch) + C_DATA, word);
    return true;
}

uint32_t a429ip_tx_status(const a429ip_t *d, uint32_t ch)
{
    return rd(d, TX_BASE(ch) + C_STAT);
}

bool a429ip_tx_idle(const a429ip_t *d, uint32_t ch)
{
    uint32_t s = rd(d, TX_BASE(ch) + C_STAT);
    return (s & A429IP_TXS_EMPTY) != 0u && (s & A429IP_TXS_BUSY) == 0u;
}

/* ------------------------------------------------------------------ RX */
void a429ip_rx_enable(const a429ip_t *d, uint32_t ch, const a429ip_rx_config_t *cfg)
{
    uint32_t keep = rd(d, RX_BASE(ch) + C_CTRL) & CTRL_X4;     /* label filter setting stays */
    uint32_t c = CTRL_EN | (cfg->high_speed ? CTRL_HS : 0u) | (cfg->parity_check ? CTRL_PAR : 0u);

    wr(d, RX_BASE(ch) + C_CTRL, c | keep | CTRL_CLR);
    a429ip_rx_clear_errors(d, ch, A429IP_RXS_ERRORS);
}

void a429ip_rx_disable(const a429ip_t *d, uint32_t ch)
{
    uint32_t keep = rd(d, RX_BASE(ch) + C_CTRL) & CTRL_X4;

    wr(d, RX_BASE(ch) + C_CTRL, keep | CTRL_CLR);
    a429ip_rx_clear_errors(d, ch, A429IP_RXS_ERRORS);
}

uint32_t a429ip_rx_status(const a429ip_t *d, uint32_t ch)
{
    return rd(d, RX_BASE(ch) + C_STAT);
}

bool a429ip_rx_read(const a429ip_t *d, uint32_t ch, uint32_t *word)
{
    if ((rd(d, RX_BASE(ch) + C_STAT) & A429IP_RXS_EMPTY) != 0u) {
        return false;
    }
    *word = rd(d, RX_BASE(ch) + C_DATA);
    return true;
}

void a429ip_rx_clear_errors(const a429ip_t *d, uint32_t ch, uint32_t mask)
{
    wr(d, RX_BASE(ch) + C_STAT, mask & A429IP_RXS_ERRORS);
}

void a429ip_rx_set_label_filter(const a429ip_t *d, uint32_t ch, const uint32_t allow[8], bool on)
{
    uint32_t c = rd(d, RX_BASE(ch) + C_CTRL) & (CTRL_EN | CTRL_HS | CTRL_PAR);

    for (uint32_t k = 0; k < 8u; k++) {
        wr(d, RX_BASE(ch) + C_LBL0 + k, allow[k]);
    }
    wr(d, RX_BASE(ch) + C_CTRL, c | (on ? CTRL_X4 : 0u));
}

void a429ip_label_filter_clear(uint32_t allow[8])
{
    for (uint32_t k = 0; k < 8u; k++) {
        allow[k] = 0u;
    }
}

void a429ip_label_filter_add(uint32_t allow[8], uint8_t label_octal)
{
    uint8_t raw = a429_reverse8(label_octal);      /* the filter is indexed by the wire-order byte */
    allow[raw >> 5] |= 1u << (raw & 31u);
}

/* ------------------------------------------------------------------ interrupt */
void a429ip_irq_enable(const a429ip_t *d, uint32_t mask)
{
    wr(d, R_IRQEN, mask);
}

uint32_t a429ip_irq_status(const a429ip_t *d)
{
    return rd(d, R_IRQSTAT);
}
