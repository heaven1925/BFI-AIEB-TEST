/*
 * ARINC 429 IP core tests (portable: only the a429ip driver, lib/a429 and io_time).
 * None of them needs a cable: the line tests use the core's internal loopback (TX n -> RX n,
 * line outputs held at NULL).
 *
 *  presence      : ID register, channel count and FIFO depths (CFG), SCRATCH read/write patterns.
 *  loopback      : every TX -> RX pair at 100 and 12.5 kbit/s: words arrive unchanged, in order,
 *                  only on the paired receiver, no error flags; the measured word time
 *                  verifies the bit timing (CLK_HZ generic = fabric clock).
 *  parity        : receiver parity check on: an even-parity word is dropped and sets PERR;
 *                  check off: the word is delivered and a429_parity_ok() reports it.
 *  label filter  : only the allowed labels pass (verifies the label bit order of the filter).
 *  TX FIFO       : the FIFO accepts exactly its depth while the transmitter is disabled; the
 *                  next write is refused (no overflow flag), disabling empties it.
 *  interrupt RX  : the core's interrupt (RX FIFO not empty) moves the words into the software
 *                  queues; the main loop does not read the RX registers.
 *
 * If "presence" fails (bitstream without the IP core), the other tests are reported as SKIP.
 */
#ifndef A429IP_TESTS_H
#define A429IP_TESTS_H

#include <stdbool.h>
#include <stdint.h>
#include "a429ip/a429ip.h"
#include "a429ip/a429ip_rxq.h"
#include "testkit/testkit.h"

typedef struct {
    const a429ip_t *dev;
    uint32_t n_tx;                      /* expected number of transmitters (AIEB: 2) */
    uint32_t n_rx;                      /* expected number of receivers (AIEB: 2) */
    a429ip_rxq_t *rxq[A429IP_MAX_CH];   /* interrupt-driven receive queues (interrupt RX test) */
    void (*irq_ctl)(bool enable);       /* board: enable/disable the core's RX interrupt */
    bool present;                       /* set by the presence test */
} a429ip_fixture_t;

void a429ip_test_presence(tk_ctx_t *t, void *arg);
void a429ip_test_loopback(tk_ctx_t *t, void *arg);
void a429ip_test_parity(tk_ctx_t *t, void *arg);
void a429ip_test_label_filter(tk_ctx_t *t, void *arg);
void a429ip_test_tx_fifo(tk_ctx_t *t, void *arg);
void a429ip_test_irq_rx(tk_ctx_t *t, void *arg);

#endif /* A429IP_TESTS_H */
