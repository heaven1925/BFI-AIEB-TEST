/**
 * @file test_hal_spi.c
 * @brief Integration tests of the ARINC 429 SPI backend (HAL + hi3593 driver + HI-3593 model).
 */
#include "aieb_test_runner.h"
#include "hal_fixture.h"
#include "hi3593/hi3593_regs.h"
#include "integration_suites.h"

static const aieb_a429_tx_config_t TX_HS = { AIEB_A429_SPEED_HIGH, false, 0u };
static const aieb_a429_rx_config_t RX_HS = { AIEB_A429_SPEED_HIGH, false };

/** @test AIEB-TC-0120
 *  @verifies AIEB-SW-REQ-0050 AIEB-SW-REQ-0051 */
static void tc_0120_init_configures_devices(void)
{
    const mock_pin_event_t *e0;
    const mock_pin_event_t *e1;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    e0 = mock_pin_event(0u);
    e1 = mock_pin_event(1u);
    CU_ASSERT_PTR_NOT_NULL_FATAL(e1);
    CU_ASSERT_EQUAL(e0->id, FX_MR_PIN);
    CU_ASSERT_TRUE(e0->level);
    CU_ASSERT_FALSE(e1->level);
    CU_ASSERT_TRUE(e1->t_us - e0->t_us >= 2000u);
    for (uint32_t d = 0u; d < 3u; d++) {
        fake_hi3593_t *f = &g_fx.spi[d];
        CU_ASSERT_EQUAL(f->log[0].op, HI3593_OP_SOFT_RESET);
        CU_ASSERT_EQUAL(f->aclkdiv, 0x04u);
        CU_ASSERT_EQUAL(f->tcr, HI3593_TCR_TMODE);
        CU_ASSERT_EQUAL(f->rxcr[0], 0u);
        CU_ASSERT_EQUAL(f->rxcr[1], 0u);
        CU_ASSERT_EQUAL(f->flagint, 0u);
    }
    fx_teardown();
}

/** @test AIEB-TC-0121
 *  @verifies AIEB-SW-REQ-0052 AIEB-SW-REQ-0017 */
static void tc_0121_absent_and_faulty_devices(void)
{
    aieb_a429_device_info_t info;

    fx_setup(false);
    g_fx.spi[0].absent = true;
    g_fx.spi[1].stuck_read[HI3593_OP_R_TCR] = 0x00;
    g_fx.port.a429_spi_dev[2] = NULL;
    g_fx.port.a429_spi_master_reset = NULL;
    CU_ASSERT_EQUAL_FATAL(aieb_hal_init(&g_fx.port), AIEB_OK);
    CU_ASSERT_EQUAL(mock_pin_writes(), 0u);                   /* no MR pin: no pulse */
    for (uint32_t d = 0u; d < 3u; d++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info((aieb_a429_device_t)d, &info), AIEB_OK);
        CU_ASSERT_FALSE(info.present);
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &TX_HS), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_2, &RX_HS), AIEB_ERR_DEVICE);
    fx_teardown();
}

/** @test AIEB-TC-0122
 *  @verifies AIEB-SW-REQ-0053 AIEB-SW-REQ-0055 AIEB-SW-REQ-0057 */
static void tc_0122_tx_open_register_value(void)
{
    const aieb_a429_tx_config_t ls = { AIEB_A429_SPEED_LOW, true, 4u };

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &TX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[0].tcr, HI3593_TCR_TMODE);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI2, &ls), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[1].tcr, HI3593_TCR_TMODE | HI3593_TCR_RATE | HI3593_TCR_TPARITY);
    g_fx.spi[2].stuck_read[HI3593_OP_R_TCR] = 0x00;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI3, &TX_HS), AIEB_ERR_DEVICE);
    g_fx.spi[2].stuck_read[HI3593_OP_R_TCR] = -1;
    g_fx.spi[2].fail_transfers = 1u;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI3, &TX_HS), AIEB_ERR_BUS);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI3, &TX_HS), AIEB_OK);   /* recovers */
    fx_teardown();
}

/** @test AIEB-TC-0123
 *  @verifies AIEB-SW-REQ-0045 */
static void tc_0123_gap_not_configurable(void)
{
    aieb_a429_tx_config_t c = TX_HS;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    c.gap_bits = 8u;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &c), AIEB_ERR_UNSUPPORTED);
    c.gap_bits = 4u;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &c), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0124
 *  @verifies AIEB-IF-REQ-0003 AIEB-SW-REQ-0019 AIEB-SW-REQ-0021 AIEB-SW-REQ-0031 AIEB-SW-REQ-0056 */
