/**
 * @file test_hal_rs422.c
 * @brief Integration tests of the RS-422 module (HAL + io_serial port mock).
 */
#include <string.h>
#include "aieb_test_runner.h"
#include "hal_fixture.h"
#include "integration_suites.h"

static const aieb_rs422_config_t CFG_115K = { 115200u };

/** @test AIEB-TC-0160
 *  @verifies AIEB-SW-REQ-0102 AIEB-SW-REQ-0111 */
static void tc_0160_open_parameter_checks(void)
{
    aieb_rs422_config_t c;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, NULL, NULL), AIEB_ERR_PARAM);
    c.baud = AIEB_HAL_RS422_BAUD_MIN - 1u;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &c, NULL), AIEB_ERR_PARAM);
    c.baud = AIEB_HAL_RS422_BAUD_MAX + 1u;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &c, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(g_fx.baud_calls, 0u);
    c.baud = AIEB_HAL_RS422_BAUD_MIN;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &c, NULL), AIEB_OK);
    c.baud = AIEB_HAL_RS422_BAUD_MAX;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &c, NULL), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0161
 *  @verifies AIEB-SW-REQ-0103 AIEB-SW-REQ-0104 AIEB-SW-REQ-0106 AIEB-SW-REQ-0114 */
static void tc_0161_open_sets_baud(void)
{
    uint32_t actual = 0u;
    aieb_rs422_status_t st;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, &actual), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.baud_last[1], 115200u);
    CU_ASSERT_EQUAL(actual, 115200u - 115u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH3, &st), AIEB_OK);
    CU_ASSERT_TRUE(st.open);
    CU_ASSERT_EQUAL(st.baud_requested, 115200u);
    CU_ASSERT_EQUAL(st.baud_actual, actual);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, NULL), AIEB_ERR_STATE);
    g_fx.baud_fail = true;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, &actual), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH2, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.open);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH2, NULL), AIEB_ERR_PARAM);
    fx_teardown();
}

/** @test AIEB-TC-0162
 *  @verifies AIEB-SW-REQ-0105 */
static void tc_0162_open_discards_pending_input(void)
{
    const uint8_t junk[3] = { 1u, 2u, 3u };
    uint8_t b[4];
    size_t n = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    mock_serial_inject_rx(&g_fx.ser[0], junk, 3u);
    g_fx.ser[0].errors = IO_SERIAL_ERR_FRAMING;
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, NULL), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, sizeof(b), &n), AIEB_ERR_EMPTY);
    CU_ASSERT_EQUAL(n, 0u);
    CU_ASSERT_EQUAL(g_fx.ser[0].errors, 0u);
    fx_teardown();
}

/** @test AIEB-TC-0163
 *  @verifies AIEB-SW-REQ-0116 */
static void tc_0163_channel_not_fitted(void)
{
    fx_setup(false);
    g_fx.port.rs422[1] = NULL;
    CU_ASSERT_EQUAL_FATAL(aieb_hal_init(&g_fx.port), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, NULL), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, NULL), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0164
 *  @verifies AIEB-SW-REQ-0107 AIEB-SW-REQ-0111 AIEB-SW-REQ-0113 */
static void tc_0164_write_non_blocking(void)
{
    const uint8_t data[8] = { 'A', 'I', 'E', 'B', '-', '4', '2', '2' };
    size_t n = 99u;
    aieb_rs422_status_t st;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, data, 8u, &n), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, NULL), AIEB_OK);
    g_fx.ser[0].tx_capacity = 5u;
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, data, 8u, &n), AIEB_OK);
    CU_ASSERT_EQUAL(n, 5u);                                   /* partial: buffer full */
    CU_ASSERT_EQUAL(memcmp(g_fx.ser[0].tx, data, 5u), 0);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, data, 0u, &n), AIEB_OK);
    CU_ASSERT_EQUAL(n, 0u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, NULL, 0u, &n), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, NULL, 1u, &n), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, data, 1u, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH2, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.tx_bytes, 5u);
    fx_teardown();
}

/** @test AIEB-TC-0165
 *  @verifies AIEB-SW-REQ-0108 */
static void tc_0165_write_all_timeout(void)
{
    uint8_t data[64];
    aieb_rs422_status_t st;

    memset(data, 0x5A, sizeof(data));
    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, NULL), AIEB_OK);
    g_fx.ser[1].tx_per_call = 7u;
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH3, data, 64u, 100u), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.ser[1].tx_len, 64u);
    g_fx.ser[1].tx_capacity = 80u;                            /* only 16 more bytes fit */
    stub_time_set_step(1000u, 1u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH3, data, 64u, 20u), AIEB_ERR_TIMEOUT);
    CU_ASSERT_TRUE(stub_time_now_us() >= 20000u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH3, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.tx_bytes, 80u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH3, NULL, 1u, 5u), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH3, NULL, 0u, 5u), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0166
 *  @verifies AIEB-SW-REQ-0109 AIEB-SW-REQ-0111 */
