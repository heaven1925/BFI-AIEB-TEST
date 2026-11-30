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

/* Kilit: islem suresince kesmeler kapali (PRIMASK). 1.56 MHz'de 5 baytlik HI-3593 islemi
 * ~40 us surer; UART'lar FIFO'lu oldugu icin bu gecikme veri kaybettirmez. */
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
    /* configure_master_mode ayarlari yalnizca saklar; set_slave_select yazmaclara uygular
     * (SCK bosta dogru seviyeye burada oturur, CS'ler henuz pasiftir). */
    MSS_SPI_set_slave_select(cfg->inst, MSS_SPI_SLAVE_0);

    bus->ops = &s_ops;
    bus->ctx = (void *)cfg;
}

uint32_t sf2_spi_sck_hz(const sf2_spi_cfg_t *cfg)
{
    /* SPI_0 APB_0'da, SPI_1 APB_1'de. */
    uint32_t pclk = (cfg->inst == &g_mss_spi0) ? g_FrequencyPCLK0 : g_FrequencyPCLK1;

    return pclk / cfg->clk_div;
}
