#include "spi_live.h"
#include "hi3593.h"
#include "a429_ext.h"   /* g_a429_flood_ic */
#include "main.h"

volatile spi_live_t g_spi_live;
volatile uint8_t g_spi_live_reset = 0;

static uint32_t s_last_tick;
static uint32_t s_last_err_tick;

static void reset_counters(void)
{
    for (int i = 0; i < 3; i++) {
        g_spi_live.ic[i].reads = 0u;
        g_spi_live.ic[i].errors = 0u;
        g_spi_live.ic[i].last_tsr = 0u;
        g_spi_live.ic[i].last_bad = 0u;
        g_spi_live.ic[i].last_err_ms = 0u;
    }
    g_spi_live.total_errors = 0u;
    g_spi_live.error_free_ms = 0u;
    s_last_err_tick = HAL_GetTick();
}

void SpiLive_Init(void)
{
    /* SPI birimini ilk okumadan once acar (ilk aktarim parazitini onler) ve entegreleri resetler */
    HI3593_HardwareReset();
    g_spi_live.enable = 1u;
    g_spi_live.period_ms = 10u;
    reset_counters();
    s_last_tick = HAL_GetTick();
}

void SpiLive_Poll(void)
{
    uint32_t now = HAL_GetTick();

    if (g_spi_live_reset) {
        g_spi_live_reset = 0u;
        reset_counters();
    }
    if (!g_spi_live.enable || (uint32_t)(now - s_last_tick) < g_spi_live.period_ms) {
        return;
    }
    s_last_tick = now;

    for (int i = 0; i < 3; i++) {
        volatile spi_live_ic_t *c = &g_spi_live.ic[i];
        uint8_t tsr = 0xEEu;
        HAL_StatusTypeDef st = HI3593_ReadReg((hi3593_dev_t)i, 0x80u, &tsr);

        /* Kesintisiz gonderim yapan entegrede TX FIFO bos olmayabilir: yalnizca
         * daima 0 olan bit 7..3 denetlenir. Digerlerinde TSR tam olarak 0x01 olmali. */
        uint8_t bad = (g_a429_flood_ic == (uint8_t)(i + 1))
                          ? (uint8_t)((tsr & 0xF8u) != 0u)
                          : (uint8_t)(tsr != 0x01u);

        c->reads++;
        c->last_tsr = tsr;
        if (st != HAL_OK || bad) {
            c->errors++;
            c->last_bad = tsr;
            c->last_err_ms = now;
            g_spi_live.total_errors++;
            s_last_err_tick = now;
        }
    }
    g_spi_live.error_free_ms = now - s_last_err_tick;
}
