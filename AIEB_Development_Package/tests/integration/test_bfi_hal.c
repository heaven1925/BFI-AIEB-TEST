/**
 * @file test_bfi_hal.c
 * @brief Integration tests of the simple application interface BFI_AIEB_HAL (portable part) on
 *        the device models: HAL + drivers + HI-3593 / IP core / serial models.
 */
#include <string.h>
#include "aieb_fpga_map.h"
#include "aieb_test_runner.h"
#include "bfi_aieb_hal_internal.h"
#include "console/console.h"
#include "hal_fixture.h"
#include "hi3593/hi3593_regs.h"
#include "integration_suites.h"

static mock_serial_t s_con;
static io_serial_t s_con_port;

/* Fresh models and console; the module is stopped first. */
static void setup(void)
{
    (void)BFI_AIEB_HAL_DeInit();
    fx_setup(true);
    mock_serial_init(&s_con, &s_con_port);
}

static bool start(const BFI_AIEB_Config *cfg)
{
    setup();
    return bfi_aieb_hal_start(&g_fx.port, &s_con_port, cfg);
}

static const char *console_text(void)
{
    s_con.tx[(s_con.tx_len < MOCK_SERIAL_BUF) ? s_con.tx_len : MOCK_SERIAL_BUF - 1u] = 0u;
    return (const char *)s_con.tx;
}

static void stop(void)
{
    (void)BFI_AIEB_HAL_DeInit();
}

/** @test AIEB-TC-0170
 *  @verifies AIEB-SW-REQ-0161 */
static void tc_0170_default_config(void)
{
    BFI_AIEB_Config c = BFI_AIEB_HAL_DefaultConfig();

    CU_ASSERT_TRUE(c.a429_high_speed);
    CU_ASSERT_FALSE(c.a429_loopback);
    CU_ASSERT_EQUAL(c.rs422_baud, 115200u);
    CU_ASSERT_TRUE(c.print_inventory);
}

/** @test AIEB-TC-0171
 *  @verifies AIEB-SW-REQ-0160 AIEB-SW-REQ-0165 AIEB-SW-REQ-0174 */
static void tc_0171_start_opens_everything(void)
{
    BFI_A429_Msg m;

    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_OK");
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "HI-3593 #3 (SPI): present, 1 TX / 2 RX"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "ARINC 429 IP core (PL): present, 2 TX / 2 RX"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "RS422_3: open, 115200 baud"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "ARINC 429: 100 kbit/s"));
    CU_ASSERT_EQUAL(g_fx.baud_last[0], 115200u);
    CU_ASSERT_EQUAL(g_fx.baud_last[1], 115200u);
    CU_ASSERT_TRUE(stub_time_delayed_us() >= 300u);          /* receiver synchronisation wait */
    CU_ASSERT_TRUE(g_fx.pl_irq_on);                          /* PL receivers open, interrupt on */
    CU_ASSERT_TRUE(g_fx.spi_irq_on[2][1]);                   /* every SPI receiver open */
    for (uint32_t t = 0u; t < (uint32_t)BFI_A429_TX_COUNT; t++) {
        CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Send((BFI_A429_Tx)t, 1u, 1u));   /* every transmitter open */
    }
    CU_ASSERT_EQUAL(g_fx.spi[0].tcr & HI3593_TCR_SELFTEST, 0u);         /* no loopback by default */
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &m));     /* nothing on the line */
    stop();
}

/** @test AIEB-TC-0172
 *  @verifies AIEB-SW-REQ-0164 AIEB-SW-REQ-0160 */
static void tc_0172_loopback_and_low_speed(void)
{
    BFI_AIEB_Config c = BFI_AIEB_HAL_DefaultConfig();
    BFI_A429_Msg m;

    c.a429_loopback = true;
    c.a429_high_speed = false;
    c.print_inventory = false;
    CU_ASSERT_TRUE_FATAL(start(&c));
    CU_ASSERT_EQUAL(s_con.tx_len > 0u, true);
    CU_ASSERT_PTR_NULL(strstr(console_text(), "Devices:"));             /* inventory not printed */
    for (uint32_t d = 0u; d < 3u; d++) {
        CU_ASSERT_EQUAL(g_fx.spi[d].tcr, HI3593_TCR_TMODE | HI3593_TCR_RATE | HI3593_TCR_SELFTEST);
        CU_ASSERT_EQUAL(g_fx.spi[d].rxcr[0], HI3593_RCR_RATE);
    }
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_SPI2, 0310u, 77u));   /* SELFTEST model */
    aieb_hal_a429_spi_rx_isr(1u, 0u);                                       /* RxINT */
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_SPI2_1, &m));
    CU_ASSERT_EQUAL(m.label, 0310u);
    CU_ASSERT_EQUAL(m.data, 77u);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL2, 0221u, 5u));     /* IP core loopback */
    (void)fake_a429ip_tx_line(1u, 1u);
    aieb_hal_a429_pl_isr();
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL2, &m));
    CU_ASSERT_EQUAL(m.label, 0221u);
    stop();
}

