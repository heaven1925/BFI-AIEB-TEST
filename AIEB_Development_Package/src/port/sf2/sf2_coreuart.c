#include "sf2/sf2_coreuart.h"

/* CoreUARTapb 5.x registers (the driver's coreuartapb_regs.h lacks CTRL3). */
#define REG(base, off)        (*(volatile uint32_t *)((base) + (off)))
#define CUART_TXDATA          0x00u
#define CUART_RXDATA          0x04u
#define CUART_CTRL1           0x08u   /* BAUD_VALUE[7:0] */
#define CUART_CTRL2           0x0Cu   /* [7:3] BAUD_VALUE[12:8], [2] odd/even, [1] parity, [0] 8 bit */
#define CUART_STATUS          0x10u
#define CUART_CTRL3           0x14u   /* [2:0] BAUD_VALUE fraction (1/8) */
#define CUART_BAUD_MAX        8191u

#define ST_TXRDY              0x01u
#define ST_RXRDY              0x02u
#define ST_PARITY             0x04u
#define ST_OVERFLOW           0x08u
#define ST_FRAMING            0x10u
#define ST_ERRORS             (ST_PARITY | ST_OVERFLOW | ST_FRAMING)

static uint32_t status_to_errors(uint32_t st)
{
    uint32_t e = 0u;

    if ((st & ST_PARITY) != 0u)   { e |= IO_SERIAL_ERR_PARITY; }
    if ((st & ST_OVERFLOW) != 0u) { e |= IO_SERIAL_ERR_OVERRUN; }
    if ((st & ST_FRAMING) != 0u)  { e |= IO_SERIAL_ERR_FRAMING; }
    return e;
}

/* ---------------------------------------------------------------- polled */
static size_t poll_write(sf2_coreuart_t *u, const uint8_t *buf, size_t len)
{
    size_t n = 0u;

    while (n < len && (REG(u->base, CUART_STATUS) & ST_TXRDY) != 0u) {
        REG(u->base, CUART_TXDATA) = buf[n++];
    }
    return n;
}

static size_t poll_read(sf2_coreuart_t *u, uint8_t *buf, size_t len)
{
    size_t n = 0u;

    while (n < len) {
        uint32_t st = REG(u->base, CUART_STATUS);
        u->err_flags |= status_to_errors(st);
        if ((st & ST_RXRDY) == 0u) {
            break;
        }
        buf[n++] = (uint8_t)REG(u->base, CUART_RXDATA);
    }
    return n;
}

/* ---------------------------------------------------------------- interrupt-driven */
static size_t irq_write(sf2_coreuart_t *u, const uint8_t *buf, size_t len)
{
    uint32_t n = ringbuf_write_bytes(&u->txq, buf, (uint32_t)len);

    if (n != 0u) {
        NVIC_EnableIRQ(u->tx_irqn);       /* TXRDY = 1, so the interrupt fires at once */
    }
    return n;
}

void sf2_coreuart_tx_isr(sf2_coreuart_t *u)
{
    uint8_t b;

    u->tx_isr_count++;
    while ((REG(u->base, CUART_STATUS) & ST_TXRDY) != 0u && ringbuf_pop(&u->txq, &b)) {
        REG(u->base, CUART_TXDATA) = b;
    }
    if (ringbuf_empty(&u->txq)) {
        /* Disable first, then re-check: data queued by the application meanwhile must not stall. */
        NVIC_DisableIRQ(u->tx_irqn);
        if (!ringbuf_empty(&u->txq)) {
            NVIC_EnableIRQ(u->tx_irqn);
        }
    }
}

/* Interrupt line (FPGA, libero/hdl/uart_rx_irq.v): RXRDY level | short pulse on the rising
 * edge of an error flag. In FIFO mode the error flags are not cleared by reading RX data but by
 * the next character, so they are only recorded here. An interrupt caused by an error pulse may
 * see RXRDY = 0: the loop records the error and returns at once. */
void sf2_coreuart_rx_isr(sf2_coreuart_t *u)
{
    u->rx_isr_count++;
    for (;;) {
        uint32_t st = REG(u->base, CUART_STATUS);
        u->err_flags |= status_to_errors(st);
        if ((st & ST_RXRDY) == 0u) {
            break;
        }
        uint8_t b = (uint8_t)REG(u->base, CUART_RXDATA);
        if (!ringbuf_push(&u->rxq, &b)) {
            u->err_flags |= IO_SERIAL_ERR_OVERRUN;  /* software buffer overflow */
        }
    }
}

/* ---------------------------------------------------------------- io_serial */
static size_t cu_write(void *ctx, const uint8_t *buf, size_t len)
{
    sf2_coreuart_t *u = (sf2_coreuart_t *)ctx;
    return u->irq_mode ? irq_write(u, buf, len) : poll_write(u, buf, len);
}

static size_t cu_read(void *ctx, uint8_t *buf, size_t len)
{
    sf2_coreuart_t *u = (sf2_coreuart_t *)ctx;
    return u->irq_mode ? ringbuf_read_bytes(&u->rxq, buf, (uint32_t)len) : poll_read(u, buf, len);
}

static uint32_t cu_take_errors(void *ctx)
{
    sf2_coreuart_t *u = (sf2_coreuart_t *)ctx;
    uint32_t e;

    if (u->irq_mode) {
        NVIC_DisableIRQ(u->rx_irqn);
        e = u->err_flags;
        u->err_flags = 0u;
        NVIC_EnableIRQ(u->rx_irqn);
    } else {
        e = u->err_flags | status_to_errors(REG(u->base, CUART_STATUS));
        u->err_flags = 0u;
    }
    return e;
}

