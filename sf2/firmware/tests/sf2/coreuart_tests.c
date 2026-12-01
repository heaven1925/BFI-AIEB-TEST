#include "sf2/coreuart_tests.h"
#include "io/io_time.h"

#define STATUS_TXRDY  0x01u
#define STATUS_RXRDY  0x02u
#define FIFO_PROBE    8u

void coreuart_test_presence(tk_ctx_t *t, void *arg)
{
    const coreuart_fixture_t *f = (const coreuart_fixture_t *)arg;
    sf2_coreuart_t *u = f->uart;
    uint32_t errs = sf2_coreuart_probe(u);
    uint8_t st = sf2_coreuart_status(u);

    tk_info(t, "address 0x%08X, status 0x%02X, baud %u (fractional divider %s)", (uint32_t)u->base, st,
            u->baud_actual, u->fraction_ok ? "present" : "MISSING");
    if (!tk_check(t, errs == 0u, "register write/read-back: %u errors (core missing in the FPGA or old "
                  "bitstream?)", errs)) {
        return;
    }
    tk_check(t, (st & STATUS_TXRDY) != 0u, "TXRDY must be 1 when idle");
    tk_check(t, u->fraction_ok, "no fractional baud register (old design with BAUD_VAL_FRCTN_EN = 0?)");

    /* TX FIFO: write FIFO_PROBE bytes back to back; is TXRDY still 1 after each write? */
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
             "TX FIFO appears missing: %u bytes accepted, TXRDY=%u (old design with TX_FIFO = 0?)",
             accepted, still_ready ? 1u : 0u);
    /* Wait until the bytes have left the line (so they do not affect the next tests) */
    io_delay_ms(2u + (FIFO_PROBE * 10000u) / (u->baud_actual != 0u ? u->baud_actual : 1u));
}

void coreuart_test_irq_lines(tk_ctx_t *t, void *arg)
{
    const coreuart_fixture_t *f = (const coreuart_fixture_t *)arg;
    sf2_coreuart_t *u = f->uart;
    uint32_t t0 = io_time_ms();

    /* Let the transmission finish (the TX interrupt disables itself) and RX become empty */
    while (!sf2_coreuart_tx_idle(u) && (uint32_t)(io_time_ms() - t0) < 50u) {
    }
    io_delay_ms(1u);

    bool rx_was_enabled = ((NVIC->ISER[(uint32_t)f->rx_irqn >> 5] >> ((uint32_t)f->rx_irqn & 31u)) & 1u) != 0u;
    NVIC_DisableIRQ(f->rx_irqn);
    /* If the channels are wired to each other, bytes sent by the other channel's presence
     * test may be waiting in this receiver: drain the hardware FIFO first (data discarded). */
    uint32_t drained = 0u;
    while ((sf2_coreuart_status(u) & STATUS_RXRDY) != 0u && drained < 512u) {
        (void)UART_get_rx(&u->drv, &(uint8_t){ 0u }, 1u);
        drained++;
    }
    uint8_t st = sf2_coreuart_status(u);
    NVIC_ClearPendingIRQ(f->rx_irqn);
    NVIC_ClearPendingIRQ(f->tx_irqn);
    io_delay_us(10u);
    uint32_t rx_pend = NVIC_GetPendingIRQ(f->rx_irqn);
    uint32_t tx_pend = NVIC_GetPendingIRQ(f->tx_irqn);
    uint8_t st_after = sf2_coreuart_status(u);
    if (rx_was_enabled) {
        NVIC_EnableIRQ(f->rx_irqn);
    }

    tk_info(t, "status 0x%02X; FabricIrq%d (RX) pending=%u, FabricIrq%d (TX) pending=%u%s",
            st, (int)f->rx_irqn - (int)FabricIrq0_IRQn, rx_pend,
            (int)f->tx_irqn - (int)FabricIrq0_IRQn, tx_pend,
            (drained != 0u) ? " (RX FIFO drained first)" : "");
    if (((st | st_after) & STATUS_RXRDY) != 0u) {
        tk_skip(t, "data arrived during the measurement; RX line could not be measured (noise on the line?)");
        return;
    }
    tk_check(t, tx_pend == 1u, "TX interrupt line must be 1 (TXRDY = 1): MSS_INT_F2M wiring?");
    tk_check(t, rx_pend == 0u, "RX interrupt line must be 0 (RX empty): line stuck or on the wrong bit");
}