/** @test AIEB-TC-0173
 *  @verifies AIEB-SW-REQ-0162 AIEB-SW-REQ-0169 */
static void tc_0173_start_failures(void)
{
    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_FALSE(bfi_aieb_hal_start(&g_fx.port, &s_con_port, NULL));    /* already started */
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_STATE");
    stop();
    setup();
    g_fx.port.rs422_set_baud = NULL;                                       /* invalid port */
    CU_ASSERT_FALSE(bfi_aieb_hal_start(&g_fx.port, &s_con_port, NULL));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "ERROR: AIEB HAL initialisation: AIEB_ERR_PARAM"));
}

/** @test AIEB-TC-0174
 *  @verifies AIEB-SW-REQ-0163 AIEB-SW-REQ-0174 AIEB-SW-REQ-0169 */
static void tc_0174_absent_devices(void)
{
    BFI_AIEB_Config c = BFI_AIEB_HAL_DefaultConfig();

    setup();
    g_fx.spi[0].absent = true;
    fake_a429ip_set_id(0u);
    g_fx.baud_fail = true;
    c.a429_loopback = true;
    CU_ASSERT_TRUE_FATAL(bfi_aieb_hal_start(&g_fx.port, &s_con_port, &c));   /* HAL itself is fine */
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "HI-3593 #1 (SPI): NOT DETECTED"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "ARINC 429 IP core (PL): NOT DETECTED"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "RS422_2: NOT AVAILABLE"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "HI-3593 #2 (SPI): present, 1 TX / 2 RX, internal loopback"));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_SPI1, 1u, 1u));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_STATE");
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH2, "x"));
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_SPI2, 1u, 1u));
    stop();
}

/** @test AIEB-TC-0175
 *  @verifies AIEB-SW-REQ-0166 */
static void tc_0175_send_builds_word(void)
{
    uint32_t w = 0u;

    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0310u, 0xFFFFFu));   /* data masked to 19 bits */
    CU_ASSERT_EQUAL(fake_a429ip_tx_line(0u, 1u), 1u);
    CU_ASSERT_TRUE(fake_a429ip_line_pop(0u, &w));
    CU_ASSERT_EQUAL(a429_label(w), 0310u);
    CU_ASSERT_EQUAL(a429_sdi(w), 0u);
    CU_ASSERT_EQUAL(a429_data(w), 0x7FFFFu);
    CU_ASSERT_EQUAL(a429_ssm(w), 3u);
    CU_ASSERT_TRUE(a429_parity_ok(w));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_COUNT, 1u, 1u));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    for (uint32_t i = 0u; i < 32u; i++) {
        (void)BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL2, 1u, i);
    }
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL2, 1u, 99u));        /* FIFO full */
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_FULL");
    stop();
}

/** @test AIEB-TC-0176
 *  @verifies AIEB-SW-REQ-0167 */
static void tc_0176_send_msg(void)
{
    BFI_A429_Msg m = { 0205u, 2u, 0x1234u, 1u, false, 0u };
    uint32_t w = 0u;

    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_SendMsg(BFI_A429_TX_SPI3, &m));
    CU_ASSERT_TRUE(fake_hi3593_line_pop(&g_fx.spi[2], &w));
    CU_ASSERT_EQUAL(w, a429_make(0205u, 2u, 0x1234u, 1u));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_SendMsg(BFI_A429_TX_SPI3, NULL));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    stop();
}

/** @test AIEB-TC-0177
 *  @verifies AIEB-SW-REQ-0168 AIEB-SW-REQ-0169 */
