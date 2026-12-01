/*
 * ARINC 429 beacon: transmits a fixed table of words periodically, like an avionics source
 * that broadcasts its labels at a repetition rate.
 *
 * The words are wire-order lib/a429 words. If 'counter_label' is non-zero, the word with that
 * label carries a running sequence number in its data field (parity recomputed), so the
 * receiver can detect lost or repeated words.
 */
#ifndef A429_BEACON_H
#define A429_BEACON_H

#include <stdbool.h>
#include <stdint.h>
#include "a429_tx.h"

typedef struct {
    a429_tx_t *tx;
    const uint32_t *words;
    uint32_t count;
    uint8_t counter_label;      /* octal label carrying the sequence number (0 = none) */
    uint32_t period_ms;
    uint32_t next_ms;
    bool enabled;

    /* counters for inspection in the debugger */
    uint32_t seq;               /* frames (tables) transmitted */
    uint32_t skipped;           /* words not sent because the TX FIFO was full */
} a429_beacon_t;

void a429_beacon_init(a429_beacon_t *b, a429_tx_t *tx, const uint32_t *words, uint32_t count,
                      uint8_t counter_label, uint32_t period_ms, uint32_t now_ms);
void a429_beacon_poll(a429_beacon_t *b, uint32_t now_ms);

#endif /* A429_BEACON_H */
