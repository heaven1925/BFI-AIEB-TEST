/**
 * @file test_ringbuf.c
 * @brief Unit tests of the SPSC ring buffer (src/drivers/ringbuf).
 */
#include "aieb_test_runner.h"
#include "ringbuf/ringbuf.h"
#include "unit_suites.h"

/** @test AIEB-TC-0020
 *  @verifies AIEB-LLR-0020 */
static void tc_0020_init_validation(void)
{
    ringbuf_t rb;
    uint32_t mem[8];

    CU_ASSERT_FALSE(ringbuf_init(NULL, mem, 4u, 8u));
    CU_ASSERT_FALSE(ringbuf_init(&rb, NULL, 4u, 8u));
    CU_ASSERT_FALSE(ringbuf_init(&rb, mem, 0u, 8u));
    CU_ASSERT_FALSE(ringbuf_init(&rb, mem, 4u, 0u));
    CU_ASSERT_FALSE(ringbuf_init(&rb, mem, 4u, 6u));          /* not a power of two */
    CU_ASSERT_TRUE(ringbuf_init(&rb, mem, 4u, 8u));
    CU_ASSERT_EQUAL(ringbuf_capacity(&rb), 8u);
    CU_ASSERT_EQUAL(ringbuf_count(&rb), 0u);
    CU_ASSERT_EQUAL(ringbuf_free(&rb), 8u);
    CU_ASSERT_TRUE(ringbuf_empty(&rb));
}

/** @test AIEB-TC-0021
 *  @verifies AIEB-LLR-0021 AIEB-SW-REQ-0140 */
static void tc_0021_fifo_order_and_wrap(void)
{
    ringbuf_t rb;
    uint32_t mem[4];
    uint32_t v = 0u;
    uint32_t next_out = 0u;

    CU_ASSERT_TRUE(ringbuf_init(&rb, mem, sizeof(uint32_t), 4u));
    for (uint32_t i = 0u; i < 100u; i++) {                   /* indices wrap many times */
        CU_ASSERT_TRUE(ringbuf_push(&rb, &i));
        if ((i % 3u) != 0u) {
            continue;
        }
        while (ringbuf_pop(&rb, &v)) {
            CU_ASSERT_EQUAL(v, next_out);
            next_out++;
        }
    }
    while (ringbuf_pop(&rb, &v)) {
        CU_ASSERT_EQUAL(v, next_out);
        next_out++;
    }
    CU_ASSERT_EQUAL(next_out, 100u);
    CU_ASSERT_FALSE(ringbuf_peek(&rb, &v));
}

/** @test AIEB-TC-0022
 *  @verifies AIEB-LLR-0022 */
static void tc_0022_overflow_counts_drop(void)
{
    ringbuf_t rb;
    uint32_t mem[4];
    uint32_t v = 0u;

    CU_ASSERT_TRUE(ringbuf_init(&rb, mem, sizeof(uint32_t), 4u));
    for (uint32_t i = 0u; i < 6u; i++) {
        (void)ringbuf_push(&rb, &i);
    }
    CU_ASSERT_EQUAL(ringbuf_count(&rb), 4u);
    CU_ASSERT_EQUAL(rb.dropped, 2u);
    CU_ASSERT_EQUAL(ringbuf_free(&rb), 0u);
    CU_ASSERT_TRUE(ringbuf_peek(&rb, &v));
    CU_ASSERT_EQUAL(v, 0u);                                  /* oldest kept, newest dropped */
    ringbuf_clear(&rb);
    CU_ASSERT_TRUE(ringbuf_empty(&rb));
}

/** @test AIEB-TC-0023
 *  @verifies AIEB-LLR-0023 */
static void tc_0023_byte_bulk(void)
{
    ringbuf_t rb;
    uint8_t mem[8];
    uint8_t out[16];
    const uint8_t in[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    ringbuf_t wide;
    uint32_t wmem[2];

    CU_ASSERT_TRUE(ringbuf_init(&rb, mem, 1u, 8u));
    CU_ASSERT_EQUAL(ringbuf_write_bytes(&rb, in, 10u), 8u);   /* limited by the free space */
    CU_ASSERT_EQUAL(ringbuf_read_bytes(&rb, out, 3u), 3u);
    CU_ASSERT_EQUAL(out[0], 1u);
    CU_ASSERT_EQUAL(out[2], 3u);
    CU_ASSERT_EQUAL(ringbuf_write_bytes(&rb, &in[8], 2u), 2u);  /* wraps */
    CU_ASSERT_EQUAL(ringbuf_read_bytes(&rb, out, 16u), 7u);
    CU_ASSERT_EQUAL(out[0], 4u);
    CU_ASSERT_EQUAL(out[6], 10u);
    CU_ASSERT_TRUE(ringbuf_init(&wide, wmem, 4u, 2u));       /* bulk ops need 1-byte elements */
    CU_ASSERT_EQUAL(ringbuf_write_bytes(&wide, in, 1u), 0u);
    CU_ASSERT_EQUAL(ringbuf_read_bytes(&wide, out, 1u), 0u);
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0020 ring buffer init validation", tc_0020_init_validation },
    { "AIEB-TC-0021 ring buffer FIFO order across wrap", tc_0021_fifo_order_and_wrap },
    { "AIEB-TC-0022 ring buffer overflow drops newest and counts", tc_0022_overflow_counts_drop },
    { "AIEB-TC-0023 ring buffer byte bulk transfer", tc_0023_byte_bulk },
};

void unit_register_ringbuf(void)
{
    (void)aieb_add_suite("ringbuf", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
