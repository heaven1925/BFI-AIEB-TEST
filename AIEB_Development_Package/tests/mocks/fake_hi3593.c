#include "fake_hi3593.h"
#include <string.h>
#include "hi3593/hi3593_regs.h"

static bool fifo_push(fake_hi3593_fifo_t *q, uint32_t w)
{
    if (q->count >= FAKE_HI3593_FIFO) {
        return false;
    }
    q->w[(q->head + q->count) % FAKE_HI3593_FIFO] = w;
    q->count++;
    return true;
}

static bool fifo_pop(fake_hi3593_fifo_t *q, uint32_t *w)
{
    if (q->count == 0u) {
        return false;
    }
    *w = q->w[q->head];
    q->head = (q->head + 1u) % FAKE_HI3593_FIFO;
    q->count--;
    return true;
}

uint32_t fake_hi3593_fifo_count(const fake_hi3593_fifo_t *q)
{
    return q->count;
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

/* Receiver parity processing (RxCR.PARITY): bit 32 = 0 when the 32-bit word has odd parity. */
static uint32_t rx_process(const fake_hi3593_t *f, uint32_t rx, uint32_t w)
{
    if ((f->rxcr[rx] & HI3593_RCR_PARITY) != 0u) {
        bool odd = (ones(w) & 1u) != 0u;
        w = odd ? (w & 0x7FFFFFFFu) : (w | 0x80000000u);
    }
    return w;
}

static void transmit_one(fake_hi3593_t *f, uint32_t w)
{
    if ((f->tcr & HI3593_TCR_TPARITY) != 0u) {
        uint32_t data = w & 0x7FFFFFFFu;
        bool odd_data = (ones(data) & 1u) != 0u;
        bool even_mode = (f->tcr & HI3593_TCR_ODDEVEN) != 0u;
        /* odd parity: bit 32 set when the other 31 bits hold an even number of ones */
        uint32_t p = even_mode ? (odd_data ? 1u : 0u) : (odd_data ? 0u : 1u);
        w = data | (p << 31);
    }
    if ((f->tcr & HI3593_TCR_SELFTEST) != 0u) {
        (void)fifo_push(&f->rxf[0], rx_process(f, 0u, w));
        (void)fifo_push(&f->rxf[1], rx_process(f, 1u, ~w));
    } else if (f->line_count < FAKE_HI3593_LINE) {
        f->line[f->line_count++] = w;
    }
}

void fake_hi3593_tx_flush(fake_hi3593_t *f)
{
    uint32_t w;

    f->tx_hold = false;
    while (fifo_pop(&f->txf, &w)) {
        transmit_one(f, w);
    }
}

static void soft_reset(fake_hi3593_t *f)
{
    memset(&f->txf, 0, sizeof(f->txf));
    memset(&f->rxf, 0, sizeof(f->rxf));
    f->soft_resets++;
}

void fake_hi3593_master_reset(fake_hi3593_t *f)
{
    f->tcr = 0u;
    f->rxcr[0] = 0u;
    f->rxcr[1] = 0u;
    f->flagint = 0u;
    f->aclkdiv = 0u;
    memset(&f->txf, 0, sizeof(f->txf));
    memset(&f->rxf, 0, sizeof(f->rxf));
}

static uint8_t status(const fake_hi3593_fifo_t *q)
{
    uint8_t s = 0u;
    if (q->count == 0u) { s |= HI3593_SR_FIFO_EMPTY; }
    if (q->count >= FAKE_HI3593_FIFO / 2u) { s |= HI3593_SR_FIFO_HALF; }
    if (q->count >= FAKE_HI3593_FIFO) { s |= HI3593_SR_FIFO_FULL; }
    return s;
}

static uint8_t read_reg(fake_hi3593_t *f, uint8_t op)
{
    if (f->stuck_read[op] >= 0) {
        return (uint8_t)f->stuck_read[op];
    }
    switch (op) {
    case HI3593_OP_R_TSR:     return status(&f->txf);
    case HI3593_OP_R_TCR:     return f->tcr;
    case HI3593_OP_R_RX1SR:   return status(&f->rxf[0]);
    case HI3593_OP_R_RX1CR:   return f->rxcr[0];
    case HI3593_OP_R_RX2SR:   return status(&f->rxf[1]);
    case HI3593_OP_R_RX2CR:   return f->rxcr[1];
    case HI3593_OP_R_FLAGINT: return f->flagint;
    case HI3593_OP_R_ACLKDIV: return f->aclkdiv;
    default:                  return 0u;
    }
}

/* Applies a completed write / command transaction (at CS high). */
static void apply(fake_hi3593_t *f, uint8_t op, const uint8_t *d, uint32_t n)
{
    switch (op) {
    case HI3593_OP_MASTER_RESET: fake_hi3593_master_reset(f); break;
    case HI3593_OP_SOFT_RESET:   soft_reset(f); break;
    case HI3593_OP_TX_SEND:      if (!f->tx_hold) { fake_hi3593_tx_flush(f); } break;
    case HI3593_OP_W_TCR:        if (n >= 1u) { f->tcr = d[0]; } break;
    case HI3593_OP_W_RX1CR:      if (n >= 1u) { f->rxcr[0] = d[0]; } break;
    case HI3593_OP_W_RX2CR:      if (n >= 1u) { f->rxcr[1] = d[0]; } break;
    case HI3593_OP_W_FLAGINT:    if (n >= 1u) { f->flagint = d[0]; } break;
    case HI3593_OP_W_ACLKDIV:    if (n >= 1u) { f->aclkdiv = d[0]; } break;
    case HI3593_OP_W_TX_FIFO:
        if (n == 4u) {
            uint32_t w = ((uint32_t)d[0] << 24) | ((uint32_t)d[1] << 16) | ((uint32_t)d[2] << 8) | d[3];
            (void)fifo_push(&f->txf, w);
            if ((f->tcr & HI3593_TCR_TMODE) != 0u && !f->tx_hold) {
                fake_hi3593_tx_flush(f);
            }
        }
        break;
    default:
        break;
    }
}

static void cs_write(void *ctx, uint32_t id, bool level)
{
    fake_hi3593_t *f = (fake_hi3593_t *)ctx;

    (void)id;
    if (!level) {                       /* CS asserted: start of a transaction */
        f->cs_active = true;
        f->byte_idx = 0u;
        f->cur_op = 0u;
        return;
    }
    if (!f->cs_active) {
        return;
    }
    f->cs_active = false;
    if (f->byte_idx == 0u) {
        return;
    }
    uint32_t n = f->byte_idx - 1u;
    if (f->log_count < FAKE_HI3593_LOG) {
        fake_hi3593_xfer_t *e = &f->log[f->log_count];
        e->op = f->cur_op;
        e->len = (uint8_t)((n > 4u) ? 4u : n);
        memcpy(e->data, f->wbuf, e->len);
    }
    f->log_count++;
    if (!f->absent && (f->cur_op & 0x80u) == 0u) {
        apply(f, f->cur_op, f->wbuf, n);
    }
}

static bool cs_read(void *ctx, uint32_t id)
{
    (void)id;
    return !((fake_hi3593_t *)ctx)->cs_active;
}

static const io_pin_ops_t s_cs_ops = { cs_write, cs_read };

static uint8_t next_byte(fake_hi3593_t *f, uint8_t mosi)
{
    uint32_t i = f->byte_idx++;

    if (i == 0u) {
        f->cur_op = mosi;
        if (!f->absent && (mosi == HI3593_OP_R_RX1_FIFO || mosi == HI3593_OP_R_RX2_FIFO)) {
            uint32_t rx = (mosi == HI3593_OP_R_RX1_FIFO) ? 0u : 1u;
            f->rword = 0u;
            (void)fifo_pop(&f->rxf[rx], &f->rword);
        }
        return 0u;
    }
    if (f->absent) {
        return 0xFFu;
    }
    if ((f->cur_op & 0x80u) != 0u) {                     /* read: MISO data */
        if (f->cur_op == HI3593_OP_R_RX1_FIFO || f->cur_op == HI3593_OP_R_RX2_FIFO) {
            uint8_t b = (i <= 4u) ? (uint8_t)(f->rword >> (8u * (4u - i))) : 0u;
            if (i <= 4u) {
                f->wbuf[i - 1u] = b;
            }
            return b;
        }
        if (i <= 4u) {
            f->wbuf[i - 1u] = read_reg(f, f->cur_op);
        }
        return read_reg(f, f->cur_op);
    }
    if (i <= 8u) {
        f->wbuf[i - 1u] = mosi;                           /* write: collect MOSI data */
    }
    return 0u;
}

static io_status_t bus_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    fake_hi3593_t *f = (fake_hi3593_t *)ctx;

    f->transfers++;
    if (f->fail_at != 0u && f->transfers == f->fail_at) {
        f->fail_at = 0u;
        return IO_ERR_BUS;
    }
    if (f->fail_transfers > 0u) {
        f->fail_transfers--;
        return IO_ERR_BUS;
    }
    for (size_t k = 0u; k < len; k++) {
        uint8_t b = next_byte(f, (tx != NULL) ? tx[k] : 0x00u);
        if (rx != NULL) {
            rx[k] = b;
        }
    }
    return IO_OK;
}

static const io_spi_bus_ops_t s_bus_ops = { bus_transfer, NULL, NULL };

void fake_hi3593_init(fake_hi3593_t *f, uint32_t cs_id)
{
    memset(f, 0, sizeof(*f));
    for (uint32_t i = 0u; i < 256u; i++) {
        f->stuck_read[i] = -1;
    }
    f->bus.ops = &s_bus_ops;
    f->bus.ctx = f;
    f->dev.bus = &f->bus;
    f->dev.cs_n.ops = &s_cs_ops;
    f->dev.cs_n.ctx = f;
    f->dev.cs_n.id = cs_id;
}

void fake_hi3593_rx_line(fake_hi3593_t *f, uint32_t rx, uint32_t word)
{
    (void)fifo_push(&f->rxf[rx & 1u], rx_process(f, rx & 1u, word));
}

bool fake_hi3593_line_pop(fake_hi3593_t *f, uint32_t *word)
{
    if (f->line_count == 0u) {
        return false;
    }
    *word = f->line[0];
    memmove(&f->line[0], &f->line[1], (f->line_count - 1u) * sizeof(uint32_t));
    f->line_count--;
    return true;
}

void fake_hi3593_clear_log(fake_hi3593_t *f)
{
    f->log_count = 0u;
}
