/*
 * ARINC 429 receive monitor: takes the words collected by interrupt-driven reception
 * (hi3593_rxq, RxINT interrupt -> queue) from both receivers of an HI-3593, checks the parity in
 * software (lib/a429) and reports every word through a callback.
 *
 * The receivers are expected to run with RxCR.PARITY = 0, so bit 32 holds the parity bit as
 * received and a429_parity_ok() can verify it.
 */
#ifndef A429_MONITOR_H
#define A429_MONITOR_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593_rxq.h"

typedef void (*a429_word_cb_t)(void *user, uint32_t rx_index, uint32_t word, bool parity_ok);

typedef struct {
    hi3593_rxq_t *rxq[2];       /* RX1, RX2 */
    a429_word_cb_t on_word;
    void *user;

    /* counters for inspection in the debugger */
    uint32_t words[2];
    uint32_t parity_errors[2];
} a429_monitor_t;

void a429_monitor_init(a429_monitor_t *m, hi3593_rxq_t *rx1, hi3593_rxq_t *rx2,
                       a429_word_cb_t on_word, void *user);
void a429_monitor_poll(a429_monitor_t *m);
uint32_t a429_monitor_dropped(const a429_monitor_t *m);   /* lost because a queue was full */

#endif /* A429_MONITOR_H */