static void tc_0124_transmit_word_unchanged(void)
{
    aieb_a429_tx_status_t st;
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_SPI1, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.open);
    CU_ASSERT_TRUE(st.idle);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &TX_HS), AIEB_OK);
    fake_hi3593_clear_log(&g_fx.spi[0]);
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI1, 0x6000C813u), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[0].log[0].op, HI3593_OP_R_TSR);     /* status checked first */
    CU_ASSERT_EQUAL(g_fx.spi[0].log[1].op, HI3593_OP_W_TX_FIFO);
    CU_ASSERT_TRUE(fake_hi3593_line_pop(&g_fx.spi[0], &w));
    CU_ASSERT_EQUAL(w, 0x6000C813u);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_SPI1, &st), AIEB_OK);
    CU_ASSERT_TRUE(st.open);
    CU_ASSERT_TRUE(st.idle);
    CU_ASSERT_EQUAL(st.sent, 1u);
    CU_ASSERT_EQUAL(st.fifo_full, 0u);
    CU_ASSERT_EQUAL(st.bus_errors, 0u);
    fx_teardown();
}

/** @test AIEB-TC-0125
 *  @verifies AIEB-SW-REQ-0020 AIEB-SW-REQ-0022 AIEB-SW-REQ-0056 */
static void tc_0125_transmit_fifo_full(void)
{
    aieb_a429_tx_status_t st;
    uint32_t loads;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI3, &TX_HS), AIEB_OK);
    g_fx.spi[2].tx_hold = true;                               /* line busy: FIFO fills */
    for (uint32_t i = 0u; i < 32u; i++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI3, i), AIEB_OK);
    }
    fake_hi3593_clear_log(&g_fx.spi[2]);
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI3, 99u), AIEB_ERR_FULL);
    loads = fx_spi_ops(2u, HI3593_OP_W_TX_FIFO);
    CU_ASSERT_EQUAL(loads, 0u);                               /* nothing written while full */
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_SPI3, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.idle);
    CU_ASSERT_EQUAL(st.sent, 32u);
    CU_ASSERT_EQUAL(st.fifo_full, 1u);
    fake_hi3593_tx_flush(&g_fx.spi[2]);
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI3, 100u), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0126
 *  @verifies AIEB-SW-REQ-0057 */
static void tc_0126_transmit_bus_errors(void)
{
    aieb_a429_tx_status_t st;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &TX_HS), AIEB_OK);
    g_fx.spi[0].fail_transfers = 1u;                          /* TSR read fails */
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI1, 1u), AIEB_ERR_BUS);
    g_fx.spi[0].fail_at = g_fx.spi[0].transfers + 3u;         /* TSR ok, FIFO load fails */
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI1, 2u), AIEB_ERR_BUS);
    g_fx.spi[0].fail_transfers = 1u;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_SPI1, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.idle);                                 /* status not readable */
    CU_ASSERT_EQUAL(st.bus_errors, 2u);
    CU_ASSERT_EQUAL(st.sent, 0u);
    fx_teardown();
}

/** @test AIEB-TC-0127
 *  @verifies AIEB-SW-REQ-0023 AIEB-SW-REQ-0054 AIEB-SW-REQ-0055 */
static void tc_0127_rx_open_config_and_discard(void)
{
    const aieb_a429_rx_config_t lp = { AIEB_A429_SPEED_LOW, true };
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    fake_hi3593_rx_line(&g_fx.spi[0], 1u, 0x11111111u);      /* stale words */
    fake_hi3593_rx_line(&g_fx.spi[0], 1u, 0x22222222u);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_2, &lp), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[0].rxcr[1], HI3593_RCR_RATE | HI3593_RCR_PARITY);
    CU_ASSERT_EQUAL(g_fx.spi[0].rxcr[0], 0u);                 /* other receiver untouched */
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_2, &w), AIEB_ERR_EMPTY);
    g_fx.spi[1].stuck_read[HI3593_OP_R_RX1CR] = 0x55;
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_1, &RX_HS), AIEB_ERR_DEVICE);
    g_fx.spi[1].stuck_read[HI3593_OP_R_RX1CR] = -1;
    g_fx.spi[1].fail_transfers = 1u;
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_1, &RX_HS), AIEB_ERR_BUS);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_1, &w), AIEB_ERR_STATE);
    fx_teardown();
}