static void tc_0177_receive_decodes(void)
{
    BFI_A429_Msg m;
    const uint32_t good = a429_make(0377u, 3u, 0x55555u, 2u);

    CU_ASSERT_TRUE_FATAL(start(NULL));
    fake_a429ip_rx_line(0u, good);
    fake_a429ip_rx_line(0u, good ^ 0x80000000u);              /* parity error, still delivered */
    aieb_hal_a429_pl_isr();
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &m));
    CU_ASSERT_EQUAL(m.word, good);
    CU_ASSERT_EQUAL(m.label, 0377u);
    CU_ASSERT_EQUAL(m.sdi, 3u);
    CU_ASSERT_EQUAL(m.data, 0x55555u);
    CU_ASSERT_EQUAL(m.ssm, 2u);
    CU_ASSERT_TRUE(m.parity_ok);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &m));
    CU_ASSERT_FALSE(m.parity_ok);
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &m));    /* empty: not an error */
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_OK");
    fake_hi3593_rx_line(&g_fx.spi[1], 1u, good);
    aieb_hal_a429_spi_rx_isr(1u, 1u);                         /* RxINT */
    CU_ASSERT_TRUE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_SPI2_2, &m));
    CU_ASSERT_EQUAL(m.word, good);
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, NULL));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_COUNT, &m));
    stop();
}

/** @test AIEB-TC-0178
 *  @verifies AIEB-SW-REQ-0169 AIEB-SW-REQ-0176 */
static void tc_0178_not_started(void)
{
    BFI_A429_Msg m;
    char line[8];
    BFI_A429_Msg out = { 1u, 0u, 0u, 0u, true, 0u };

    setup();
    CU_ASSERT_FALSE(BFI_AIEB_HAL_DeInit());
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 1u, 1u));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_STATE");
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_SendMsg(BFI_A429_TX_PL1, &out));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &m));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH2, "x"));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));
    s_con.tx_len = 0u;
    BFI_AIEB_HAL_PrintInventory();
    BFI_AIEB_HAL_PrintStatus();
    CU_ASSERT_EQUAL(s_con.tx_len, 0u);                        /* nothing printed */
}

/** @test AIEB-TC-0179
 *  @verifies AIEB-SW-REQ-0170 AIEB-SW-REQ-0177 */
static void tc_0179_rs422_send(void)
{
    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH3, "hello\r\n"));
    CU_ASSERT_EQUAL(g_fx.ser[1].tx_len, 7u);
    CU_ASSERT_EQUAL(memcmp(g_fx.ser[1].tx, "hello\r\n", 7u), 0);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_Printf(BFI_RS422_CH2, "n=%u x=%04X\r\n", 42u, 0xBEEFu));
    g_fx.ser[0].tx[g_fx.ser[0].tx_len] = 0u;
    CU_ASSERT_STRING_EQUAL((const char *)g_fx.ser[0].tx, "n=42 x=BEEF\r\n");
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH2, NULL));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_Printf(BFI_RS422_CH2, NULL));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    g_fx.ser[1].tx_capacity = g_fx.ser[1].tx_len;              /* buffer full: timeout */
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH3, "more"));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_TIMEOUT");
    stop();
}

/** @test AIEB-TC-0180
 *  @verifies AIEB-SW-REQ-0171 */
static void tc_0180_rs422_read_line(void)
{
    char line[8];
    char longline[BFI_AIEB_RS422_LINE_MAX + 40u];

    CU_ASSERT_TRUE_FATAL(start(NULL));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));
    mock_serial_inject_rx(&g_fx.ser[0], (const uint8_t *)"abc\r\nde", 7u);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));
    CU_ASSERT_STRING_EQUAL(line, "abc");
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));   /* "de" incomplete */
    mock_serial_inject_rx(&g_fx.ser[0], (const uint8_t *)"f\n\n123456789\r", 13u);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));
    CU_ASSERT_STRING_EQUAL(line, "def");
    CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line)));
    CU_ASSERT_STRING_EQUAL(line, "1234567");                  /* truncated to size - 1, empty line skipped */
    memset(longline, 'x', sizeof(longline));
    longline[sizeof(longline) - 1u] = '\n';
    mock_serial_inject_rx(&g_fx.ser[1], (const uint8_t *)longline, sizeof(longline));
    {
        char big[BFI_AIEB_RS422_LINE_MAX + 40u];
        CU_ASSERT_TRUE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH3, big, sizeof(big)));
        CU_ASSERT_EQUAL(strlen(big), BFI_AIEB_RS422_LINE_MAX - 1u);          /* internal buffer limit */
    }
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, NULL, 4u));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, 0u));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_COUNT, line, sizeof(line)));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_PARAM");
    stop();
    setup();
    g_fx.port.rs422[1] = NULL;                                 /* channel not fitted */
    CU_ASSERT_TRUE_FATAL(bfi_aieb_hal_start(&g_fx.port, &s_con_port, NULL));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH3, line, sizeof(line)));
    CU_ASSERT_STRING_EQUAL(BFI_AIEB_HAL_LastError(), "AIEB_ERR_STATE");
    stop();
}

/** @test AIEB-TC-0181
 *  @verifies AIEB-SW-REQ-0172 */
