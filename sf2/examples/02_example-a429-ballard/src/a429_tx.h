/*
 * ARINC 429 transmit helper: sends wire-order words (lib/a429 format) through an HI-3593.
 *
 * The device must be configured with TCR.TMODE = 1 (hi3593_configure()), so every word written
 * to the TX FIFO is transmitted at once. A word is not written while the TX FIFO is full; it is
 * counted in 'fifo_full' instead (non-blocking).
 */
#ifndef A429_TX_H
#define A429_TX_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"

typedef struct {
    const hi3593_t *dev;

    /* counters for inspection in the debugger */
    uint32_t sent;
    uint32_t fifo_full;
    uint32_t spi_errors;
} a429_tx_t;

void a429_tx_init(a429_tx_t *tx, const hi3593_t *dev);
bool a429_tx_send(a429_tx_t *tx, uint32_t word);

#endif /* A429_TX_H */
