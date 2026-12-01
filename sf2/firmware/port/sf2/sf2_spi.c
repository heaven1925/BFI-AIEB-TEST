#include "sf2/sf2_spi.h"
#include "CMSIS/system_m2sxxx.h"

static io_status_t spi_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    const sf2_spi_cfg_t *cfg = (const sf2_spi_cfg_t *)ctx;

    for (size_t i = 0; i < len; i++) {
        uint32_t r = MSS_SPI_transfer_frame(cfg->inst, (tx != NULL) ? tx[i] : 0x00u);
        if (rx != NULL) {
            rx[i] = (uint8_t)r;
        }
    }
    return IO_OK;
}

/* Lock: interrupts disabled for the duration of a transaction (PRIMASK). A 5-byte HI-3593
 * transaction at 1.56 MHz takes ~40 us; the UARTs have FIFOs, so no data is lost. */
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

void sf2_spi_bus_init(io_spi_bus_t *bus, const sf2_spi_cfg_t *cfg)
{
    MSS_SPI_init(cfg->inst);
    MSS_SPI_configure_master_mode(cfg->inst, MSS_SPI_SLAVE_0, cfg->mode, cfg->clk_div, 8u);
    /* configure_master_mode only stores the settings; set_slave_select applies them to the
     * registers (SCK settles to its idle level here while the CS lines are still inactive). */
    MSS_SPI_set_slave_select(cfg->inst, MSS_SPI_SLAVE_0);

    bus->ops = &s_ops;
    bus->ctx = (void *)cfg;
}

uint32_t sf2_spi_sck_hz(const sf2_spi_cfg_t *cfg)
{
    /* SPI_0 is on APB_0, SPI_1 on APB_1. */
    uint32_t pclk = (cfg->inst == &g_mss_spi0) ? g_FrequencyPCLK0 : g_FrequencyPCLK1;

    return pclk / cfg->clk_div;
}
