/*
 * HI-3593 interrupt-driven reception: receiver FIFO -> ring buffer.
 *
 * Flow: when the HI-3593 receives a valid word it pulses the RxINT pin (FLAGINT = 0x00, the
 * default). The platform raises an interrupt on the rising edge of that pin and calls
 * hi3593_rxq_service() from the interrupt, which reads words until the device FIFO is empty
 * and pushes them into the queue. The application takes the words with hi3593_rxq_pop().
 *
 * No data is lost if an edge is missed: the whole FIFO is read on the next interrupt or when
 * hi3593_rxq_service() is called by polling.
 *
 * Because the SPI bus is used from the interrupt, the bus lock (io_spi_bus_ops_t.lock) must be
 * implemented. While interrupt-driven reception is enabled the application must not read the
 * same receiver with hi3593_rx_read().
 */
#ifndef HI3593_RXQ_H
#define HI3593_RXQ_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"
#include "ringbuf/ringbuf.h"

typedef struct {
    const hi3593_t *dev;
    hi3593_rx_t rx;
    ringbuf_t q;                    /* a429 words (uint32_t) */
    volatile uint32_t services;     /* number of service calls (interrupts) */
    volatile uint32_t words;        /* words pushed into the queue */
    volatile uint32_t spi_errors;
} hi3593_rxq_t;

/* storage: capacity uint32_t elements (power of 2). */
bool hi3593_rxq_init(hi3593_rxq_t *q, const hi3593_t *dev, hi3593_rx_t rx,
                     uint32_t *storage, uint32_t capacity);

/* Called from the interrupt (or by polling): reads until the FIFO is empty and queues the
 * words. Returns the number of words read. */
uint32_t hi3593_rxq_service(hi3593_rxq_t *q);

/* Application side */
bool hi3593_rxq_pop(hi3593_rxq_t *q, uint32_t *word);
uint32_t hi3593_rxq_count(const hi3593_rxq_t *q);
uint32_t hi3593_rxq_dropped(const hi3593_rxq_t *q);   /* lost while the queue was full */
void hi3593_rxq_clear(hi3593_rxq_t *q);               /* clears the queue and the counters */

#endif /* HI3593_RXQ_H */
