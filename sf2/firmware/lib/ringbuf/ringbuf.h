/*
 * Ring buffer: single producer / single consumer (SPSC), lock-free.
 *
 * Typical use: an interrupt (ISR) produces and the main loop consumes (or the other way round:
 * the main loop writes TX data and the TX interrupt drains it). One side only writes head, the
 * other side only writes tail, so it is safe on a single core without disabling interrupts.
 * With two producers (for example two different interrupts writing the same buffer) the
 * caller must provide a lock.
 *
 * The element size is arbitrary (byte, ARINC word, struct). The capacity must be a power of 2.
 * Memory is supplied by the caller (static array); no heap is used.
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint32_t elem_size;
    uint32_t mask;              /* capacity - 1 */
    volatile uint32_t head;     /* written by the producer (total elements written) */
    volatile uint32_t tail;     /* written by the consumer (total elements read) */
    volatile uint32_t dropped;  /* elements pushed and discarded while full */
} ringbuf_t;

/* storage: capacity * elem_size bytes. Returns false if capacity is not a power of 2. */
bool ringbuf_init(ringbuf_t *rb, void *storage, uint32_t elem_size, uint32_t capacity);

/* Producer side. Returns false when full (dropped is incremented). */
bool ringbuf_push(ringbuf_t *rb, const void *elem);

/* Consumer side. Returns false when empty. */
bool ringbuf_pop(ringbuf_t *rb, void *elem);
bool ringbuf_peek(const ringbuf_t *rb, void *elem);

uint32_t ringbuf_count(const ringbuf_t *rb);
uint32_t ringbuf_free(const ringbuf_t *rb);
uint32_t ringbuf_capacity(const ringbuf_t *rb);
static inline bool ringbuf_empty(const ringbuf_t *rb) { return rb->head == rb->tail; }

/* Bulk operations for byte buffers (UART). Return the number of bytes transferred. */
uint32_t ringbuf_write_bytes(ringbuf_t *rb, const uint8_t *src, uint32_t len);
uint32_t ringbuf_read_bytes(ringbuf_t *rb, uint8_t *dst, uint32_t len);

/* Must be called from the consumer side (or while both sides are idle). */
void ringbuf_clear(ringbuf_t *rb);

#endif /* RINGBUF_H */
