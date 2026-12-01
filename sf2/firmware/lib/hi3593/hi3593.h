/*
 * HI-3593 ARINC 429 driver (platform independent).
 *
 * Depends only on io_spi_dev_t (SPI + CS) and io_time; it knows nothing about the MCU, the SPI
 * block or pin numbers. The same files can be used unchanged on an STM32 or any other MCU:
 * that platform's port layer provides io_spi_bus_t / io_pin_t and the board layer fills in
 * hi3593_t.
 *
 * An ARINC word is carried as uint32_t: bit 31 = ARINC bit 32 (parity) ... bits 0..7 = label
 * byte. On SPI the order is [31..24] [23..16] [15..8] [7..0] (label last).
 */
#ifndef HI3593_H
#define HI3593_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_spi.h"
#include "io/io_status.h"
#include "hi3593/hi3593_regs.h"

typedef struct hi3593 {
    io_spi_dev_t spi;
} hi3593_t;

typedef enum {
    HI3593_RX1 = 0,
    HI3593_RX2 = 1
} hi3593_rx_t;

/* ---- Normal operating configuration (line traffic, not SELFTEST) */
typedef struct {
    uint8_t aclk_div;          /* ACLKDIV register value (AIEB, 4 MHz oscillator: 0x04) */
    bool low_speed;            /* 12.5 kbit/s on the transmitter and both receivers */
    bool tx_label_flip;        /* TCR.TFLIP: reverse the label bit order on transmit */
    bool tx_hw_parity;         /* TCR.TPARITY: the device fills bit 32 with odd parity */
    bool rx_label_flip;        /* RxCR.RFLIP: reverse the label bit order on receive */
    bool rx_parity_check;      /* RxCR.PARITY: bit 32 is replaced by a parity-error flag */
} hi3593_config_t;

/* Soft reset, then ACLKDIV, TCR (TMODE = 1: words are sent as soon as they are written),
 * RX1CR/RX2CR (all labels accepted) and FLAGINT = 0 (RxINT pulses on every valid word).
 * The control registers are read back; IO_ERR_DEVICE if they do not match. */
io_status_t hi3593_configure(const hi3593_t *dev, const hi3593_config_t *cfg);

/* ---- Raw access */
io_status_t hi3593_command(const hi3593_t *dev, uint8_t op);
io_status_t hi3593_write(const hi3593_t *dev, uint8_t op, const uint8_t *data, uint32_t len);
io_status_t hi3593_read(const hi3593_t *dev, uint8_t op, uint8_t *data, uint32_t len);
io_status_t hi3593_write_reg(const hi3593_t *dev, uint8_t op, uint8_t value);
io_status_t hi3593_read_reg(const hi3593_t *dev, uint8_t op, uint8_t *value);

/* ---- Reset */
/* Pulses the MR pin (active high). On the AIEB MR is shared by all three devices: they are
 * reset together. */
void hi3593_hw_reset(const io_pin_t *mr);
io_status_t hi3593_soft_reset(const hi3593_t *dev);

/* ---- Transmitter */
io_status_t hi3593_tx_load(const hi3593_t *dev, uint32_t word);   /* append to the TX FIFO */
io_status_t hi3593_tx_send(const hi3593_t *dev);                  /* TMODE=0: send the FIFO */
io_status_t hi3593_tx_status(const hi3593_t *dev, uint8_t *tsr);

/* ---- Receivers */
io_status_t hi3593_rx_status(const hi3593_t *dev, hi3593_rx_t rx, uint8_t *sr);
/* If the FIFO is empty, returns IO_OK with *got = false (not IO_ERR_DEVICE). */
io_status_t hi3593_rx_read(const hi3593_t *dev, hi3593_rx_t rx, uint32_t *word, bool *got);

#endif /* HI3593_H */
