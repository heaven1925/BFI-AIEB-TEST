/**
 * @file test_hal_core.c
 * @brief Integration tests: HAL life cycle, version, status names, common ARINC 429 validation.
 */
#include <string.h>
#include "aieb_test_runner.h"
#include "hal_fixture.h"
#include "integration_suites.h"

static const aieb_a429_tx_config_t TX_HS = { AIEB_A429_SPEED_HIGH, false, 0u };
static const aieb_a429_rx_config_t RX_HS = { AIEB_A429_SPEED_HIGH, false };

/** @test AIEB-TC-0100
 *  @verifies AIEB-IF-REQ-0001 AIEB-SW-REQ-0001 AIEB-SW-REQ-0002 AIEB-SW-REQ-0003 AIEB-SW-REQ-0004 */
static void tc_0100_init_life_cycle(void)
{
    fx_setup(false);
    CU_ASSERT_FALSE(aieb_hal_is_initialized());
    CU_ASSERT_EQUAL(aieb_hal_init(NULL), AIEB_ERR_PARAM);
    CU_ASSERT_FALSE(aieb_hal_is_initialized());
    CU_ASSERT_EQUAL(aieb_hal_init(&g_fx.port), AIEB_OK);
    CU_ASSERT_TRUE(aieb_hal_is_initialized());
    CU_ASSERT_EQUAL(aieb_hal_init(&g_fx.port), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_deinit(), AIEB_OK);
    CU_ASSERT_FALSE(aieb_hal_is_initialized());
    CU_ASSERT_EQUAL(aieb_hal_deinit(), AIEB_ERR_STATE);
}

/** @test AIEB-TC-0101
 *  @verifies AIEB-SW-REQ-0004 */
static void tc_0101_calls_before_init(void)
{
    aieb_a429_device_info_t info;
    aieb_a429_tx_status_t ts;
    aieb_a429_rx_status_t rs;
    aieb_rs422_status_t ss;
    const aieb_rs422_config_t rcfg = { 115200u };
    uint32_t w = 0u;
    size_t n = 0u;
    uint8_t b[2] = { 0u, 0u };
    const uint8_t lbl[1] = { 0310u };

    fx_setup(false);
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_PL, &info), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback(AIEB_A429_DEV_PL, true), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &TX_HS), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_close(AIEB_A429_TX_PL1), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_transmit(AIEB_A429_TX_PL1, 1u), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_PL1, &ts), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_PL1, &RX_HS), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_close(AIEB_A429_RX_PL1), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_PL1, &w), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_PL1, &rs), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_flush(AIEB_A429_RX_PL1), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_PL1, lbl, 1u), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &rcfg, NULL), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_close(AIEB_RS422_CH2), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_CH2, b, 1u, &n), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_CH2, b, 1u, 1u), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_CH2, b, 1u, &n), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_CH2, &w), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_flush_rx(AIEB_RS422_CH2), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_CH2, &ss), AIEB_ERR_STATE);
    CU_ASSERT_EQUAL(g_fx.spi[0].log_count, 0u);              /* no hardware access */
    CU_ASSERT_EQUAL(fake_a429ip_log_count(), 0u);
}

/** @test AIEB-TC-0102
 *  @verifies AIEB-SW-REQ-0005 AIEB-SW-REQ-0006 */
static void tc_0102_deinit_closes_everything(void)
{
    const aieb_rs422_config_t rcfg = { 115200u };
    aieb_a429_tx_status_t ts;

    CU_ASSERT_EQUAL_FATAL(fx_init(true), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &TX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI2, &TX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_PL2, &RX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI3_2, &RX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &rcfg, NULL), AIEB_OK);
    CU_ASSERT_TRUE(g_fx.pl_irq_on);
    CU_ASSERT_TRUE(g_fx.spi_irq_on[2][1]);
    CU_ASSERT_EQUAL(aieb_hal_deinit(), AIEB_OK);
    CU_ASSERT_FALSE(g_fx.pl_irq_on);                          /* interrupts released */
    CU_ASSERT_FALSE(g_fx.spi_irq_on[2][1]);
    CU_ASSERT_EQUAL(aieb_hal_init(&g_fx.port), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_PL1, &ts), AIEB_OK);
    CU_ASSERT_FALSE(ts.open);                                 /* channels closed after re-init */
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &TX_HS), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH3, &rcfg, NULL), AIEB_OK);
    fx_teardown();
}

