/*
 * CoreUARTapb (UART in the fabric, FIC_0 APB) -> io_serial_t adapter.
 *
 * Two operating modes (same io_serial_t interface):
 *   polled          : write/read access the hardware FIFOs directly (initial state)
 *   interrupt-driven: after sf2_coreuart_enable_irq(). The RX interrupt drains the hardware
 *                     FIFO into a software ring buffer; write() fills the TX ring buffer and
 *                     enables the TX interrupt, which refills the hardware FIFO and disables
 *                     itself when the buffer is empty.
 *
 * Interrupt lines in the FPGA design (libero/scripts/create_project.tcl):
 *   RX: RXRDY (level) | short pulse on the rising edge of PARITY_ERR / FRAMING_ERR / OVERFLOW
 *       (libero/hdl/uart_rx_irq.v). In FIFO mode PARITY_ERR and FRAMING_ERR are cleared when
 *       the next character is received, not when RX data is read; wired as levels they would
 *       keep the interrupt asserted.
 *   TX: TXRDY (TX FIFO not full; always 1 when idle, so it is enabled only while data is
 *       pending)
 * The interrupt handlers (FabricIrqN_IRQHandler) live in the board layer and call
 * sf2_coreuart_rx_isr / sf2_coreuart_tx_isr from here.
 *
 * The baud calculation supports the fractional divider (CoreUARTapb 5.x, BAUD_VAL_FRCTN_EN=1,
 * CTRL3 register):
 *   divider = 16 x (BAUD_VALUE + 1 + fraction/8)
 * If the fraction is disabled in the FPGA design, CTRL3 reads back 0 and an integer divider is
 * used.
 */
#ifndef SF2_COREUART_H
#define SF2_COREUART_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_serial.h"
#include "ringbuf/ringbuf.h"
#include "drivers/CoreUARTapb/core_uart_apb.h"
#include "CMSIS/m2sxxx.h"

typedef struct {
    UART_instance_t drv;
    addr_t base;
    uint32_t pclk_hz;
    uint32_t baud_actual;       /* actual baud rate set */
    bool fraction_ok;           /* fractional divider present in hardware */

    /* interrupt-driven mode */
    bool irq_mode;
    IRQn_Type rx_irqn;
    IRQn_Type tx_irqn;
    ringbuf_t rxq;
    ringbuf_t txq;
    volatile uint32_t err_flags;    /* IO_SERIAL_ERR_* (accumulated in the ISR) */
    volatile uint32_t rx_isr_count;
    volatile uint32_t tx_isr_count;
} sf2_coreuart_t;

/* Starts 8N1 (polled) and fills in port. IO_ERR_PARAM: baud cannot be generated. */
io_status_t sf2_coreuart_init(sf2_coreuart_t *u, io_serial_t *port, addr_t base,
                              uint32_t pclk_hz, uint32_t baud);

/* Changes only the baud rate (call while receiver/transmitter are idle). */
io_status_t sf2_coreuart_set_baud(sf2_coreuart_t *u, uint32_t baud);

/* Switches to interrupt-driven mode. rx_buf/tx_buf: byte buffers, sizes a power of 2. */
io_status_t sf2_coreuart_enable_irq(sf2_coreuart_t *u, IRQn_Type rx_irqn, IRQn_Type tx_irqn,
                                    uint8_t *rx_buf, uint32_t rx_size,
                                    uint8_t *tx_buf, uint32_t tx_size);
/* Returns to polled mode (buffered data is discarded). */
void sf2_coreuart_disable_irq(sf2_coreuart_t *u);

/* Called from the interrupt handlers. */
void sf2_coreuart_rx_isr(sf2_coreuart_t *u);
void sf2_coreuart_tx_isr(sf2_coreuart_t *u);

/* Are the TX buffer and hardware FIFO empty? (the last byte may still be on the line) */
bool sf2_coreuart_tx_idle(const sf2_coreuart_t *u);

/* Register write/read-back check over APB: is the core present, is the bus working?
 * Writes patterns to the baud registers, reads them back and restores the old values.
 * Returns the number of errors. */
uint32_t sf2_coreuart_probe(const sf2_coreuart_t *u);

/* Status register (TXRDY=bit0, RXRDY=bit1, PARITY=bit2, OVERFLOW=bit3, FRAMING=bit4).
 * Note: reading it does not clear the error flags. */
uint8_t sf2_coreuart_status(const sf2_coreuart_t *u);

#endif /* SF2_COREUART_H */
