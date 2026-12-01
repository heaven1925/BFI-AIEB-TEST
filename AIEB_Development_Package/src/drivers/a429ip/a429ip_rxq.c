#include "a429ip/a429ip_rxq.h"

bool a429ip_rxq_init(a429ip_rxq_t *q, const a429ip_t *dev, uint32_t ch, uint32_t *storage,
                     uint32_t capacity)
{
    q->dev = dev;
    q->ch = ch;
    q->words = 0u;
    q->err_overflow = 0u;
    q->err_parity = 0u;
    q->err_frame = 0u;
    return ringbuf_init(&q->q, storage, sizeof(uint32_t), capacity);
}

/* @requirement AIEB-LLR-0051 */
static uint32_t service_one(a429ip_rxq_t *q)
{
    uint32_t st = a429ip_rx_status(q->dev, q->ch);
    uint32_t n = A429IP_STAT_COUNT(st);      /* bounded by the FIFO depth: no endless loop */
    uint32_t moved = 0u;

    if ((st & A429IP_RXS_ERRORS) != 0u) {
        q->err_overflow += (st & A429IP_RXS_OVF) ? 1u : 0u;
        q->err_parity += (st & A429IP_RXS_PERR) ? 1u : 0u;
        q->err_frame += (st & A429IP_RXS_FERR) ? 1u : 0u;
        a429ip_rx_clear_errors(q->dev, q->ch, st);
    }
    while (moved < n) {
        uint32_t w;
        if (!a429ip_rx_read(q->dev, q->ch, &w)) {
            break;
        }
        (void)ringbuf_push(&q->q, &w);        /* if full, ringbuf counts it as dropped */
        moved++;
    }
    q->words += moved;
    return moved;
}

uint32_t a429ip_rxq_service(a429ip_rxq_t *const *queues, uint32_t n)
{
    uint32_t moved = 0u;

    for (uint32_t i = 0; i < n; i++) {
        moved += service_one(queues[i]);
    }
    return moved;
}

bool a429ip_rxq_pop(a429ip_rxq_t *q, uint32_t *word)
{
    return ringbuf_pop(&q->q, word);
}

uint32_t a429ip_rxq_count(const a429ip_rxq_t *q)
{
    return ringbuf_count(&q->q);
}

uint32_t a429ip_rxq_dropped(const a429ip_rxq_t *q)
{
    return q->q.dropped;
}

void a429ip_rxq_clear(a429ip_rxq_t *q)
{
    ringbuf_clear(&q->q);
    q->q.dropped = 0u;
    q->words = 0u;
    q->err_overflow = 0u;
    q->err_parity = 0u;
    q->err_frame = 0u;
}
