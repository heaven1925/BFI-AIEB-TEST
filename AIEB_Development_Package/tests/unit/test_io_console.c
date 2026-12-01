/**
 * @file test_io_console.c
 * @brief Unit tests of the io helpers (io_spi_dev_write_read, io_serial_write_all,
 *        io_serial_flush_rx) and of the console formatter (src/util/console).
 */
#include <stdarg.h>
#include <string.h>
#include "aieb_test_runner.h"
#include "console/console.h"
#include "console/console_tee.h"
#include "fake_hi3593.h"
#include "io/io_serial.h"
#include "io/io_spi.h"
#include "mock_serial.h"
#include "stub_time.h"
#include "unit_suites.h"

/* ---------------------------------------------------------------- SPI helper with a lock */
static uint32_t s_locks;
static uint32_t s_unlocks;
static uint32_t s_last_key;

static io_status_t ok_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    (void)ctx;
    (void)tx;
    if (rx != NULL) {
        memset(rx, 0xA5, len);
    }
    return IO_OK;
}

static io_status_t bad_transfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len)
{
    (void)ctx; (void)tx; (void)rx; (void)len;
    return IO_ERR_TIMEOUT;
}

static uint32_t lock(void *ctx) { (void)ctx; s_locks++; return 0x55u; }
static void unlock(void *ctx, uint32_t key) { (void)ctx; s_unlocks++; s_last_key = key; }

/** @test AIEB-TC-0080
 *  @verifies AIEB-LLR-0060 */
static void tc_0080_spi_write_read(void)
{
    static const io_spi_bus_ops_t ops = { ok_transfer, lock, unlock };
    static const io_spi_bus_ops_t bad = { bad_transfer, NULL, NULL };
    fake_hi3593_t f;                          /* only used for its CS pin model */
    io_spi_bus_t bus = { &ops, NULL };
    io_spi_bus_t bad_bus = { &bad, NULL };
    io_spi_dev_t dev;
    const uint8_t wr[2] = { 1u, 2u };
    uint8_t rd[3] = { 0u, 0u, 0u };

    fake_hi3593_init(&f, 3u);
    dev.bus = &bus;
    dev.cs_n = f.dev.cs_n;
    s_locks = 0u;
    s_unlocks = 0u;
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, wr, 2u, rd, 3u), IO_OK);
    CU_ASSERT_EQUAL(rd[2], 0xA5u);
    CU_ASSERT_EQUAL(s_locks, 1u);
    CU_ASSERT_EQUAL(s_unlocks, 1u);
    CU_ASSERT_EQUAL(s_last_key, 0x55u);
    CU_ASSERT_FALSE(f.cs_active);             /* CS released */
    CU_ASSERT_EQUAL(io_spi_dev_write_read(NULL, wr, 1u, NULL, 0u), IO_ERR_PARAM);
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, NULL, 1u, NULL, 0u), IO_ERR_PARAM);
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, wr, 1u, NULL, 1u), IO_ERR_PARAM);
    dev.bus = NULL;
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, wr, 1u, NULL, 0u), IO_ERR_PARAM);
    dev.bus = &bad_bus;
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, wr, 1u, rd, 1u), IO_ERR_TIMEOUT);
    CU_ASSERT_FALSE(f.cs_active);             /* CS released after an error, too */
    CU_ASSERT_EQUAL(io_spi_dev_write_read(&dev, NULL, 0u, NULL, 0u), IO_OK);
}

/** @test AIEB-TC-0081
 *  @verifies AIEB-LLR-0061 AIEB-LLR-0062 */
static void tc_0081_serial_helpers(void)
{
    mock_serial_t m;
    io_serial_t port;
    const uint8_t data[6] = { 1, 2, 3, 4, 5, 6 };

    stub_time_reset();
    mock_serial_init(&m, &port);
    m.tx_per_call = 2u;
    CU_ASSERT_EQUAL(io_serial_write_all(&port, data, 6u, 10u), IO_OK);
    CU_ASSERT_EQUAL(m.tx_len, 6u);
    CU_ASSERT_EQUAL(m.write_calls, 3u);
    m.tx_capacity = 7u;                        /* only one more byte fits */
    CU_ASSERT_EQUAL(io_serial_write_all(&port, data, 6u, 10u), IO_ERR_TIMEOUT);
    mock_serial_inject_rx(&m, data, 6u);
    m.errors = IO_SERIAL_ERR_FRAMING;
    io_serial_flush_rx(&port);
    CU_ASSERT_EQUAL(m.rx_pos, 6u);
    CU_ASSERT_EQUAL(m.errors, 0u);
}

/** @test AIEB-TC-0082
 *  @verifies AIEB-SW-REQ-0150 */
