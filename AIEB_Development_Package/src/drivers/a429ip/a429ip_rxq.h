/*
 * Interrupt-driven reception for the ARINC 429 IP core: one software queue per receiver.
 *
 * The core has a single interrupt line (IRQSTAT & IRQEN). a429ip_rxq_service() is called from
 * that interrupt: for every receiver it counts and clears the sticky error flags and moves the
 * words of the hardware FIFO into the receiver's queue. The application pops from the queues
 * and never touches the RX registers.
 *
 * Use: a429ip_rxq_init() per receiver, then a429ip_irq_enable(dev, A429IP_IRQ_RX_DATA(0) | ...).
 * The RX_DATA interrupt is a level: it stays active until the FIFO is empty, so one service
 * call per interrupt is enough.
 */
#ifndef A429IP_RXQ_H
#define A429IP_RXQ_H

#include <stdbool.h>
#include <stdint.h>
#include "a429ip/a429ip.h"
#include "ringbuf/ringbuf.h"

typedef struct {
    const a429ip_t *dev;
    uint32_t ch;
    ringbuf_t q;                     /* wire-order words (uint32_t) */
    volatile uint32_t words;         /* words moved into the queue */
    volatile uint32_t err_overflow;  /* hardware FIFO overflow events (word lost in the core) */
    volatile uint32_t err_parity;    /* parity errors (only with parity_check) */
    volatile uint32_t err_frame;     /* frame errors (bit timing / length) */
} a429ip_rxq_t;

/* storage: capacity uint32_t elements (power of 2). */
bool a429ip_rxq_init(a429ip_rxq_t *q, const a429ip_t *dev, uint32_t ch, uint32_t *storage,
                     uint32_t capacity);

/* Interrupt handler body: services every queue in the array. Returns the words moved. */
uint32_t a429ip_rxq_service(a429ip_rxq_t *const *queues, uint32_t n);

bool a429ip_rxq_pop(a429ip_rxq_t *q, uint32_t *word);
uint32_t a429ip_rxq_count(const a429ip_rxq_t *q);
uint32_t a429ip_rxq_dropped(const a429ip_rxq_t *q);  /* lost because the software queue was full */
void a429ip_rxq_clear(a429ip_rxq_t *q);              /* queue and counters */

#endif /* A429IP_RXQ_H */
