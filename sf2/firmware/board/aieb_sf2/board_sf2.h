/*
 * SF2-specific board objects. Only for SF2-specific tests (tests/sf2/); portable code uses
 * board.h.
 */
#ifndef BOARD_SF2_H
#define BOARD_SF2_H

#include "board.h"
#include "sf2/sf2_coreuart.h"
#include "sf2/sf2_corespi.h"

/* PL SPI core of HI-3593 #idx (CORESPI: SCK, register check, counters). */
sf2_corespi_t *board_sf2_a429_corespi(uint32_t idx);

/* CoreUARTapb object of an RS-422 channel (baud, fraction support, register check). */
sf2_coreuart_t *board_sf2_rs422_uart(board_rs422_t ch);

/* RS-422 interrupt lines (FPGA: MSS_INT_F2M[0..3] -> NVIC FabricIrq0..3) */
IRQn_Type board_sf2_rs422_rx_irqn(board_rs422_t ch);
IRQn_Type board_sf2_rs422_tx_irqn(board_rs422_t ch);

/* ARINC 429 IP core interrupt line (FPGA: MSS_INT_F2M[4] -> NVIC FabricIrq4) */
IRQn_Type board_sf2_a429ip_irqn(void);

/* MSS GPIO number of an HI-3593 RxINT pin (for the interrupt counter: sf2_gpio_irq_count) */
uint32_t board_sf2_a429_rxint_gpio(uint32_t idx, hi3593_rx_t rx);

#endif /* BOARD_SF2_H */
