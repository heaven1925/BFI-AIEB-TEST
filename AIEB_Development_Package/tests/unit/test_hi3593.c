/**
 * @file test_hi3593.c
 * @brief Unit tests of the HI-3593 driver (src/drivers/hi3593) against the HI-3593 model.
 */
#include "aieb_test_runner.h"
#include "fake_hi3593.h"
#include "hi3593/hi3593.h"
#include "mock_pin.h"
#include "stub_time.h"
#include "unit_suites.h"

static fake_hi3593_t s_f;
static hi3593_t s_dev;

static int setup(void)
{
    stub_time_reset();
    mock_pin_reset();
    fake_hi3593_init(&s_f, 8u);
    s_dev.spi = s_f.dev;
    return 0;
}

/** @test AIEB-TC-0030
 *  @verifies AIEB-LLR-0030 */
static void tc_0030_command_and_register_frames(void)
{
    uint8_t v = 0u;

    setup();
    CU_ASSERT_EQUAL(hi3593_write_reg(&s_dev, HI3593_OP_W_RX1CR, 0x5Au), IO_OK);
    CU_ASSERT_EQUAL(hi3593_read_reg(&s_dev, HI3593_OP_R_RX1CR, &v), IO_OK);
    CU_ASSERT_EQUAL(v, 0x5Au);
    CU_ASSERT_EQUAL(hi3593_command(&s_dev, HI3593_OP_SOFT_RESET), IO_OK);
    CU_ASSERT_EQUAL(s_f.log_count, 3u);
    CU_ASSERT_EQUAL(s_f.log[0].op, HI3593_OP_W_RX1CR);
    CU_ASSERT_EQUAL(s_f.log[0].len, 1u);
    CU_ASSERT_EQUAL(s_f.log[0].data[0], 0x5Au);
    CU_ASSERT_EQUAL(s_f.log[1].op, HI3593_OP_R_RX1CR);
    CU_ASSERT_EQUAL(s_f.log[2].op, HI3593_OP_SOFT_RESET);
    CU_ASSERT_EQUAL(s_f.log[2].len, 0u);
    CU_ASSERT_EQUAL(s_f.soft_resets, 1u);
}

/** @test AIEB-TC-0031
 *  @verifies AIEB-LLR-0031 */
static void tc_0031_write_rejects_bad_length(void)
{
    const uint8_t d[5] = { 0 };

    setup();
    CU_ASSERT_EQUAL(hi3593_write(&s_dev, HI3593_OP_W_TX_FIFO, d, 5u), IO_ERR_PARAM);
    CU_ASSERT_EQUAL(hi3593_write(&s_dev, HI3593_OP_W_TX_FIFO, NULL, 4u), IO_ERR_PARAM);
    CU_ASSERT_EQUAL(s_f.log_count, 0u);
}

/** @test AIEB-TC-0032
 *  @verifies AIEB-LLR-0032 AIEB-SW-REQ-0051 */
static void tc_0032_configure_sequence(void)
{
    const hi3593_config_t cfg = { 0x04u, true, true, true, true, true };

    setup();
    CU_ASSERT_EQUAL(hi3593_configure(&s_dev, &cfg), IO_OK);
    CU_ASSERT_EQUAL(s_f.log[0].op, HI3593_OP_SOFT_RESET);
    CU_ASSERT_EQUAL(s_f.log[1].op, HI3593_OP_W_ACLKDIV);
    CU_ASSERT_EQUAL(s_f.log[1].data[0], 0x04u);
    CU_ASSERT_EQUAL(s_f.log[2].op, HI3593_OP_W_TCR);
    CU_ASSERT_EQUAL(s_f.log[2].data[0], HI3593_TCR_TMODE | HI3593_TCR_RATE | HI3593_TCR_TFLIP | HI3593_TCR_TPARITY);
    CU_ASSERT_EQUAL(s_f.log[3].data[0], HI3593_RCR_RATE | HI3593_RCR_RFLIP | HI3593_RCR_PARITY);
    CU_ASSERT_EQUAL(s_f.log[4].data[0], HI3593_RCR_RATE | HI3593_RCR_RFLIP | HI3593_RCR_PARITY);
    CU_ASSERT_EQUAL(s_f.log[5].op, HI3593_OP_W_FLAGINT);
    CU_ASSERT_EQUAL(s_f.log[5].data[0], 0x00u);
    CU_ASSERT_EQUAL(s_f.log_count, 9u);                      /* + 3 read-backs */
}

