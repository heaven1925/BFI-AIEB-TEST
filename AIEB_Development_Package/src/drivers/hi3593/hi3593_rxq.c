#include "hi3593/hi3593_rxq.h"

/* The device RX FIFO holds 32 words; at most this many are read per call (protection against
 * an endless loop: a stuck MISO could keep reading "not empty"). */
#define HI3593_RX_FIFO_DEPTH 32u

bool hi3593_rxq_init(hi3593_rxq_t *q, const hi3593_t *dev, hi3593_rx_t rx,
                     uint32_t *storage, uint32_t capacity)
{
    q->dev = dev;
    q->rx = rx;
    q->services = 0u;
    q->words = 0u;
    q->spi_errors = 0u;
    return ringbuf_init(&q->q, storage, sizeof(uint32_t), capacity);
}

/* @requirement AIEB-LLR-0050 */
uint32_t hi3593_rxq_service(hi3593_rxq_t *q)
{
    uint32_t n = 0u;

    q->services++;
    while (n < HI3593_RX_FIFO_DEPTH) {
        uint32_t w;
        bool got = false;
        if (hi3593_rx_read(q->dev, q->rx, &w, &got) != IO_OK) {
            q->spi_errors++;
            break;
        }
        if (!got) {
            break;
        }
        (void)ringbuf_push(&q->q, &w);     /* if full, ringbuf counts it as dropped */
        n++;
    }
    q->words += n;
    return n;
}

bool hi3593_rxq_pop(hi3593_rxq_t *q, uint32_t *word)
{
    return ringbuf_pop(&q->q, word);
}

uint32_t hi3593_rxq_count(const hi3593_rxq_t *q)
{
    return ringbuf_count(&q->q);
}

uint32_t hi3593_rxq_dropped(const hi3593_rxq_t *q)
{
    return q->q.dropped;
}

void hi3593_rxq_clear(hi3593_rxq_t *q)
{
    ringbuf_clear(&q->q);
    q->q.dropped = 0u;
    q->services = 0u;
    q->words = 0u;
    q->spi_errors = 0u;
}
