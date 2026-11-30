#include "sf2/coreuart_tests.h"
#include "io/io_time.h"

#define STATUS_TXRDY  0x01u
#define FIFO_PROBE    8u

void coreuart_test_presence(tk_ctx_t *t, void *arg)
{
    const coreuart_fixture_t *f = (const coreuart_fixture_t *)arg;
    sf2_coreuart_t *u = f->uart;
    uint32_t errs = sf2_coreuart_probe(u);
    uint8_t st = sf2_coreuart_status(u);

    tk_info(t, "adres 0x%08X, durum 0x%02X, baud %u (kesirli bolen %s)", (uint32_t)u->base, st,
            u->baud_actual, u->fraction_ok ? "var" : "YOK");
    if (!tk_check(t, errs == 0u, "yazmac yaz-oku: %u hata (FPGA'da cekirdek yok ya da eski "
                  "bitstream?)", errs)) {
        return;
    }
    tk_check(t, (st & STATUS_TXRDY) != 0u, "bosta TXRDY = 1 olmali");
    tk_check(t, u->fraction_ok, "kesirli baud yazmaci yok (BAUD_VAL_FRCTN_EN = 0 olan eski tasarim?)");

    /* TX FIFO: arka arkaya FIFO_PROBE bayt yaz; her yazmadan sonra TXRDY hala 1 mi? */
    static const uint8_t fill[FIFO_PROBE] = { 0x55u, 0x55u, 0x55u, 0x55u, 0x55u, 0x55u, 0x55u, 0x55u };
    uint32_t accepted = 0u;
    for (uint32_t i = 0; i < FIFO_PROBE; i++) {
        if ((sf2_coreuart_status(u) & STATUS_TXRDY) == 0u) {
            break;
        }
        accepted += (uint32_t)UART_fill_tx_fifo(&u->drv, &fill[i], 1u);
    }
    bool still_ready = (sf2_coreuart_status(u) & STATUS_TXRDY) != 0u;
    tk_check(t, accepted == FIFO_PROBE && still_ready,
             "TX FIFO yok gibi: %u bayt kabul edildi, TXRDY=%u (TX_FIFO = 0 olan eski tasarim?)",
             accepted, still_ready ? 1u : 0u);
    /* Gonderilen baytlarin hattan cikmasini bekle (sonraki testleri etkilemesin) */
    io_delay_ms(2u + (FIFO_PROBE * 10000u) / (u->baud_actual != 0u ? u->baud_actual : 1u));
}

void coreuart_test_irq_lines(tk_ctx_t *t, void *arg)
{
    const coreuart_fixture_t *f = (const coreuart_fixture_t *)arg;
    sf2_coreuart_t *u = f->uart;
    uint32_t t0 = io_time_ms();

    /* Gonderim bitsin (TX kesmesi kendini kapatir) ve RX bos olsun */
    while (!sf2_coreuart_tx_idle(u) && (uint32_t)(io_time_ms() - t0) < 50u) {
    }
    io_delay_ms(1u);

    bool rx_was_enabled = ((NVIC->ISER[(uint32_t)f->rx_irqn >> 5] >> ((uint32_t)f->rx_irqn & 31u)) & 1u) != 0u;
    NVIC_DisableIRQ(f->rx_irqn);
    uint8_t st = sf2_coreuart_status(u);
    NVIC_ClearPendingIRQ(f->rx_irqn);
    NVIC_ClearPendingIRQ(f->tx_irqn);
    io_delay_us(10u);
    uint32_t rx_pend = NVIC_GetPendingIRQ(f->rx_irqn);
    uint32_t tx_pend = NVIC_GetPendingIRQ(f->tx_irqn);
    if (rx_was_enabled) {
        NVIC_EnableIRQ(f->rx_irqn);
    }

    tk_info(t, "durum 0x%02X; FabricIrq%d (RX) bekleyen=%u, FabricIrq%d (TX) bekleyen=%u",
            st, (int)f->rx_irqn - (int)FabricIrq0_IRQn, rx_pend,
            (int)f->tx_irqn - (int)FabricIrq0_IRQn, tx_pend);
    if ((st & 0x1Eu) != 0u) {
        tk_skip(t, "RX tarafinda veri/hata bekliyor (hatta veri var); RX hatti olculemedi");
        return;
    }
    tk_check(t, tx_pend == 1u, "TX kesme hatti 1 olmali (TXRDY = 1): MSS_INT_F2M baglantisi?");
    tk_check(t, rx_pend == 0u, "RX kesme hatti 0 olmali (RX bos): hat takili ya da yanlis bitte");
}
