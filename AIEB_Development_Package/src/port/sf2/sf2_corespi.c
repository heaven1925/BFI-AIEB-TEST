#include "sf2/sf2_corespi.h"
#include "CMSIS/m2sxxx.h"

/* CORESPI 5.x registers (RTL: spi_rf.v, spi_control.v) */
#define REG(base, off)     (*(volatile uint32_t *)((base) + (off)))
#define CSPI_CTRL1         0x00u   /* [0] enable, [1] master, [3..5] interrupt enables, [6] frameurun, [7] oenoff */
#define CSPI_INTCLEAR      0x04u
#define CSPI_RXDATA        0x08u
#define CSPI_TXDATA        0x0Cu
#define CSPI_INTMASK       0x10u
#define CSPI_INTRAW        0x14u
#define CSPI_CTRL2         0x18u
#define CSPI_COMMAND       0x1Cu   /* [0] reset RX FIFO, [1] reset TX FIFO */
#define CSPI_STATUS        0x20u
#define CSPI_SSEL          0x24u
#define CSPI_CLK_DIV       0x2Cu

#define CTRL1_ENABLE       0x01u
#define CTRL1_MASTER       0x02u
#define CMD_FIFO_RESET     0x03u

/* Timeout: maximum number of status reads without progress. Transfers run under the bus lock
 * (interrupts disabled), so the SysTick-based io_time_us cannot be used here. One status read
 * (FIC_0 APB) takes at least ~10 cycles; at 100 MHz 100000 reads >= 10 ms. At the slowest SCK
 * (divider 255, 195 kHz) a frame takes ~41 us: ample margin. */
#define FRAME_TIMEOUT_POLLS 100000u

static io_status_t spi_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    sf2_corespi_t *s = (sf2_corespi_t *)ctx;
    size_t sent = 0u;
    size_t recv = 0u;
    uint32_t idle = 0u;

    while (recv < len) {
        /* Avoid RX FIFO overflow: at most FIFO-depth frames in flight */
        while (sent < len && (sent - recv) < SF2_CORESPI_FIFO_DEPTH &&
               (REG(s->base, CSPI_STATUS) & SF2_CORESPI_ST_TXFULL) == 0u) {
            REG(s->base, CSPI_TXDATA) = (tx != NULL) ? tx[sent] : 0x00u;
            sent++;
        }
        if ((REG(s->base, CSPI_STATUS) & SF2_CORESPI_ST_RXEMPTY) == 0u) {
            uint8_t b = (uint8_t)REG(s->base, CSPI_RXDATA);
            if (rx != NULL) {
                rx[recv] = b;
            }
            recv++;
            idle = 0u;
        } else if (++idle > FRAME_TIMEOUT_POLLS) {
            /* The core returns no frames: reset the FIFOs so the next transfer starts clean */
            REG(s->base, CSPI_COMMAND) = CMD_FIFO_RESET;
            s->timeouts++;
            s->frames += (uint32_t)recv;
            return IO_ERR_TIMEOUT;
        }
    }
    s->frames += (uint32_t)len;
    return IO_OK;
}

/* Lock: interrupts disabled for the duration of a transaction (PRIMASK). The HI-3593 FIFO is
 * also read in the RxINT interrupt, so a transaction (CS asserted -> deasserted) must not be
 * interrupted. A 5-byte transaction at 1.56 MHz takes ~30 us. */
static uint32_t spi_lock(void *ctx)
{
    uint32_t primask = __get_PRIMASK();

    (void)ctx;
    __disable_irq();
    return primask;
}

static void spi_unlock(void *ctx, uint32_t key)
{
    (void)ctx;
    __set_PRIMASK(key);
}

static const io_spi_bus_ops_t s_ops = { spi_transfer, spi_lock, spi_unlock };

static uint32_t div_for(uint32_t pclk_hz, uint32_t sck_hz)
{
    /* SCK = PCLK / (2 (div + 1)) <= sck_hz  ->  div = ceil(PCLK / (2 sck)) - 1 */
    uint32_t d = (pclk_hz + 2u * sck_hz - 1u) / (2u * sck_hz);

    return (d == 0u) ? 0u : d - 1u;
}

static void apply(sf2_corespi_t *s)
{
    REG(s->base, CSPI_CTRL1) = 0u;                 /* the divider only updates while the core is stopped */
    REG(s->base, CSPI_CLK_DIV) = s->clk_div;
    REG(s->base, CSPI_CTRL2) = 0u;                 /* interrupts disabled (polled use) */
    REG(s->base, CSPI_COMMAND) = CMD_FIFO_RESET;
    REG(s->base, CSPI_INTCLEAR) = 0xFFu;
    REG(s->base, CSPI_SSEL) = 0x01u;               /* SS0 (not connected to a pin); CS via GPIO */
    REG(s->base, CSPI_CTRL1) = CTRL1_ENABLE | CTRL1_MASTER;
}

/* @requirement AIEB-IF-REQ-0005 */
io_status_t sf2_corespi_init(sf2_corespi_t *s, io_spi_bus_t *bus, addr_t base,
                             uint32_t pclk_hz, uint32_t sck_hz)
{
    if (s == NULL || bus == NULL || pclk_hz == 0u || sck_hz == 0u) {
        return IO_ERR_PARAM;
    }
    s->base = base;
    s->pclk_hz = pclk_hz;
    s->frames = 0u;
    s->timeouts = 0u;
    bus->ops = &s_ops;
    bus->ctx = s;
    return (sf2_corespi_set_sck(s, sck_hz) != 0u) ? IO_OK : IO_ERR_PARAM;
}

uint32_t sf2_corespi_set_sck(sf2_corespi_t *s, uint32_t sck_hz)
{
    if (sck_hz == 0u) {
        return 0u;
    }
    uint32_t d = div_for(s->pclk_hz, sck_hz);
    if (d > SF2_CORESPI_DIV_MAX) {
        return 0u;
    }
    s->clk_div = d;
    apply(s);
    return sf2_corespi_sck_hz(s);
}

uint32_t sf2_corespi_sck_hz(const sf2_corespi_t *s)
{
    return s->pclk_hz / (2u * (s->clk_div + 1u));
}

uint8_t sf2_corespi_status(const sf2_corespi_t *s)
{
    return (uint8_t)REG(s->base, CSPI_STATUS);
}

uint32_t sf2_corespi_probe(sf2_corespi_t *s)
{
    static const uint8_t pattern[] = { 0x55u, 0xAAu, 0x00u, 0xFFu };
    uint32_t errs = 0u;

    REG(s->base, CSPI_CTRL1) = 0u;
    for (uint32_t i = 0; i < sizeof(pattern); i++) {
        REG(s->base, CSPI_CLK_DIV) = pattern[i];
        if ((REG(s->base, CSPI_CLK_DIV) & 0xFFu) != pattern[i]) {
            errs++;
        }
    }
    apply(s);
    if ((REG(s->base, CSPI_CTRL1) & 0xFFu) != (CTRL1_ENABLE | CTRL1_MASTER)) {
        errs++;
    }
    if ((REG(s->base, CSPI_CLK_DIV) & 0xFFu) != s->clk_div) {
        errs++;
    }
    uint8_t st = sf2_corespi_status(s);
    if ((st & SF2_CORESPI_ST_RXEMPTY) == 0u || (st & SF2_CORESPI_ST_TXFULL) != 0u) {
        errs++;
    }
    return errs;
}