static void tc_0082_console_format(void)
{
    mock_serial_t m;
    io_serial_t port;
    char c = 0;
    const uint8_t hex[3] = { 0x01u, 0xABu, 0xFFu };

    stub_time_reset();
    mock_serial_init(&m, &port);
    console_init(&port);
    console_printf("a%db%uc%xd%Xe%cf%sg%%h%5di%-4u|%08X|%s|%q|%ld", -42, 42u, 0xabu, 0xABu, 'Z', "str",
                   7, 3u, 0x1234u, (const char *)NULL, (int32_t)9);
    m.tx[m.tx_len] = 0u;
    CU_ASSERT_STRING_EQUAL((const char *)m.tx,
                           "a-42b42cabdABeZfstrg%h    7i3   |00001234|(null)|%q|9");
    mock_serial_drain_tx(&m);
    console_printf("%d|%05d|%-5d|", (int32_t)0x80000000, -12, -3);
    m.tx[m.tx_len] = 0u;
    CU_ASSERT_STRING_EQUAL((const char *)m.tx, "-2147483648|-0012|-3   |");
    mock_serial_drain_tx(&m);
    console_puts("line\r\n");
    console_putc('!');
    console_hexdump(hex, 3u);
    console_printf("%12u", 1u);               /* width limited to 10 */
    console_printf("end%");                    /* dangling '%' */
    m.tx[m.tx_len] = 0u;
    CU_ASSERT_STRING_EQUAL((const char *)m.tx, "line\r\n!01 AB FF         1end");
    mock_serial_inject_rx(&m, (const uint8_t *)"k", 1u);
    CU_ASSERT_TRUE(console_getc(&c));
    CU_ASSERT_EQUAL(c, 'k');
    CU_ASSERT_FALSE(console_getc(&c));
    console_init(NULL);
    console_puts("dropped");                   /* no port: nothing written, no crash */
    CU_ASSERT_FALSE(console_getc(&c));
}

extern char g_aieb_console_log[];
extern volatile uint32_t g_aieb_console_log_len;
extern volatile uint32_t g_aieb_console_done;

/** @test AIEB-TC-0083
 *  @verifies AIEB-SW-REQ-0151 */
static void tc_0083_console_tee(void)
{
    mock_serial_t m;
    io_serial_t port;
    io_serial_t tee;
    static uint8_t chunk[MOCK_SERIAL_BUF];
    char c = 0;

    stub_time_reset();
    mock_serial_init(&m, &port);
    console_tee_init(&tee, &port);
    CU_ASSERT_EQUAL(g_aieb_console_log_len, 0u);
    CU_ASSERT_EQUAL(g_aieb_console_done, 0u);
    console_init(&tee);
    console_puts("tee test");
    CU_ASSERT_EQUAL(m.tx_len, 8u);                              /* forwarded to the port */
    CU_ASSERT_EQUAL(g_aieb_console_log_len, 8u);                 /* and copied to RAM */
    CU_ASSERT_EQUAL(memcmp(g_aieb_console_log, "tee test", 8u), 0);
    mock_serial_inject_rx(&m, (const uint8_t *)"x", 1u);
    CU_ASSERT_TRUE(console_getc(&c));                            /* reads come from the port */
    CU_ASSERT_EQUAL(c, 'x');
    m.errors = IO_SERIAL_ERR_PARITY;
    CU_ASSERT_EQUAL(io_serial_take_errors(&tee), IO_SERIAL_ERR_PARITY);
    memset(chunk, 'A', sizeof(chunk));
    for (uint32_t i = 0u; i < (AIEB_CONSOLE_TEE_BYTES / MOCK_SERIAL_BUF) + 1u; i++) {
        mock_serial_drain_tx(&m);                                /* the mock port holds 2 KB */
        (void)io_serial_write(&tee, chunk, sizeof(chunk));
    }
    CU_ASSERT_EQUAL(g_aieb_console_log_len, AIEB_CONSOLE_TEE_BYTES);   /* log stops when full */
    console_tee_mark_done();
    CU_ASSERT_EQUAL(g_aieb_console_done, 0xD0E0D0E0u);
    console_init(NULL);
}

static size_t fmt_to(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    size_t n;

    va_start(ap, fmt);
    n = console_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

/** @test AIEB-TC-0084
 *  @verifies AIEB-SW-REQ-0179 */
static void tc_0084_console_vsnprintf(void)
{
    mock_serial_t m;
    io_serial_t port;
    char buf[8];

    stub_time_reset();
    mock_serial_init(&m, &port);
    console_init(&port);
    CU_ASSERT_EQUAL(fmt_to(buf, sizeof(buf), "%u-%X", 12u, 0xABu), 5u);
    CU_ASSERT_STRING_EQUAL(buf, "12-AB");
    CU_ASSERT_EQUAL(fmt_to(buf, sizeof(buf), "%s", "0123456789"), 7u);    /* truncated, NUL-terminated */
    CU_ASSERT_STRING_EQUAL(buf, "0123456");
    CU_ASSERT_EQUAL(fmt_to(buf, 1u, "abc"), 0u);
    CU_ASSERT_STRING_EQUAL(buf, "");
    CU_ASSERT_EQUAL(fmt_to(NULL, 4u, "abc"), 0u);
    CU_ASSERT_EQUAL(fmt_to(buf, 0u, "abc"), 0u);
    CU_ASSERT_EQUAL(m.tx_len, 0u);                                 /* nothing went to the console */
    console_puts("ok");                                            /* console output restored */
    CU_ASSERT_EQUAL(m.tx_len, 2u);
    console_init(NULL);
}

static const aieb_test_case_t s_cases[] = {
    { "AIEB-TC-0080 SPI device transaction helper", tc_0080_spi_write_read },
    { "AIEB-TC-0081 serial write-all and flush helpers", tc_0081_serial_helpers },
    { "AIEB-TC-0082 console formatter", tc_0082_console_format },
    { "AIEB-TC-0083 console tee: console output copied to RAM", tc_0083_console_tee },
    { "AIEB-TC-0084 console formatting into a buffer", tc_0084_console_vsnprintf },
};

void unit_register_io_console(void)
{
    (void)aieb_add_suite("io_console", NULL, NULL, s_cases, AIEB_COUNT(s_cases));
}