/** @test AIEB-TC-0103
 *  @verifies AIEB-SW-REQ-0007 AIEB-SW-REQ-0008 */
static void tc_0103_version_and_status_names(void)
{
    CU_ASSERT_STRING_EQUAL(aieb_hal_version(), "1.1.0");
    CU_ASSERT_STRING_EQUAL(aieb_hal_version(), AIEB_HAL_VERSION_STRING);
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_OK), "AIEB_OK");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_PARAM), "AIEB_ERR_PARAM");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_STATE), "AIEB_ERR_STATE");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_TIMEOUT), "AIEB_ERR_TIMEOUT");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_BUS), "AIEB_ERR_BUS");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_DEVICE), "AIEB_ERR_DEVICE");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_UNSUPPORTED), "AIEB_ERR_UNSUPPORTED");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_FULL), "AIEB_ERR_FULL");
    CU_ASSERT_STRING_EQUAL(aieb_status_str(AIEB_ERR_EMPTY), "AIEB_ERR_EMPTY");
    CU_ASSERT_STRING_EQUAL(aieb_status_str((aieb_status_t)-99), "AIEB_ERR_UNKNOWN");
}

/** @test AIEB-TC-0104
 *  @verifies AIEB-SW-REQ-0009 */
static void tc_0104_port_validation(void)
{
    fx_setup(false);
    g_fx.port.rs422_set_baud = NULL;
    CU_ASSERT_EQUAL(aieb_hal_init(&g_fx.port), AIEB_ERR_PARAM);
    g_fx.port.rs422[0] = NULL;
    g_fx.port.rs422[1] = NULL;
    CU_ASSERT_EQUAL(aieb_hal_init(&g_fx.port), AIEB_OK);       /* no RS-422 fitted: no baud hook needed */
    fx_teardown();
}

/** @test AIEB-TC-0105
 *  @verifies AIEB-SW-REQ-0017 AIEB-SW-REQ-0081 AIEB-SW-REQ-0116 */
static void tc_0105_empty_port(void)
{
    aieb_hal_port_t empty;
    aieb_a429_device_info_t info;
    const aieb_rs422_config_t rcfg = { 115200u };
    const uint8_t lbl[1] = { 1u };

    fx_setup(false);
    memset(&empty, 0, sizeof(empty));
    CU_ASSERT_EQUAL_FATAL(aieb_hal_init(&empty), AIEB_OK);
    for (uint32_t d = 0u; d < (uint32_t)AIEB_A429_DEV_COUNT; d++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info((aieb_a429_device_t)d, &info), AIEB_OK);
        CU_ASSERT_FALSE(info.present);
        CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback((aieb_a429_device_t)d, true), AIEB_ERR_DEVICE);
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &TX_HS), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL2, &TX_HS), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI2_1, &RX_HS), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_PL1, &RX_HS), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_PL1, lbl, 1u), AIEB_ERR_DEVICE);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_CH2, &rcfg, NULL), AIEB_ERR_DEVICE);
    aieb_hal_a429_pl_isr();                                   /* safe while absent */
    aieb_hal_a429_spi_rx_isr(0u, 0u);
    fx_teardown();
}

/** @test AIEB-TC-0106
 *  @verifies AIEB-SW-REQ-0012 AIEB-SW-REQ-0013 AIEB-SW-REQ-0034 AIEB-SW-REQ-0101 */
