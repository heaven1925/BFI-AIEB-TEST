/**
 * @file test_rxq.c
 * @brief Unit tests of the receive queues: hi3593_rxq and a429ip_rxq.
 */
#include "aieb_test_runner.h"
#include "aieb_a429_word.h"
#include "a429ip/a429ip_rxq.h"
#include "fake_a429ip.h"
#include "fake_hi3593.h"
#include "hi3593/hi3593_rxq.h"
#include "unit_suites.h"

/** @test AIEB-TC-0070
 *  @verifies AIEB-LLR-0050 AIEB-SW-REQ-0058 */
static void tc_0070_hi3593_rxq_service_bounded(void)
{
    fake_hi3593_t f;
    hi3593_t dev;
    hi3593_rxq_t q;
    uint32_t mem[64];
    uint32_t w = 0u;

    fake_hi3593_init(&f, 1u);
    dev.spi = f.dev;
    CU_ASSERT_TRUE(hi3593_rxq_init(&q, &dev, HI3593_RX1, mem, 64u));
    CU_ASSERT_FALSE(hi3593_rxq_init(&q, &dev, HI3593_RX1, mem, 48u));   /* not a power of two */
    CU_ASSERT_TRUE(hi3593_rxq_init(&q, &dev, HI3593_RX1, mem, 64u));
    for (uint32_t i = 0u; i < 32u; i++) {
        fake_hi3593_rx_line(&f, 0u, i);
    }
    CU_ASSERT_EQUAL(hi3593_rxq_service(&q), 32u);             /* whole device FIFO, no more */
    CU_ASSERT_EQUAL(hi3593_rxq_count(&q), 32u);
    CU_ASSERT_EQUAL(q.services, 1u);
    CU_ASSERT_EQUAL(q.words, 32u);
    CU_ASSERT_TRUE(hi3593_rxq_pop(&q, &w));
    CU_ASSERT_EQUAL(w, 0u);
    f.absent = true;                                           /* MISO stuck high: status never empty */
    f.fail_transfers = 0u;
    CU_ASSERT_TRUE(hi3593_rxq_service(&q) <= 32u);
    f.absent = false;
    f.fail_transfers = 1u;
    CU_ASSERT_EQUAL(hi3593_rxq_service(&q), 0u);
    CU_ASSERT_EQUAL(q.spi_errors, 1u);
    hi3593_rxq_clear(&q);
    CU_ASSERT_EQUAL(hi3593_rxq_count(&q), 0u);
    CU_ASSERT_EQUAL(q.spi_errors, 0u);
    CU_ASSERT_EQUAL(hi3593_rxq_dropped(&q), 0u);
}

/** @test AIEB-TC-0071
 *  @verifies AIEB-LLR-0050 AIEB-SW-REQ-0029 */
static void tc_0071_hi3593_rxq_overflow(void)
{
    fake_hi3593_t f;
    hi3593_t dev;
    hi3593_rxq_t q;
    uint32_t mem[16];

    fake_hi3593_init(&f, 1u);
    dev.spi = f.dev;
    CU_ASSERT_TRUE(hi3593_rxq_init(&q, &dev, HI3593_RX2, mem, 16u));
    for (uint32_t i = 0u; i < 20u; i++) {
        fake_hi3593_rx_line(&f, 1u, i);
    }
    CU_ASSERT_EQUAL(hi3593_rxq_service(&q), 20u);
    CU_ASSERT_EQUAL(hi3593_rxq_count(&q), 16u);
    CU_ASSERT_EQUAL(hi3593_rxq_dropped(&q), 4u);
}

/** @test AIEB-TC-0072
 *  @verifies AIEB-LLR-0051 AIEB-SW-REQ-0076 AIEB-SW-REQ-0077 */
static void tc_0072_a429ip_rxq_service(void)
{
    a429ip_t ip;
    a429ip_rxq_t q0;
    a429ip_rxq_t q1;
    uint32_t m0[8];
    uint32_t m1[8];
    a429ip_rxq_t *const list[2] = { &q0, &q1 };
    const a429ip_rx_config_t cfg = { true, true };
    uint32_t w = 0u;

    fake_a429ip_reset();
    a429ip_init(&ip, fake_a429ip_base());
    CU_ASSERT_TRUE(a429ip_rxq_init(&q0, &ip, 0u, m0, 8u));
    CU_ASSERT_TRUE(a429ip_rxq_init(&q1, &ip, 1u, m1, 8u));
    a429ip_rx_enable(&ip, 0u, &cfg);
    a429ip_rx_enable(&ip, 1u, &cfg);
    for (uint32_t i = 0u; i < 10u; i++) {
        fake_a429ip_rx_line(0u, a429_make(0201u, 0u, i, 0u));
    }
    fake_a429ip_rx_line(1u, a429_make(0202u, 0u, 1u, 0u) ^ 0x80000000u);  /* parity error */
    fake_a429ip_rx_frame_error(1u);
    CU_ASSERT_EQUAL(a429ip_rxq_service(list, 2u), 10u);
    CU_ASSERT_EQUAL(a429ip_rxq_count(&q0), 8u);
    CU_ASSERT_EQUAL(a429ip_rxq_dropped(&q0), 2u);
    CU_ASSERT_EQUAL(q0.words, 10u);
    CU_ASSERT_EQUAL(q1.err_parity, 1u);
    CU_ASSERT_EQUAL(q1.err_frame, 1u);
    CU_ASSERT_EQUAL(q1.err_overflow, 0u);
    CU_ASSERT_EQUAL(a429ip_rx_status(&ip, 1u) & A429IP_RXS_ERRORS, 0u);   /* cleared by the service */
    CU_ASSERT_TRUE(a429ip_rxq_pop(&q0, &w));
    CU_ASSERT_EQUAL(a429_data(w), 0u);
    a429ip_rxq_clear(&q0);
    CU_ASSERT_EQUAL(a429ip_rxq_count(&q0), 0u);
    CU_ASSERT_EQUAL(a429ip_rxq_dropped(&q0), 0u);
}

/** @test AIEB-TC-0073
 *  @verifies AIEB-LLR-0051 */
static void tc_0073_a429ip_rxq_hw_overflow(void)
{
    a429ip_t ip;
    a429ip_rxq_t q;
    uint32_t m[128];
    a429ip_rxq_t *const list[1] = { &q };
    const a429ip_rx_config_t cfg = { false, false };

    fake_a429ip_reset();
    a429ip_init(&ip, fake_a429ip_base());
    CU_ASSERT_TRUE(a429ip_rxq_init(&q, &ip, 0u, m, 128u));
    a429ip_rx_enable(&ip, 0u, &cfg);
    for (uint32_t i = 0u; i < 70u; i++) {                      /* hardware FIFO holds 64 */
        fake_a429ip_rx_line(0u, i);
    }
    CU_ASSERT_EQUAL(a429ip_rxq_service(list, 1u), 64u);
    CU_ASSERT_EQUAL(q.err_overflow, 1u);
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0070 HI-3593 receive queue service is bounded", tc_0070_hi3593_rxq_service_bounded },
    { "AIEB-TC-0071 HI-3593 receive queue overflow counted", tc_0071_hi3593_rxq_overflow },
    { "AIEB-TC-0072 IP core receive queue service and error counters", tc_0072_a429ip_rxq_service },
    { "AIEB-TC-0073 IP core receive queue hardware overflow", tc_0073_a429ip_rxq_hw_overflow },
};

void unit_register_rxq(void)
{
    (void)aieb_add_suite("rxq", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
