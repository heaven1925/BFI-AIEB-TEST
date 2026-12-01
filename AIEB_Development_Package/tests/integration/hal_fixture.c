#include "hal_fixture.h"
#include <string.h>

hal_fx_t g_fx;

static void spi_irq(uint32_t device, uint32_t receiver, bool enable)
{
    g_fx.spi_irq_calls++;
    if (device < AIEB_HAL_A429_SPI_DEVICES && receiver < 2u) {
        g_fx.spi_irq_on[device][receiver] = enable;
    }
}

static void pl_irq(bool enable)
{
    g_fx.pl_irq_calls++;
    g_fx.pl_irq_on = enable;
}

static uint32_t set_baud(uint32_t channel, uint32_t baud)
{
    g_fx.baud_calls++;
    if (channel < AIEB_HAL_RS422_CHANNELS) {
        g_fx.baud_last[channel] = baud;
    }
    /* CoreUARTapb-like rounding: 100 MHz / (16 x divider), reported as the "actual" rate */
    return g_fx.baud_fail ? 0u : baud - (baud / 1000u);
}

void fx_setup(bool irq)
{
    if (aieb_hal_is_initialized()) {
        (void)aieb_hal_deinit();
    }
    memset(&g_fx, 0, sizeof(g_fx));
    stub_time_reset();
    mock_pin_reset();
    fake_a429ip_reset();
    for (uint32_t i = 0u; i < AIEB_HAL_A429_SPI_DEVICES; i++) {
        fake_hi3593_init(&g_fx.spi[i], 8u + i);
        g_fx.port.a429_spi_dev[i] = &g_fx.spi[i].dev;
    }
    g_fx.mr = (io_pin_t)MOCK_PIN(FX_MR_PIN);
    g_fx.port.a429_spi_master_reset = &g_fx.mr;
    g_fx.port.a429_spi_aclk_div = 0x04u;
    g_fx.port.a429_pl_base = fake_a429ip_base();
    for (uint32_t ch = 0u; ch < AIEB_HAL_RS422_CHANNELS; ch++) {
        mock_serial_init(&g_fx.ser[ch], &g_fx.ser_port[ch]);
        g_fx.port.rs422[ch] = &g_fx.ser_port[ch];
    }
    g_fx.port.rs422_set_baud = set_baud;
    if (irq) {
        g_fx.port.a429_spi_rx_irq_enable = spi_irq;
        g_fx.port.a429_pl_irq_enable = pl_irq;
    }
}

aieb_status_t fx_init(bool irq)
{
    fx_setup(irq);
    return aieb_hal_init(&g_fx.port);
}

void fx_teardown(void)
{
    if (aieb_hal_is_initialized()) {
        (void)aieb_hal_deinit();
    }
}

uint32_t fx_spi_ops(uint32_t dev, uint8_t op)
{
    uint32_t n = 0u;

    for (uint32_t i = 0u; i < g_fx.spi[dev].log_count && i < FAKE_HI3593_LOG; i++) {
        n += (g_fx.spi[dev].log[i].op == op) ? 1u : 0u;
    }
    return n;
}