static void tc_0106_invalid_identifiers(void)
{
    aieb_a429_device_info_t info;
    aieb_a429_tx_status_t ts;
    aieb_a429_rx_status_t rs;
    aieb_rs422_status_t ss;
    const aieb_rs422_config_t rcfg = { 115200u };
    const aieb_a429_tx_t badtx[2] = { AIEB_A429_TX_COUNT, (aieb_a429_tx_t)255 };
    const aieb_a429_rx_t badrx[2] = { AIEB_A429_RX_COUNT, (aieb_a429_rx_t)-1 };
    uint32_t w = 0u;
    size_t n = 0u;
    uint8_t b[1] = { 0u };
    const uint8_t lbl[1] = { 1u };

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    for (uint32_t i = 0u; i < 2u; i++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(badtx[i], &TX_HS), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_close(badtx[i]), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_transmit(badtx[i], 1u), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(badtx[i], &ts), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(badrx[i], &RX_HS), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_close(badrx[i]), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_receive(badrx[i], &w), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(badrx[i], &rs), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_flush(badrx[i]), AIEB_ERR_PARAM);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_set_label_filter(badrx[i], lbl, 1u), AIEB_ERR_PARAM);
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_COUNT, &info), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_a429_set_loopback(AIEB_A429_DEV_COUNT, true), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_open(AIEB_RS422_COUNT, &rcfg, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_close(AIEB_RS422_COUNT), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write(AIEB_RS422_COUNT, b, 1u, &n), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_write_all(AIEB_RS422_COUNT, b, 1u, 1u), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_read(AIEB_RS422_COUNT, b, 1u, &n), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_errors(AIEB_RS422_COUNT, &w), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_flush_rx(AIEB_RS422_COUNT), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_rs422_get_status(AIEB_RS422_COUNT, &ss), AIEB_ERR_PARAM);
    fx_teardown();
}

/** @test AIEB-TC-0107
 *  @verifies AIEB-SW-REQ-0014 AIEB-SW-REQ-0015 AIEB-SW-REQ-0027 AIEB-SW-REQ-0044 */
static void tc_0107_invalid_arguments(void)
{
    aieb_a429_tx_config_t tc = TX_HS;
    aieb_a429_rx_config_t rc = RX_HS;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_PL1, NULL), AIEB_ERR_PARAM);
    tc.speed = (aieb_a429_speed_t)2;
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &tc), AIEB_ERR_PARAM);
    rc.speed = (aieb_a429_speed_t)7;
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_1, &rc), AIEB_ERR_PARAM);
    tc = TX_HS;
    for (uint8_t gap = 1u; gap <= 3u; gap++) {
        tc.gap_bits = gap;
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_open(AIEB_A429_TX_PL2, &tc), AIEB_ERR_PARAM);
    }
    CU_ASSERT_EQUAL(aieb_hal_a429_receive(AIEB_A429_RX_PL1, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_a429_tx_get_status(AIEB_A429_TX_PL1, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_a429_rx_get_status(AIEB_A429_RX_PL1, NULL), AIEB_ERR_PARAM);
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_PL, NULL), AIEB_ERR_PARAM);
    fx_teardown();
}

/** @test AIEB-TC-0108
 *  @verifies AIEB-LLR-0070 AIEB-SW-REQ-0016 AIEB-SW-REQ-0018 AIEB-SW-REQ-0026 AIEB-SW-REQ-0038 */