static void tc_0181_timer(void)
{
    BFI_AIEB_Timer t;
    uint32_t hits = 0u;

    stub_time_reset();
    stub_time_set_step(100u, 1u);                              /* 0.1 ms per io_time_ms() call */
    t = BFI_AIEB_HAL_TimerStart(10u);
    CU_ASSERT_TRUE(BFI_AIEB_HAL_TimerExpired(&t));              /* first call */
    for (uint32_t i = 0u; i < 1000u; i++) {                    /* 100 ms */
        hits += BFI_AIEB_HAL_TimerExpired(&t) ? 1u : 0u;
    }
    CU_ASSERT_TRUE(hits >= 9u && hits <= 10u);                  /* once per 10 ms */
    CU_ASSERT_FALSE(BFI_AIEB_HAL_TimerExpired(NULL));
}

/** @test AIEB-TC-0182
 *  @verifies AIEB-SW-REQ-0173 */
static void tc_0182_print_word(void)
{
    BFI_A429_Msg m = { 0310u, 1u, 0x12345u, 3u, true, 0xE48D1413u };

    setup();
    console_init(&s_con_port);
    BFI_AIEB_HAL_A429_Print("RX1", &m);
    m.parity_ok = false;
    BFI_AIEB_HAL_A429_Print("RX2", &m);
    BFI_AIEB_HAL_A429_Print(NULL, &m);
    BFI_AIEB_HAL_A429_Print("X", NULL);
    BFI_AIEB_HAL_Print("%s=%u\r\n", "n", 7u);
    CU_ASSERT_STRING_EQUAL(console_text(),
        "RX1 W=E48D1413 L=310 SDI=1 D=12345 SSM=3 P=ok\r\nRX2 W=E48D1413 L=310 SDI=1 D=12345 SSM=3 P=BAD\r\nn=7\r\n");
}

/** @test AIEB-TC-0183
 *  @verifies AIEB-SW-REQ-0175 AIEB-SW-REQ-0176 */
static void tc_0183_status_and_deinit(void)
{
    BFI_A429_Msg m;

    CU_ASSERT_TRUE_FATAL(start(NULL));
    (void)BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 1u, 1u);
    fake_a429ip_rx_line(1u, a429_make(2u, 0u, 2u, 0u));
    aieb_hal_a429_pl_isr();
    (void)BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL2, &m);
    (void)BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH2, "abcd");
    s_con.tx_len = 0u;
    BFI_AIEB_HAL_PrintStatus();
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "TX PL1: sent 1, fifo full 0, bus errors 0"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "RX PL2: received 1, lost 0, parity 0, frame 0, overflow 0, bus 0"));
    CU_ASSERT_PTR_NOT_NULL(strstr(console_text(), "RS422_2: sent 4 bytes, received 0 bytes"));
    CU_ASSERT_TRUE(BFI_AIEB_HAL_DeInit());
    CU_ASSERT_FALSE(aieb_hal_is_initialized());
    CU_ASSERT_FALSE(BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 1u, 1u));
    CU_ASSERT_FALSE(BFI_AIEB_HAL_DeInit());
    CU_ASSERT_TRUE(bfi_aieb_hal_start(&g_fx.port, &s_con_port, NULL));     /* restart after deinit */
    stop();
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0170 BFI default configuration", tc_0170_default_config },
    { "AIEB-TC-0171 BFI init opens every channel and prints the inventory", tc_0171_start_opens_everything },
    { "AIEB-TC-0172 BFI init with loopback and low speed", tc_0172_loopback_and_low_speed },
    { "AIEB-TC-0173 BFI init failures", tc_0173_start_failures },
    { "AIEB-TC-0174 BFI absent devices are skipped and reported", tc_0174_absent_devices },
    { "AIEB-TC-0175 BFI A429 send builds label/data words", tc_0175_send_builds_word },
    { "AIEB-TC-0176 BFI A429 send message fields", tc_0176_send_msg },
    { "AIEB-TC-0177 BFI A429 receive decodes words", tc_0177_receive_decodes },
    { "AIEB-TC-0178 BFI calls before init", tc_0178_not_started },
    { "AIEB-TC-0179 BFI RS-422 send and printf", tc_0179_rs422_send },
    { "AIEB-TC-0180 BFI RS-422 line reception", tc_0180_rs422_read_line },
    { "AIEB-TC-0181 BFI periodic timer", tc_0181_timer },
    { "AIEB-TC-0182 BFI word printing", tc_0182_print_word },
    { "AIEB-TC-0183 BFI status print and deinit", tc_0183_status_and_deinit },
};

void integration_register_bfi(void)
{
    (void)aieb_add_suite("bfi_aieb_hal", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