/** @test AIEB-TC-0128
 *  @verifies AIEB-SW-REQ-0024 AIEB-SW-REQ-0025 AIEB-SW-REQ-0030 AIEB-SW-REQ-0037 */
static void tc_0128_polled_receive(void)
{
    aieb_a429_rx_status_t st;
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI3_1, &RX_HS), AIEB_OK);
    for (uint32_t i = 1u; i <= 5u; i++) {
        fake_hi3593_rx_line(&g_fx.spi[2], 0u, i * 0x01010101u);
    }
    for (uint32_t i = 1u; i <= 5u; i++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI3_1, &w), AIEB_OK);
        CU_ASSERT_EQUAL(w, i * 0x01010101u);
        if (i == 1u) {
            CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI3_1, &st), AIEB_OK);
            CU_ASSERT_TRUE(st.open);
            CU_ASSERT_EQUAL(st.received, 5u);
            CU_ASSERT_EQUAL(st.queued, 4u);
        }
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI3_1, &w), AIEB_ERR_EMPTY);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI3_2, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.open);
    CU_ASSERT_EQUAL(st.received, 0u);
    fx_teardown();
}

/** @test AIEB-TC-0129
 *  @verifies AIEB-SW-REQ-0036 AIEB-SW-REQ-0039 AIEB-SW-REQ-0060 AIEB-SW-REQ-0141 */
static void tc_0129_interrupt_driven_receive(void)
{
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(true), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_2, &RX_HS), AIEB_OK);
    CU_ASSERT_TRUE(g_fx.spi_irq_on[1][1]);
    CU_ASSERT_FALSE(g_fx.spi_irq_on[1][0]);
    fake_hi3593_rx_line(&g_fx.spi[1], 1u, 0xABCD0001u);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_2, &w), AIEB_ERR_EMPTY);   /* not polled */
    aieb_hal_a429_spi_rx_isr(1u, 0u);                         /* closed receiver: ignored */
    aieb_hal_a429_spi_rx_isr(3u, 1u);                         /* invalid indices: ignored */
    aieb_hal_a429_spi_rx_isr(1u, 2u);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_2, &w), AIEB_ERR_EMPTY);
    aieb_hal_a429_spi_rx_isr(1u, 1u);                         /* RxINT */
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_2, &w), AIEB_OK);
    CU_ASSERT_EQUAL(w, 0xABCD0001u);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_close(AIEB_A429_RX_SPI2_2), AIEB_OK);
    CU_ASSERT_FALSE(g_fx.spi_irq_on[1][1]);
    fx_teardown();
}

/** @test AIEB-TC-0130
 *  @verifies AIEB-LLR-0071 AIEB-SW-REQ-0033 AIEB-SW-REQ-0059 */
static void tc_0130_selftest_loopback(void)
{
    const aieb_a429_tx_config_t ls = { AIEB_A429_SPEED_LOW, false, 0u };
    uint32_t w1 = 0u;
    uint32_t w2 = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI2, &ls), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_1, &RX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_2, &RX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback(AIEB_A429_DEV_SPI2, true), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[1].tcr, HI3593_TCR_TMODE | HI3593_TCR_RATE | HI3593_TCR_SELFTEST);
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_SPI2, 0x0F0F1234u), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_1, &w1), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI2_2, &w2), AIEB_OK);
    CU_ASSERT_EQUAL(w1, 0x0F0F1234u);
    CU_ASSERT_EQUAL(w2, ~0x0F0F1234u);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_close(AIEB_A429_TX_SPI2), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI2, &TX_HS), AIEB_OK);   /* SELFTEST kept */
    CU_ASSERT_EQUAL(g_fx.spi[1].tcr, HI3593_TCR_TMODE | HI3593_TCR_SELFTEST);
    CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback(AIEB_A429_DEV_SPI2, false), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.spi[1].tcr, HI3593_TCR_TMODE);
    g_fx.spi[1].stuck_read[HI3593_OP_R_TCR] = 0;
    CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback(AIEB_A429_DEV_SPI2, true), AIEB_ERR_DEVICE);
    fx_teardown();
}

/** @test AIEB-TC-0131
 *  @verifies AIEB-SW-REQ-0042 */
static void tc_0131_label_filter_unsupported(void)
{
    const uint8_t lbl[2] = { 0310u, 0311u };

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_SPI1_1, lbl, 2u), AIEB_ERR_UNSUPPORTED);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_SPI3_2, NULL, 0u), AIEB_ERR_UNSUPPORTED);
    fx_teardown();
}

