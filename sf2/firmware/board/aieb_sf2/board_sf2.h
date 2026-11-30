/*
 * Kartin SF2'ye ozgu nesneleri. Yalnizca SF2'ye ozgu testler (tests/sf2/) icindir;
 * tasinabilir kod board.h'i kullanir.
 */
#ifndef BOARD_SF2_H
#define BOARD_SF2_H

#include "board.h"
#include "sf2/sf2_coreuart.h"
#include "sf2/sf2_spi.h"

/* HI-3593 SPI ayarlari (MSS SPI_1, mod 0, bolen). */
const sf2_spi_cfg_t *board_sf2_a429_spi_cfg(void);

/* RS-422 kanalinin CoreUARTapb nesnesi (baud, kesir destegi, yazmac denetimi). */
sf2_coreuart_t *board_sf2_rs422_uart(board_rs422_t ch);

/* RS-422 kesme hatlari (FPGA: MSS_INT_F2M[0..3] -> NVIC FabricIrq0..3) */
IRQn_Type board_sf2_rs422_rx_irqn(board_rs422_t ch);
IRQn_Type board_sf2_rs422_tx_irqn(board_rs422_t ch);

/* HI-3593 RxINT pininin MSS GPIO numarasi (kesme sayaci icin: sf2_gpio_irq_count) */
uint32_t board_sf2_a429_rxint_gpio(uint32_t idx, hi3593_rx_t rx);

#endif /* BOARD_SF2_H */