static void tc_0108_open_close_state(void)
{
    uint32_t w = 0u;

    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    for (uint32_t t = 0u; t < (uint32_t)AIEB_A429_TX_COUNT; t++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_transmit((aieb_a429_tx_t)t, 1u), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_close((aieb_a429_tx_t)t), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_open((aieb_a429_tx_t)t, &TX_HS), AIEB_OK);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_open((aieb_a429_tx_t)t, &TX_HS), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_tx_close((aieb_a429_tx_t)t), AIEB_OK);
    }
    for (uint32_t r = 0u; r < (uint32_t)AIEB_A429_RX_COUNT; r++) {
        CU_ASSERT_EQUAL(aieb_hal_a429_receive((aieb_a429_rx_t)r, &w), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_close((aieb_a429_rx_t)r), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_flush((aieb_a429_rx_t)r), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_open((aieb_a429_rx_t)r, &RX_HS), AIEB_OK);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_open((aieb_a429_rx_t)r, &RX_HS), AIEB_ERR_STATE);
        CU_ASSERT_EQUAL(aieb_hal_a429_receive((aieb_a429_rx_t)r, &w), AIEB_ERR_EMPTY);
        CU_ASSERT_EQUAL(aieb_hal_a429_rx_close((aieb_a429_rx_t)r), AIEB_OK);
    }
    fx_teardown();
}

/** @test AIEB-TC-0109
 *  @verifies AIEB-SW-REQ-0035 AIEB-SW-REQ-0080 */
static void tc_0109_device_info(void)
{
    aieb_a429_device_info_t info;

    CU_ASSERT_EQUAL_FATAL(fx_init(true), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_SPI2, &info), AIEB_OK);
    CU_ASSERT_TRUE(info.present);
    CU_ASSERT_EQUAL(info.tx_channels, 1u);
    CU_ASSERT_EQUAL(info.rx_channels, 2u);
    CU_ASSERT_EQUAL(info.tx_fifo_words, 32u);
    CU_ASSERT_EQUAL(info.rx_fifo_words, 32u);
    CU_ASSERT_FALSE(info.label_filter);
    CU_ASSERT_FALSE(info.gap_configurable);
    CU_ASSERT_FALSE(info.parity_error_drops_word);
    CU_ASSERT_TRUE(info.loopback_rx2_complemented);
    CU_ASSERT_TRUE(info.rx_interrupt);
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_PL, &info), AIEB_OK);
    CU_ASSERT_TRUE(info.present);
    CU_ASSERT_EQUAL(info.tx_channels, 2u);
    CU_ASSERT_EQUAL(info.rx_channels, 2u);
    CU_ASSERT_EQUAL(info.tx_fifo_words, 32u);
    CU_ASSERT_EQUAL(info.rx_fifo_words, 64u);
    CU_ASSERT_TRUE(info.label_filter);
    CU_ASSERT_TRUE(info.gap_configurable);
    CU_ASSERT_TRUE(info.parity_error_drops_word);
    CU_ASSERT_FALSE(info.loopback_rx2_complemented);
    CU_ASSERT_TRUE(info.rx_interrupt);
    fx_teardown();
    CU_ASSERT_EQUAL_FATAL(fx_init(false), AIEB_OK);
    CU_ASSERT_EQUAL(aieb_hal_a429_get_device_info(AIEB_A429_DEV_PL, &info), AIEB_OK);
    CU_ASSERT_FALSE(info.rx_interrupt);
    fx_teardown();
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0100 HAL init/deinit life cycle", tc_0100_init_life_cycle },
    { "AIEB-TC-0101 every operation rejected before init", tc_0101_calls_before_init },
    { "AIEB-TC-0102 deinit closes channels and releases interrupts", tc_0102_deinit_closes_everything },
    { "AIEB-TC-0103 version string and status names", tc_0103_version_and_status_names },
    { "AIEB-TC-0104 port validation", tc_0104_port_validation },
    { "AIEB-TC-0105 port without devices", tc_0105_empty_port },
    { "AIEB-TC-0106 invalid channel and device identifiers", tc_0106_invalid_identifiers },
    { "AIEB-TC-0107 invalid configuration arguments", tc_0107_invalid_arguments },
    { "AIEB-TC-0108 channel open/close state machine", tc_0108_open_close_state },
    { "AIEB-TC-0109 device information and capabilities", tc_0109_device_info },
};

void integration_register_core(void)
{
    (void)aieb_add_suite("hal_core", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
