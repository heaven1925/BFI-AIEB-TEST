/**
 * @file test_a429ip.c
 * @brief Unit tests of the ARINC 429 IP core driver (src/drivers/a429ip) against the register
 *        model of the core.
 */
#include "aieb_test_runner.h"
#include "aieb_a429_word.h"
#include "a429ip/a429ip.h"
#include "fake_a429ip.h"
#include "unit_suites.h"

static a429ip_t s_ip;

static void setup(void)
{
    fake_a429ip_reset();
    a429ip_init(&s_ip, fake_a429ip_base());
}

/* Byte offset of a transmitter / receiver register */
#define TXR(ch, r) (A429IP_TX_BASE + (ch) * A429IP_TX_STRIDE + (r))
#define RXR(ch, r) (A429IP_RX_BASE + (ch) * A429IP_RX_STRIDE + (r))

static bool logged_write(uint32_t from, uint32_t off, uint32_t value)
{
    for (uint32_t i = from; i < fake_a429ip_log_count(); i++) {
        const fake_a429ip_access_t *a = fake_a429ip_log(i);
        if (a != NULL && a->write && a->offset == off && a->value == value) {
            return true;
        }
    }
    return false;
}

/** @test AIEB-TC-0050
 *  @verifies AIEB-LLR-0040 AIEB-SW-REQ-0070 */
static void tc_0050_identification(void)
{
    setup();
    CU_ASSERT_TRUE(a429ip_probe(&s_ip));
    CU_ASSERT_EQUAL(a429ip_id(&s_ip), A429IP_ID_VALUE);
    CU_ASSERT_EQUAL(a429ip_num_tx(&s_ip), 2u);
    CU_ASSERT_EQUAL(a429ip_num_rx(&s_ip), 2u);
    CU_ASSERT_EQUAL(a429ip_tx_fifo_depth(&s_ip), 32u);
    CU_ASSERT_EQUAL(a429ip_rx_fifo_depth(&s_ip), 64u);
    a429ip_scratch_write(&s_ip, 0xA5A55A5Au);
    CU_ASSERT_EQUAL(a429ip_scratch_read(&s_ip), 0xA5A55A5Au);
    fake_a429ip_set_id(0x12345678u);
    CU_ASSERT_FALSE(a429ip_probe(&s_ip));
}

/** @test AIEB-TC-0051
 *  @verifies AIEB-LLR-0041 AIEB-SW-REQ-0071 */
static void tc_0051_reset_state(void)
{
    setup();
    a429ip_reset(&s_ip);
    CU_ASSERT_TRUE(logged_write(0u, A429IP_REG_IRQEN, 0u));
    CU_ASSERT_TRUE(logged_write(0u, A429IP_REG_CTRL, 0u));
    for (uint32_t ch = 0u; ch < 2u; ch++) {
        CU_ASSERT_TRUE(logged_write(0u, TXR(ch, A429IP_TX_CTRL), A429IP_TX_CTRL_CLR));
        CU_ASSERT_TRUE(logged_write(0u, TXR(ch, A429IP_TX_GAP), 4u));
        CU_ASSERT_TRUE(logged_write(0u, RXR(ch, A429IP_RX_LBL0), 0xFFFFFFFFu));
        CU_ASSERT_TRUE(logged_write(0u, RXR(ch, A429IP_RX_LBL7), 0xFFFFFFFFu));
        CU_ASSERT_TRUE(logged_write(0u, RXR(ch, A429IP_RX_CTRL), 0u));
    }
    CU_ASSERT_FALSE(logged_write(0u, TXR(2u, A429IP_TX_CTRL), A429IP_TX_CTRL_CLR));   /* only 2 channels */
    CU_ASSERT_FALSE(a429ip_loopback(&s_ip));
}

/** @test AIEB-TC-0052
 *  @verifies AIEB-LLR-0042 */
