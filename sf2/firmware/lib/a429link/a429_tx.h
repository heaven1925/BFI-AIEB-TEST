/*
 * ARINC 429 transmit helper: sends wire-order words (lib/a429 format) through a transmitter
 * backend and counts the result. Non-blocking: a word is not written while the transmit FIFO is
 * full; it is counted in 'fifo_full' instead.
 *
 * Backends:
 *   a429_tx_init_hi3593(): HI-3593 over SPI. The device must be configured with TCR.TMODE = 1
 *                          (hi3593_configure()), so every word written is transmitted at once.
 *   a429_tx_init_a429ip(): one transmitter channel of the FPGA ARINC 429 IP core (HI-8596 line
 *                          driver on the AIEB). The channel must be enabled (a429ip_tx_enable()).
 */
#ifndef A429_TX_H
#define A429_TX_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"
#include "a429ip/a429ip.h"

/* Writes one word. Returns true if written; false if the FIFO is full (*io_error = false) or
 * the device could not be accessed (*io_error = true). */
typedef bool (*a429_tx_write_fn)(const void *dev, uint32_t unit, uint32_t word, bool *io_error);

typedef struct {
    a429_tx_write_fn write;
    const void *dev;
    uint32_t unit;              /* channel number for multi-channel backends */

    /* counters for inspection in the debugger */
    uint32_t sent;
    uint32_t fifo_full;
    uint32_t io_errors;         /* bus (SPI) access errors */
} a429_tx_t;

void a429_tx_init(a429_tx_t *tx, a429_tx_write_fn write, const void *dev, uint32_t unit);
void a429_tx_init_hi3593(a429_tx_t *tx, const hi3593_t *dev);
void a429_tx_init_a429ip(a429_tx_t *tx, const a429ip_t *dev, uint32_t ch);
bool a429_tx_send(a429_tx_t *tx, uint32_t word);

#endif /* A429_TX_H */