static void tc_0166_read(void)
{
    const uint8_t in[5] = { 'h', 'e', 'l', 'l', 'o' };
    uint8_t b[8];
    size_t n = 0u;
    aieb_rs422_status_t st;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, NULL), AIEB_OK);
    mock_serial_inject_rx(&g_fx.ser[0], in, 5u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, 3u, &n), AIEB_OK);
    CU_ASSERT_EQUAL(n, 3u);
    CU_ASSERT_EQUAL(memcmp(b, "hel", 3u), 0);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, sizeof(b), &n), AIEB_OK);
    CU_ASSERT_EQUAL(n, 2u);
    CU_ASSERT_EQUAL(memcmp(b, "lo", 2u), 0);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, sizeof(b), &n), AIEB_ERR_EMPTY);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, NULL, 1u, &n), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, 0u, &n), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, 1u, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH2, &st), AIEB_OK);
    CU_ASSERT_EQUAL(st.rx_bytes, 5u);
    fx_teardown();
}

/** @test AIEB-TC-0167
 *  @verifies AIEB-SW-REQ-0110 */
static void tc_0167_errors_take_and_clear(void)
{
    uint32_t e = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &CFG_115K, NULL), AIEB_OK);
    g_fx.ser[0].errors = IO_SERIAL_ERR_PARITY | IO_SERIAL_ERR_OVERRUN | IO_SERIAL_ERR_FRAMING |
                         IO_SERIAL_ERR_OTHER;
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH2, &e), AIEB_OK);
    CU_ASSERT_EQUAL(e, AIEB_RS422_ERR_PARITY | AIEB_RS422_ERR_OVERRUN | AIEB_RS422_ERR_FRAMING |
                       AIEB_RS422_ERR_OTHER);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH2, &e), AIEB_OK);
    CU_ASSERT_EQUAL(e, 0u);
    g_fx.ser[0].errors = IO_SERIAL_ERR_FRAMING;
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH2, &e), AIEB_OK);
    CU_ASSERT_EQUAL(e, AIEB_RS422_ERR_FRAMING);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH2, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH3, &e), AIEB_ERR_STATE);
    fx_teardown();
}

/** @test AIEB-TC-0168
 *  @verifies AIEB-SW-REQ-0105 AIEB-SW-REQ-0115 AIEB-SW-REQ-0113 */
static void tc_0168_flush_and_close(void)
{
    const uint8_t in[2] = { 7u, 8u };
    uint8_t b[2];
    size_t n = 0u;
    aieb_rs422_status_t st;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_flush_rx(AIEB_RS422_CH3), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_close(AIEB_RS422_CH3), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, NULL), AIEB_OK);
    mock_serial_inject_rx(&g_fx.ser[1], in, 2u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_flush_rx(AIEB_RS422_CH3), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH3, b, 2u, &n), AIEB_ERR_EMPTY);
    mock_serial_inject_rx(&g_fx.ser[1], in, 2u);
    CU_ASSERT_EQUAL(aieb_hal_rs422_close(AIEB_RS422_CH3), AIEB_OK);
    CU_ASSERT_EQUAL(g_fx.ser[1].rx_pos, g_fx.ser[1].rx_len);  /* close discarded the input */
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH3, &st), AIEB_OK);
    CU_ASSERT_FALSE(st.open);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH3, b, 2u, &n), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH3, in, 2u, 5u), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &CFG_115K, NULL), AIEB_OK);   /* re-open */
    fx_teardown();
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0160 RS-422 open parameter checks", tc_0160_open_parameter_checks },
    { "AIEB-TC-0161 RS-422 open sets the baud rate", tc_0161_open_sets_baud },
    { "AIEB-TC-0162 RS-422 open discards pending input", tc_0162_open_discards_pending_input },
    { "AIEB-TC-0163 RS-422 channel not fitted", tc_0163_channel_not_fitted },
    { "AIEB-TC-0164 RS-422 non-blocking write", tc_0164_write_non_blocking },
    { "AIEB-TC-0165 RS-422 write-all with timeout", tc_0165_write_all_timeout },
    { "AIEB-TC-0166 RS-422 non-blocking read", tc_0166_read },
    { "AIEB-TC-0167 RS-422 receiver errors take-and-clear", tc_0167_errors_take_and_clear },
    { "AIEB-TC-0168 RS-422 flush and close", tc_0168_flush_and_close },
};

void integration_register_rs422(void)
{
    (void)aieb_add_suite("hal_rs422", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