static void tc_0052_tx_enable_write_disable(void)
{
    const a429ip_tx_config_t hs = { true, true, 8u };
    const a429ip_tx_config_t ls = { false, false, 1u };
    uint32_t w = 0u;

    setup();
    a429ip_tx_enable(&s_ip, 1u, &hs);
    CU_ASSERT_TRUE(logged_write(0u, TXR(1u, A429IP_TX_GAP), 8u));
    CU_ASSERT_TRUE(logged_write(0u, TXR(1u, A429IP_TX_CTRL),
                                A429IP_TX_CTRL_EN | A429IP_TX_CTRL_HS | A429IP_TX_CTRL_PAR | A429IP_TX_CTRL_CLR));
    CU_ASSERT_TRUE(logged_write(0u, TXR(1u, A429IP_TX_STAT), A429IP_TXS_OVF));
    CU_ASSERT_TRUE(a429ip_tx_write(&s_ip, 1u, 0x00000001u));
    CU_ASSERT_EQUAL(fake_a429ip_tx_line(1u, 8u), 1u);
    CU_ASSERT_TRUE(fake_a429ip_line_pop(1u, &w));
    CU_ASSERT_EQUAL(w, 0x00000001u);                          /* already odd: bit 32 stays 0 */
    CU_ASSERT_TRUE(a429ip_tx_idle(&s_ip, 1u));
    fake_a429ip_clear_log();
    a429ip_tx_enable(&s_ip, 0u, &ls);
    CU_ASSERT_TRUE(logged_write(0u, TXR(0u, A429IP_TX_GAP), 4u));   /* gap clamped to 4 */
    CU_ASSERT_TRUE(logged_write(0u, TXR(0u, A429IP_TX_CTRL), A429IP_TX_CTRL_EN | A429IP_TX_CTRL_CLR));
    a429ip_tx_disable(&s_ip, 0u);
    CU_ASSERT_TRUE(logged_write(0u, TXR(0u, A429IP_TX_CTRL), A429IP_TX_CTRL_CLR));
    CU_ASSERT_EQUAL(a429ip_tx_status(&s_ip, 0u) & A429IP_TXS_EMPTY, A429IP_TXS_EMPTY);
}

/** @test AIEB-TC-0053
 *  @verifies AIEB-LLR-0043 */
static void tc_0053_tx_full_not_written(void)
{
    const a429ip_tx_config_t hs = { true, false, 0u };
    uint32_t n = 0u;

    setup();
    a429ip_tx_enable(&s_ip, 0u, &hs);
    while (a429ip_tx_write(&s_ip, 0u, n)) {
        n++;
        if (n > 100u) {
            break;
        }
    }
    CU_ASSERT_EQUAL(n, 32u);
    CU_ASSERT_EQUAL(a429ip_tx_status(&s_ip, 0u) & A429IP_TXS_FULL, A429IP_TXS_FULL);
    CU_ASSERT_EQUAL(a429ip_tx_status(&s_ip, 0u) & A429IP_TXS_OVF, 0u);   /* never wrote while full */
    CU_ASSERT_FALSE(a429ip_tx_idle(&s_ip, 0u));
}

/** @test AIEB-TC-0054
 *  @verifies AIEB-LLR-0044 */
static void tc_0054_rx_enable_read_errors(void)
{
    const a429ip_rx_config_t cfg = { true, true };
    uint32_t w = 0u;
    uint32_t st;

    setup();
    CU_ASSERT_FALSE(a429ip_rx_read(&s_ip, 0u, &w));
    a429ip_rx_enable(&s_ip, 0u, &cfg);
    CU_ASSERT_TRUE(logged_write(0u, RXR(0u, A429IP_RX_CTRL),
                                A429IP_RX_CTRL_EN | A429IP_RX_CTRL_HS | A429IP_RX_CTRL_PAR | A429IP_RX_CTRL_CLR));
    CU_ASSERT_TRUE(logged_write(0u, RXR(0u, A429IP_RX_STAT), A429IP_RXS_ERRORS));
    fake_a429ip_rx_line(0u, a429_make(0201u, 0u, 7u, 3u));
    fake_a429ip_rx_line(0u, a429_make(0201u, 0u, 7u, 3u) ^ 0x80000000u);   /* parity error */
    fake_a429ip_rx_frame_error(0u);
    st = a429ip_rx_status(&s_ip, 0u);
    CU_ASSERT_EQUAL(A429IP_STAT_COUNT(st), 1u);
    CU_ASSERT_EQUAL(st & A429IP_RXS_ERRORS, A429IP_RXS_PERR | A429IP_RXS_FERR);
    CU_ASSERT_TRUE(a429ip_rx_read(&s_ip, 0u, &w));
    CU_ASSERT_EQUAL(a429_label(w), 0201u);
    a429ip_rx_clear_errors(&s_ip, 0u, A429IP_RXS_PERR);
    CU_ASSERT_EQUAL(a429ip_rx_status(&s_ip, 0u) & A429IP_RXS_ERRORS, A429IP_RXS_FERR);
    a429ip_rx_disable(&s_ip, 0u);
    CU_ASSERT_EQUAL(a429ip_rx_status(&s_ip, 0u) & A429IP_RXS_ERRORS, 0u);
}

