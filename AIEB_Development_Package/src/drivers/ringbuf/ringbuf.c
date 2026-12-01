#include "ringbuf/ringbuf.h"
#include <stdatomic.h>

/* Prevent compiler reordering: data must be written/read before the index is updated.
 * On a single-core Cortex-M (ISR <-> main loop) a compiler barrier is sufficient. */
#define RB_BARRIER() atomic_signal_fence(memory_order_seq_cst)

static void copy(uint8_t *dst, const uint8_t *src, uint32_t n)
{
    while (n-- != 0u) {
        *dst++ = *src++;
    }
}

/* @requirement AIEB-LLR-0020 */
bool ringbuf_init(ringbuf_t *rb, void *storage, uint32_t elem_size, uint32_t capacity)
{
    if (rb == NULL || storage == NULL || elem_size == 0u || capacity == 0u ||
        (capacity & (capacity - 1u)) != 0u) {
        return false;
    }
    rb->buf = (uint8_t *)storage;
    rb->elem_size = elem_size;
    rb->mask = capacity - 1u;
    rb->head = 0u;
    rb->tail = 0u;
    rb->dropped = 0u;
    return true;
}

uint32_t ringbuf_capacity(const ringbuf_t *rb)
{
    return rb->mask + 1u;
}

uint32_t ringbuf_count(const ringbuf_t *rb)
{
    return rb->head - rb->tail;
}

uint32_t ringbuf_free(const ringbuf_t *rb)
{
    return ringbuf_capacity(rb) - ringbuf_count(rb);
}

/* @requirement AIEB-LLR-0021 @requirement AIEB-LLR-0022 */
bool ringbuf_push(ringbuf_t *rb, const void *elem)
{
    uint32_t head = rb->head;

    if (head - rb->tail > rb->mask) {
        rb->dropped++;
        return false;
    }
    copy(&rb->buf[(head & rb->mask) * rb->elem_size], (const uint8_t *)elem, rb->elem_size);
    RB_BARRIER();
    rb->head = head + 1u;
    return true;
}

bool ringbuf_peek(const ringbuf_t *rb, void *elem)
{
    uint32_t tail = rb->tail;

    if (tail == rb->head) {
        return false;
    }
    RB_BARRIER();
    copy((uint8_t *)elem, &rb->buf[(tail & rb->mask) * rb->elem_size], rb->elem_size);
    return true;
}

/* @requirement AIEB-LLR-0021 */
bool ringbuf_pop(ringbuf_t *rb, void *elem)
{
    if (!ringbuf_peek(rb, elem)) {
        return false;
    }
    RB_BARRIER();
    rb->tail = rb->tail + 1u;
    return true;
}

/* @requirement AIEB-LLR-0023 */
uint32_t ringbuf_write_bytes(ringbuf_t *rb, const uint8_t *src, uint32_t len)
{
    if (rb->elem_size != 1u) {
        return 0u;
    }
    uint32_t head = rb->head;
    uint32_t space = ringbuf_capacity(rb) - (head - rb->tail);
    uint32_t n = (len < space) ? len : space;

    for (uint32_t i = 0; i < n; i++) {
        rb->buf[(head + i) & rb->mask] = src[i];
    }
    RB_BARRIER();
    rb->head = head + n;
    return n;
}

/* @requirement AIEB-LLR-0023 */
uint32_t ringbuf_read_bytes(ringbuf_t *rb, uint8_t *dst, uint32_t len)
{
    if (rb->elem_size != 1u) {
        return 0u;
    }
    uint32_t tail = rb->tail;
    uint32_t avail = rb->head - tail;
    uint32_t n = (len < avail) ? len : avail;

    RB_BARRIER();
    for (uint32_t i = 0; i < n; i++) {
        dst[i] = rb->buf[(tail + i) & rb->mask];
    }
    RB_BARRIER();
    rb->tail = tail + n;
    return n;
}

void ringbuf_clear(ringbuf_t *rb)
{
    rb->tail = rb->head;
}
