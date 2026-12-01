/*
 * Board layer: M2S090TS kit + AIEB FPGA design (libero/).
 *
 * The single entry point of the application and the tests into the hardware ("composition
 * root"): which HI-3593 sits on which SPI, which CS/MR/interrupt pin, which UART drives which
 * RS-422 channel, clock and baud settings are known only here. Only abstract objects
 * (hi3593_t, io_serial_t, io_pin_t) are exposed, so the upper layers do not depend on SF2.
 *
 * For another board/MCU a new board/<name>/board.c providing the same board.h is sufficient.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_serial.h"
#include "io/io_spi.h"
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"
#include "a429ip/a429ip.h"
#include "a429ip/a429ip_rxq.h"

#define BOARD_NAME            "M2S090TS kit + AIEB (SF2 MSS, PL SPI)"

/* ---- HI-3593 (ARINC 429) */
#define BOARD_A429_COUNT      3u
/* AIEB local oscillator is 4 MHz (measured in the STM32 project): DS3593 Table 2 -> 0x04 */
#define BOARD_A429_ACLK_DIV   0x04u

/* ---- ARINC 429 IP core (FPGA) with HI-8596 line drivers and HI-8591 line receivers */
#define BOARD_A429IP_TX_COUNT 2u          /* TX1 -> HI-8596 #1, TX2 -> HI-8596 #2 */
#define BOARD_A429IP_RX_COUNT 2u          /* RX1 <- HI-8591 #1, RX2 <- HI-8591 #2 */

/* ---- RS-422 */
typedef enum {
    BOARD_RS422_2 = 0,
    BOARD_RS422_3 = 1,
    BOARD_RS422_COUNT
} board_rs422_t;
#define BOARD_RS422_DEFAULT_BAUD 115200u

/* Initialises the clock, GPIO (safe states: LEDs off, CS_N=1, MR=0), console, SPI and the
 * RS-422 UARTs, and applies an MR pulse to the HI-3593s. First call in main(). */
void board_init(void);

/* ---- Console (MMUART_1, FlashPro5 USB serial, 115200 8N1) */
const io_serial_t *board_console(void);

/* ---- HI-3593 */
const hi3593_t *board_a429(uint32_t idx);                 /* 0..2 -> #1..#3 */
const io_spi_bus_t *board_a429_spi(uint32_t idx);         /* SPI bus of the device (PL SPI) */
const io_pin_t *board_a429_mr(void);                      /* shared MR (active high) */
const io_pin_t *board_a429_rxint(uint32_t idx, hi3593_rx_t rx);  /* R1INT / R2INT */
/* Restores the HI-3593 SPI settings (default SCK) after tests that change SCK. */
void board_a429_spi_restore(void);
uint32_t board_a429_spi_hz(void);                         /* default SCK (same on all three buses) */

/* Interrupt-driven reception: queues of the device's two receivers. Interrupt on the RxINT
 * (R1INT/R2INT) edge, FIFO -> queue inside the interrupt. Default: disabled (the tests also
 * read the device directly). */
hi3593_rxq_t *board_a429_rxq(uint32_t idx, hi3593_rx_t rx);
void board_a429_rx_irq(uint32_t idx, bool enable);

/* ---- ARINC 429 IP core: the device, and interrupt-driven reception into one queue per
 * receiver (channel 0 = RX1, 1 = RX2). board_init() leaves every channel disabled (lines at
 * NULL) and the interrupt off. */
const a429ip_t *board_a429ip(void);
a429ip_rxq_t *board_a429ip_rxq(uint32_t rx);
void board_a429ip_rx_irq(bool enable);

/* ---- RS-422 */
typedef enum {
    BOARD_IO_POLL = 0,   /* polled: hardware FIFO accessed directly */
    BOARD_IO_IRQ  = 1    /* interrupt-driven: RX/TX interrupts + ring buffers (default) */
} board_io_mode_t;

const io_serial_t *board_rs422(board_rs422_t ch);
const char *board_rs422_name(board_rs422_t ch);
/* Changes the baud rate; returns the actual (divider-derived) baud, 0 if impossible. */
uint32_t board_rs422_set_baud(board_rs422_t ch, uint32_t baud);
void board_rs422_set_mode(board_rs422_t ch, board_io_mode_t mode);
board_io_mode_t board_rs422_mode(board_rs422_t ch);

/* ---- LEDs (8): bit i = 1 -> LED i on */
void board_leds(uint8_t on_mask);

#endif /* BOARD_H */
