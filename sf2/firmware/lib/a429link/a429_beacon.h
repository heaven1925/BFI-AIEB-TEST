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
#include "a429link/a429_tx.h"

/* Optional notification for every beacon word: 'sent' is false if the TX FIFO was full. */
typedef void (*a429_beacon_word_cb_t)(void *user, uint32_t word, bool sent);

typedef struct {
    a429_tx_t *tx;
    const uint32_t *words;
    uint32_t count;
    uint8_t counter_label;      /* octal label carrying the sequence number (0 = none) */
    uint32_t period_ms;
    uint32_t next_ms;
    bool enabled;
    a429_beacon_word_cb_t on_word;  /* NULL = no notification (set after a429_beacon_init) */
    void *user;

    /* counters for inspection in the debugger */
    uint32_t seq;               /* frames (tables) transmitted */
    uint32_t skipped;           /* words not sent because the TX FIFO was full */
} a429_beacon_t;

void a429_beacon_init(a429_beacon_t *b, a429_tx_t *tx, const uint32_t *words, uint32_t count,
                      uint8_t counter_label, uint32_t period_ms, uint32_t now_ms);
void a429_beacon_poll(a429_beacon_t *b, uint32_t now_ms);

/* True if one of the beacon words carries this octal label. Used by the echo to recognise the
 * beacon's own words when the remote side sends them back (prevents an echo ping-pong). */
bool a429_beacon_has_label(const a429_beacon_t *b, uint8_t label);

#endif /* A429_BEACON_H */