static const io_serial_ops_t s_ops = { cu_write, cu_read, cu_take_errors };

/* ---------------------------------------------------------------- configuration */
/* divider/16 - 1 in units of 1/8: x8 = round(pclk / (2 * baud)) - 8 */
static bool baud_split(uint32_t pclk, uint32_t baud, uint32_t *val, uint32_t *frac)
{
    uint32_t x8;

    if (baud == 0u) {
        return false;
    }
    x8 = (pclk + baud) / (2u * baud);
    if (x8 < 8u) {
        return false;
    }
    x8 -= 8u;
    *val = x8 >> 3;
    *frac = x8 & 7u;
    return *val <= CUART_BAUD_MAX;
}

/* @requirement AIEB-IF-REQ-0009 */
io_status_t sf2_coreuart_set_baud(sf2_coreuart_t *u, uint32_t baud)
{
    uint32_t val;
    uint32_t frac;

    if (!baud_split(u->pclk_hz, baud, &val, &frac)) {
        return IO_ERR_PARAM;
    }
    /* UART_init writes CTRL1/CTRL2 (8N1). */
    UART_init(&u->drv, u->base, (uint16_t)val, DATA_8_BITS | NO_PARITY);
    REG(u->base, CUART_CTRL3) = frac;
    u->fraction_ok = ((REG(u->base, CUART_CTRL3) & 7u) == frac);
    if (!u->fraction_ok) {
        frac = 0u;
    }
    u->baud_actual = (uint32_t)(((uint64_t)u->pclk_hz * 8u) / (16u * (8u * (val + 1u) + frac)));
    return IO_OK;
}

io_status_t sf2_coreuart_init(sf2_coreuart_t *u, io_serial_t *port, addr_t base,
                              uint32_t pclk_hz, uint32_t baud)
{
    u->base = base;
    u->pclk_hz = pclk_hz;
    u->irq_mode = false;
    u->err_flags = 0u;
    port->ops = &s_ops;
    port->ctx = u;
    return sf2_coreuart_set_baud(u, baud);
}

/* @requirement AIEB-IF-REQ-0009 */
io_status_t sf2_coreuart_enable_irq(sf2_coreuart_t *u, IRQn_Type rx_irqn, IRQn_Type tx_irqn,
                                    uint8_t *rx_buf, uint32_t rx_size,
                                    uint8_t *tx_buf, uint32_t tx_size)
{
    NVIC_DisableIRQ(rx_irqn);
    NVIC_DisableIRQ(tx_irqn);
    if (!ringbuf_init(&u->rxq, rx_buf, 1u, rx_size) || !ringbuf_init(&u->txq, tx_buf, 1u, tx_size)) {
        return IO_ERR_PARAM;
    }
    u->rx_irqn = rx_irqn;
    u->tx_irqn = tx_irqn;
    u->rx_isr_count = 0u;
    u->tx_isr_count = 0u;
    u->err_flags = 0u;
    u->irq_mode = true;
    NVIC_ClearPendingIRQ(rx_irqn);
    NVIC_ClearPendingIRQ(tx_irqn);
    NVIC_EnableIRQ(rx_irqn);              /* the TX interrupt is enabled only while data is pending */
    return IO_OK;
}

void sf2_coreuart_disable_irq(sf2_coreuart_t *u)
{
    if (!u->irq_mode) {
        return;
    }
    NVIC_DisableIRQ(u->rx_irqn);
    NVIC_DisableIRQ(u->tx_irqn);
    u->irq_mode = false;
    ringbuf_clear(&u->rxq);
    u->txq.head = u->txq.tail;
}

bool sf2_coreuart_tx_idle(const sf2_coreuart_t *u)
{
    /* TXRDY means "FIFO not full"; it does not tell whether the FIFO is empty. With an empty
     * software buffer and TXRDY = 1 at most a hardware FIFO's worth of bytes remains. */
    return (!u->irq_mode || ringbuf_empty(&u->txq)) &&
           (REG(u->base, CUART_STATUS) & ST_TXRDY) != 0u;
}

uint32_t sf2_coreuart_probe(const sf2_coreuart_t *u)
{
    static const uint8_t patterns[] = { 0x55u, 0xAAu, 0x00u, 0xFFu };
    uint32_t c1 = REG(u->base, CUART_CTRL1) & 0xFFu;
    uint32_t c2 = REG(u->base, CUART_CTRL2) & 0xFFu;
    uint32_t errors = 0u;

    for (uint32_t i = 0; i < sizeof(patterns); i++) {
        REG(u->base, CUART_CTRL1) = patterns[i];
        REG(u->base, CUART_CTRL2) = (uint8_t)~patterns[i];
        if ((REG(u->base, CUART_CTRL1) & 0xFFu) != patterns[i]) { errors++; }
        if ((REG(u->base, CUART_CTRL2) & 0xFFu) != (uint8_t)~patterns[i]) { errors++; }
    }
    REG(u->base, CUART_CTRL1) = c1;
    REG(u->base, CUART_CTRL2) = c2;
    return errors;
}

uint8_t sf2_coreuart_status(const sf2_coreuart_t *u)
{
    return (uint8_t)REG(u->base, CUART_STATUS);
}
