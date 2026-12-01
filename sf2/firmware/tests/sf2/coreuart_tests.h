/*
 * CoreUARTapb (UART in the FPGA) presence test - SmartFusion2 specific, no cable needed.
 *
 * Verifies that the FPGA design is loaded correctly and the FIC_0 APB path works:
 *   - patterns are written to the baud registers and read back (is the core at that address?)
 *   - is the fractional baud register (CTRL3) present? (BAUD_VAL_FRCTN_EN = 1 in the design)
 *   - is the TX FIFO present? (writing several bytes back to back must not drop TXRDY; without a
 *     FIFO it drops after the second byte). These bytes are really sent on the line.
 */
#ifndef COREUART_TESTS_H
#define COREUART_TESTS_H

#include "sf2/sf2_coreuart.h"
#include "testkit/testkit.h"

typedef struct {
    const char *name;
    sf2_coreuart_t *uart;
    IRQn_Type rx_irqn;     /* FPGA: RXRDY | error pulses */
    IRQn_Type tx_irqn;     /* FPGA: TXRDY */
} coreuart_fixture_t;

void coreuart_test_presence(tk_ctx_t *t, void *arg);

/* Interrupt lines (no cable needed): for level interrupts the NVIC "pending" bit is set while
 * the line is 1, even if the interrupt is disabled. When idle the TX line (TXRDY) must be 1 and
 * the RX line 0. Catches a line wired to the wrong MSS_INT_F2M bit or not wired at all. */
void coreuart_test_irq_lines(tk_ctx_t *t, void *arg);

#endif /* COREUART_TESTS_H */