/** @test AIEB-TC-0033
 *  @verifies AIEB-LLR-0032 AIEB-SW-REQ-0052 */
static void tc_0033_configure_detects_faults(void)
{
    const hi3593_config_t cfg = { 0x04u, false, false, false, false, false };

    setup();
    s_f.absent = true;
    CU_ASSERT_EQUAL(hi3593_configure(&s_dev, &cfg), IO_ERR_DEVICE);
    setup();
    s_f.stuck_read[HI3593_OP_R_RX2CR] = 0x01;
    CU_ASSERT_EQUAL(hi3593_configure(&s_dev, &cfg), IO_ERR_DEVICE);
    setup();
    s_f.fail_transfers = 1u;
    CU_ASSERT_EQUAL(hi3593_configure(&s_dev, &cfg), IO_ERR_BUS);
}

/** @test AIEB-TC-0034
 *  @verifies AIEB-LLR-0033 AIEB-IF-REQ-0004 */
static void tc_0034_tx_load_byte_order(void)
{
    uint8_t tsr = 0u;
    uint32_t w = 0u;

    setup();
    CU_ASSERT_EQUAL(hi3593_write_reg(&s_dev, HI3593_OP_W_TCR, HI3593_TCR_TMODE), IO_OK);
    CU_ASSERT_EQUAL(hi3593_tx_load(&s_dev, 0x11223344u), IO_OK);
    CU_ASSERT_EQUAL(s_f.log[1].op, HI3593_OP_W_TX_FIFO);
    CU_ASSERT_EQUAL(s_f.log[1].data[0], 0x11u);              /* MSB first, label byte last */
    CU_ASSERT_EQUAL(s_f.log[1].data[3], 0x44u);
    CU_ASSERT_TRUE(fake_hi3593_line_pop(&s_f, &w));
    CU_ASSERT_EQUAL(w, 0x11223344u);
    CU_ASSERT_EQUAL(hi3593_tx_status(&s_dev, &tsr), IO_OK);
    CU_ASSERT_EQUAL(tsr, HI3593_TSR_IDLE);
    s_f.tx_hold = true;                                       /* TMODE = 0 style: send command */
    CU_ASSERT_EQUAL(hi3593_tx_load(&s_dev, 1u), IO_OK);
    CU_ASSERT_EQUAL(hi3593_tx_status(&s_dev, &tsr), IO_OK);
    CU_ASSERT_EQUAL(tsr & HI3593_SR_FIFO_EMPTY, 0u);
    s_f.tx_hold = false;
    CU_ASSERT_EQUAL(hi3593_tx_send(&s_dev), IO_OK);
    CU_ASSERT_EQUAL(fake_hi3593_fifo_count(&s_f.txf), 0u);
}

/** @test AIEB-TC-0035
 *  @verifies AIEB-LLR-0034 */
