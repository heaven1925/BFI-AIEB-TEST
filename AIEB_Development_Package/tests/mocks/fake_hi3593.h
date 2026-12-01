/**
 * @file fake_hi3593.h
 * @brief Behavioural model of the Holt HI-3593 on an io_spi_bus_t, for host tests.
 *
 * Models the SPI op-code protocol of DS3593 used by the driver: commands, control register
 * writes/reads, TX FIFO load (32 words), RX FIFO reads (32 words per receiver), status
 * registers, TCR.TMODE (immediate transmit) / TX send command, TCR.SELFTEST internal loopback
 * (receiver 1 gets the word, receiver 2 its complement), TCR.TPARITY/ODDEVEN and RxCR.PARITY.
 *
 * Each fake device has its own bus and chip-select pin (as on the AIEB). Every transaction
 * (CS low .. CS high) is logged. Fault injection: absent device (MISO 0xFF), failing transfers,
 * stuck register read-back, transmitter hold (FIFO fills up).
 */
#ifndef FAKE_HI3593_H
#define FAKE_HI3593_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_spi.h"

#define FAKE_HI3593_FIFO      32u
#define FAKE_HI3593_LOG       512u
#define FAKE_HI3593_LINE      256u

typedef struct {
    uint8_t op;
    uint8_t len;              /* data bytes after the op-code */
    uint8_t data[4];
} fake_hi3593_xfer_t;

typedef struct {
    uint32_t w[FAKE_HI3593_FIFO];
    uint32_t head;
    uint32_t count;
} fake_hi3593_fifo_t;

typedef struct fake_hi3593 {
    /* objects handed to the code under test */
    io_spi_bus_t bus;
    io_spi_dev_t dev;

    /* registers */
    uint8_t tcr, rxcr[2], flagint, aclkdiv;
    fake_hi3593_fifo_t txf, rxf[2];

    /* "line" output (words transmitted when not in SELFTEST) */
    uint32_t line[FAKE_HI3593_LINE];
    uint32_t line_count;

    /* fault injection */
    bool absent;              /* MISO reads 0xFF, writes have no effect */
    uint32_t fail_transfers;  /* next N transfer() calls return IO_ERR_BUS */
    uint32_t fail_at;         /* != 0: the transfer() call with this sequence number fails once */
    int16_t stuck_read[256];  /* >= 0: value returned by read op-code (index = op-code) */
    bool tx_hold;             /* transmitter stalled: words stay in the TX FIFO */

    /* transaction state + log */
    bool cs_active;
    uint32_t byte_idx;
    uint8_t cur_op;
    uint8_t wbuf[8];
    uint32_t rword;           /* word being read (FIFO read) */
    fake_hi3593_xfer_t log[FAKE_HI3593_LOG];
    uint32_t log_count;
    uint32_t soft_resets;
    uint32_t transfers;
} fake_hi3593_t;

/** Initialises the model (power-on reset values) and its bus/CS objects. cs_id: pin number in logs. */
void fake_hi3593_init(fake_hi3593_t *f, uint32_t cs_id);
/** Master reset (MR pin / op-code 0x04): every register 0, FIFOs empty. */
void fake_hi3593_master_reset(fake_hi3593_t *f);
/** A word arrives on receiver rx (0/1) from the line (dropped when the FIFO is full). */
void fake_hi3593_rx_line(fake_hi3593_t *f, uint32_t rx, uint32_t word);
/** Transmits the words held in the TX FIFO (tx_hold released). */
void fake_hi3593_tx_flush(fake_hi3593_t *f);
/** Takes the oldest transmitted line word; false when none. */
bool fake_hi3593_line_pop(fake_hi3593_t *f, uint32_t *word);
void fake_hi3593_clear_log(fake_hi3593_t *f);
uint32_t fake_hi3593_fifo_count(const fake_hi3593_fifo_t *q);

#endif /* FAKE_HI3593_H */