/** @test AIEB-TC-0132
 *  @verifies AIEB-SW-REQ-0028 AIEB-SW-REQ-0029 AIEB-SW-REQ-0032 */
static void tc_0132_queue_capacity_overflow_flush(void)
{
    aieb_a429_rx_status_t st;
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(true), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_1, &RX_HS), AIEB_OK);
    for (uint32_t burst = 0u; burst < 5u; burst++) {         /* 160 words, queue holds 128 */
        for (uint32_t i = 0u; i < 32u; i++) {
            fake_hi3593_rx_line(&g_fx.spi[0], 0u, burst * 32u + i);
        }
        aieb_hal_a429_spi_rx_isr(0u, 0u);
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI1_1, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.received, 160u);
    CU_ASSERT_EQUAL(st.queued, AIEB_HAL_A429_RXQ_WORDS);
    CU_ASSERT_EQUAL(st.dropped, 160u - AIEB_HAL_A429_RXQ_WORDS);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &w), AIEB_OK);
    CU_ASSERT_EQUAL(w, 0u);                                   /* oldest kept */
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_flush(AIEB_A429_RX_SPI1_1), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI1_1, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.queued, 0u);
    CU_ASSERT_EQUAL(st.received, 0u);
    CU_ASSERT_EQUAL(st.dropped, 0u);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &w), AIEB_ERR_EMPTY);
    fx_teardown();
}

/** @test AIEB-TC-0133
 *  @verifies AIEB-SW-REQ-0057 AIEB-SW-REQ-0030 */
static void tc_0133_receive_bus_errors(void)
{
    aieb_a429_rx_status_t st;
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_1, &RX_HS), AIEB_OK);
    g_fx.spi[0].fail_transfers = 1u;
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &w), AIEB_ERR_EMPTY);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI1_1, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.bus_errors, 1u);
    fx_teardown();
}

/** @test AIEB-TC-0134
 *  @verifies AIEB-SW-REQ-0046 */
static void tc_0134_spi_parity_check_flags_bit32(void)
{
    const aieb_a429_rx_config_t pc = { AIEB_A429_SPEED_HIGH, true };
    aieb_a429_rx_status_t st;
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_1, &pc), AIEB_OK);
    fake_hi3593_rx_line(&g_fx.spi[0], 0u, 0x00000001u);      /* odd parity: correct */
    fake_hi3593_rx_line(&g_fx.spi[0], 0u, 0x00000003u);      /* even parity: error */
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &w), AIEB_OK);
    CU_ASSERT_EQUAL(w, 0x00000001u);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &w), AIEB_OK);
    CU_ASSERT_EQUAL(w, 0x80000003u);                          /* delivered, bit 32 = error flag */
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_SPI1_1, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.parity_errors, 0u);
    fx_teardown();
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0120 SPI init: master reset and device configuration", tc_0120_init_configures_devices },
    { "AIEB-TC-0121 SPI init: absent and faulty devices", tc_0121_absent_and_faulty_devices },
    { "AIEB-TC-0122 SPI tx_open register value and verification", tc_0122_tx_open_register_value },
    { "AIEB-TC-0123 SPI fixed inter-word gap", tc_0123_gap_not_configurable },
    { "AIEB-TC-0124 SPI transmit word unchanged", tc_0124_transmit_word_unchanged },
    { "AIEB-TC-0125 SPI transmit FIFO full", tc_0125_transmit_fifo_full },
    { "AIEB-TC-0126 SPI transmit bus errors", tc_0126_transmit_bus_errors },
    { "AIEB-TC-0127 SPI rx_open configuration and discard", tc_0127_rx_open_config_and_discard },
    { "AIEB-TC-0128 SPI polled reception", tc_0128_polled_receive },
    { "AIEB-TC-0129 SPI interrupt-driven reception", tc_0129_interrupt_driven_receive },
    { "AIEB-TC-0130 SPI SELFTEST loopback", tc_0130_selftest_loopback },
    { "AIEB-TC-0131 SPI label filter unsupported", tc_0131_label_filter_unsupported },
    { "AIEB-TC-0132 receive queue capacity, overflow and flush", tc_0132_queue_capacity_overflow_flush },
    { "AIEB-TC-0133 SPI receive bus errors counted", tc_0133_receive_bus_errors },
    { "AIEB-TC-0134 SPI parity check flags bit 32", tc_0134_spi_parity_check_flags_bit32 },
};

void integration_register_spi(void)
{
    (void)aieb_add_suite("hal_arinc429_spi", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