static void tc_0035_rx_read(void)
{
    uint32_t w = 0u;
    bool got = true;
    uint8_t sr = 0u;

    setup();
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX2, &w, &got), IO_OK);
    CU_ASSERT_FALSE(got);
    fake_hi3593_rx_line(&s_f, 1u, 0xCAFEF00Du);
    CU_ASSERT_EQUAL(hi3593_rx_status(&s_dev, HI3593_RX2, &sr), IO_OK);
    CU_ASSERT_EQUAL(sr & HI3593_SR_FIFO_EMPTY, 0u);
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX2, &w, &got), IO_OK);
    CU_ASSERT_TRUE(got);
    CU_ASSERT_EQUAL(w, 0xCAFEF00Du);
    fake_hi3593_rx_line(&s_f, 0u, 0x01020304u);
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX1, &w, &got), IO_OK);
    CU_ASSERT_EQUAL(w, 0x01020304u);
    s_f.fail_transfers = 1u;
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX1, &w, &got), IO_ERR_BUS);
    CU_ASSERT_FALSE(got);
    fake_hi3593_rx_line(&s_f, 0u, 5u);
    s_f.fail_at = s_f.transfers + 3u;                         /* status (2 transfers) ok, FIFO read fails */
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX1, &w, &got), IO_ERR_BUS);
    CU_ASSERT_FALSE(got);
}

/** @test AIEB-TC-0036
 *  @verifies AIEB-LLR-0035 AIEB-SW-REQ-0050 */
static void tc_0036_master_reset_pulse(void)
{
    const io_pin_t mr = MOCK_PIN(16);
    const mock_pin_event_t *e0;
    const mock_pin_event_t *e1;

    setup();
    hi3593_hw_reset(&mr);
    CU_ASSERT_EQUAL(mock_pin_writes(), 2u);
    e0 = mock_pin_event(0u);
    e1 = mock_pin_event(1u);
    CU_ASSERT_PTR_NOT_NULL_FATAL(e0);
    CU_ASSERT_PTR_NOT_NULL_FATAL(e1);
    CU_ASSERT_TRUE(e0->level);
    CU_ASSERT_FALSE(e1->level);
    CU_ASSERT_TRUE(e1->t_us - e0->t_us >= 2000u);            /* pulse >= 2 ms */
    CU_ASSERT_TRUE(stub_time_delayed_us() >= 4000u);          /* pulse + recovery */
}

/** @test AIEB-TC-0037
 *  @verifies AIEB-LLR-0036 */
static void tc_0037_selftest_model_loopback(void)
{
    uint32_t w = 0u;
    bool got = false;

    setup();
    CU_ASSERT_EQUAL(hi3593_write_reg(&s_dev, HI3593_OP_W_TCR, HI3593_TCR_TMODE | HI3593_TCR_SELFTEST), IO_OK);
    CU_ASSERT_EQUAL(hi3593_tx_load(&s_dev, 0x12345678u), IO_OK);
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX1, &w, &got), IO_OK);
    CU_ASSERT_EQUAL(w, 0x12345678u);
    CU_ASSERT_EQUAL(hi3593_rx_read(&s_dev, HI3593_RX2, &w, &got), IO_OK);
    CU_ASSERT_EQUAL(w, ~0x12345678u);
    CU_ASSERT_EQUAL(hi3593_soft_reset(&s_dev), IO_OK);
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0030 HI-3593 command and register frames", tc_0030_command_and_register_frames },
    { "AIEB-TC-0031 HI-3593 write rejects bad length", tc_0031_write_rejects_bad_length },
    { "AIEB-TC-0032 HI-3593 configure register sequence", tc_0032_configure_sequence },
    { "AIEB-TC-0033 HI-3593 configure detects absent/stuck/bus faults", tc_0033_configure_detects_faults },
    { "AIEB-TC-0034 HI-3593 TX FIFO load byte order and send", tc_0034_tx_load_byte_order },
    { "AIEB-TC-0035 HI-3593 RX FIFO read", tc_0035_rx_read },
    { "AIEB-TC-0036 HI-3593 master reset pulse", tc_0036_master_reset_pulse },
    { "AIEB-TC-0037 HI-3593 SELFTEST loopback (model)", tc_0037_selftest_model_loopback },
};

void unit_register_hi3593(void)
{
    (void)aieb_add_suite("hi3593", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