/** @test AIEB-TC-0055
 *  @verifies AIEB-LLR-0045 AIEB-SW-REQ-0040 */
static void tc_0055_label_filter(void)
{
    const a429ip_rx_config_t cfg = { true, false };
    uint32_t allow[8];
    uint32_t w = 0u;

    setup();
    a429ip_label_filter_clear(allow);
    a429ip_label_filter_add(allow, 0310u);
    CU_ASSERT_EQUAL(allow[0x13u >> 5], 1u << (0x13u & 31u));    /* wire-order byte 0x13 */
    a429ip_rx_enable(&s_ip, 1u, &cfg);
    a429ip_rx_set_label_filter(&s_ip, 1u, allow, true);
    fake_a429ip_rx_line(1u, a429_make(0310u, 0u, 1u, 0u));
    fake_a429ip_rx_line(1u, a429_make(0311u, 0u, 2u, 0u));
    CU_ASSERT_EQUAL(fake_a429ip_rx_count(1u), 1u);
    CU_ASSERT_TRUE(a429ip_rx_read(&s_ip, 1u, &w));
    CU_ASSERT_EQUAL(a429_label(w), 0310u);
    /* enable keeps the filter setting */
    a429ip_rx_enable(&s_ip, 1u, &cfg);
    fake_a429ip_rx_line(1u, a429_make(0311u, 0u, 2u, 0u));
    CU_ASSERT_EQUAL(fake_a429ip_rx_count(1u), 0u);
}

/** @test AIEB-TC-0056
 *  @verifies AIEB-LLR-0046 */
static void tc_0056_loopback_and_irq(void)
{
    const a429ip_tx_config_t tcfg = { true, false, 0u };
    const a429ip_rx_config_t rcfg = { true, false };
    uint32_t w = 0u;

    setup();
    a429ip_set_loopback(&s_ip, true);
    CU_ASSERT_TRUE(a429ip_loopback(&s_ip));
    a429ip_tx_enable(&s_ip, 0u, &tcfg);
    a429ip_rx_enable(&s_ip, 0u, &rcfg);
    a429ip_irq_enable(&s_ip, A429IP_IRQ_RX_DATA(0));
    CU_ASSERT_FALSE(fake_a429ip_irq_line());
    CU_ASSERT_TRUE(a429ip_tx_write(&s_ip, 0u, 0xDEADBEEFu));
    (void)fake_a429ip_tx_line(0u, 1u);
    CU_ASSERT_TRUE(fake_a429ip_irq_line());
    CU_ASSERT_EQUAL(a429ip_irq_status(&s_ip) & A429IP_IRQ_RX_DATA(0), A429IP_IRQ_RX_DATA(0));
    CU_ASSERT_TRUE(a429ip_rx_read(&s_ip, 0u, &w));
    CU_ASSERT_EQUAL(w, 0xDEADBEEFu);
    CU_ASSERT_FALSE(fake_a429ip_irq_line());
    CU_ASSERT_FALSE(fake_a429ip_line_pop(0u, &w));            /* line stays at NULL */
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0050 IP core identification and configuration", tc_0050_identification },
    { "AIEB-TC-0051 IP core reset state", tc_0051_reset_state },
    { "AIEB-TC-0052 IP core TX enable/write/disable", tc_0052_tx_enable_write_disable },
    { "AIEB-TC-0053 IP core TX FIFO full not written", tc_0053_tx_full_not_written },
    { "AIEB-TC-0054 IP core RX enable/read/sticky errors", tc_0054_rx_enable_read_errors },
    { "AIEB-TC-0055 IP core label filter", tc_0055_label_filter },
    { "AIEB-TC-0056 IP core internal loopback and interrupt", tc_0056_loopback_and_irq },
};

void unit_register_a429ip(void)
{
    (void)aieb_add_suite("a429ip", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
