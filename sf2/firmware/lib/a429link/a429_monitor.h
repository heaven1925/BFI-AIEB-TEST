/*
 * ARINC 429 receive monitor: takes the words collected by interrupt-driven reception from up to
 * A429_MONITOR_MAX_RX receivers, checks the parity in software (lib/a429) and reports every word
 * through a callback (rx_index = 0 for the first receiver, 1 for the second ...).
 *
 * Sources:
 *   a429_monitor_init_hi3593(): the two receivers of an HI-3593 (hi3593_rxq, RxINT -> queue).
 *                               Run the receivers with RxCR.PARITY = 0, so bit 32 holds the
 *                               parity bit as received.
 *   a429_monitor_init_a429ip(): receivers of the FPGA ARINC 429 IP core (a429ip_rxq, core
 *                               interrupt -> queues). Run them with parity_check = false, so
 *                               words with a parity error are delivered and reported here.
 */
#ifndef A429_MONITOR_H
#define A429_MONITOR_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593_rxq.h"
#include "a429ip/a429ip_rxq.h"

#define A429_MONITOR_MAX_RX 4u

typedef void (*a429_word_cb_t)(void *user, uint32_t rx_index, uint32_t word, bool parity_ok);

/* One receive queue: pop a word / number of words lost because the queue was full */
typedef struct {
    bool (*pop)(void *q, uint32_t *word);
    uint32_t (*dropped)(const void *q);
    void *q;
} a429_rx_source_t;

typedef struct {
    a429_rx_source_t src[A429_MONITOR_MAX_RX];
    uint32_t n;
    a429_word_cb_t on_word;
    void *user;

    /* counters for inspection in the debugger */
    uint32_t words[A429_MONITOR_MAX_RX];
    uint32_t parity_errors[A429_MONITOR_MAX_RX];
} a429_monitor_t;

void a429_monitor_init(a429_monitor_t *m, const a429_rx_source_t *src, uint32_t n,
                       a429_word_cb_t on_word, void *user);
void a429_monitor_init_hi3593(a429_monitor_t *m, hi3593_rxq_t *rx1, hi3593_rxq_t *rx2,
                              a429_word_cb_t on_word, void *user);
void a429_monitor_init_a429ip(a429_monitor_t *m, a429ip_rxq_t *const *queues, uint32_t n,
                              a429_word_cb_t on_word, void *user);
void a429_monitor_poll(a429_monitor_t *m);
uint32_t a429_monitor_dropped(const a429_monitor_t *m);   /* lost because a queue was full */

#endif /* A429_MONITOR_H */
