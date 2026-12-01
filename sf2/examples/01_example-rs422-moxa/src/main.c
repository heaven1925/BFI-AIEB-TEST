/*
 * Example 01: RS-422 <-> MOXA (USB to RS-422 converter)
 *
 * Transmits continuously on both RS-422 channels (AIEB channels 2 and 3, CoreUARTapb in the
 * FPGA) and prints everything received to the console (MMUART_1, FlashPro5 COM port,
 * 115200 8N1).
 *
 *   TX: each channel sends one line every BEACON_PERIOD_MS:
 *         "RS422_2 TX #00042 t=12345 ms"   /   "RS422_3 TX #00042 t=12395 ms"
 *   RX: received bytes are split into lines and printed to the console:
 *         "[RS422_2 RX] hello"
 *       Non-printable bytes are shown as <0D>. Receiver errors are printed with "!".
 *   ECHO: every received byte is sent straight back on the same channel (enabled by default).
 *
 * Console keys:  t = beacon on/off   e = echo on/off   s = counters
 * LED0 heartbeat, LED1 / LED2 = data received on RS422_2 / RS422_3 within the last 200 ms.
 *
 * Debugger: add g_tx[], g_rx[] and g_echo[] to the Expressions view (counters); on_rx_line(),
 * which runs for every received line, is a convenient breakpoint location.
 *
 * The FPGA design is unchanged (aieb_top). RS-422 runs interrupt-driven (board_init default).
 */
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"
#include "rs422_beacon.h"
#include "rs422_echo.h"
#include "rs422_monitor.h"

#define EXAMPLE_BAUD        115200u   /* same on the MOXA side: 115200 8N1, no flow control */
#define BEACON_PERIOD_MS    500u
#define RX_IDLE_MS          50u       /* without a line terminator, end the line after this much silence */
#define RX_LED_HOLD_MS      200u
#define ECHO_DEFAULT        true

rs422_beacon_t g_tx[BOARD_RS422_COUNT];
rs422_monitor_t g_rx[BOARD_RS422_COUNT];
rs422_echo_t g_echo[BOARD_RS422_COUNT];

/* ---- RX raw bytes -> echo (same channel) */
static void on_rx_bytes(rs422_monitor_t *m, const uint8_t *data, uint32_t len)
{
    rs422_echo_feed((rs422_echo_t *)m->user, data, len);
}

/* ---- RX callbacks */
static void on_rx_line(rs422_monitor_t *m, const uint8_t *line, uint32_t len)
{
    console_printf("[%s RX] ", m->name);
    for (uint32_t i = 0; i < len; i++) {
        uint8_t c = line[i];
        if (c >= 0x20u && c < 0x7Fu) {
            console_putc((char)c);
        } else {
            console_printf("<%02X>", c);
        }
    }
    console_puts("\r\n");
}

static void on_rx_error(rs422_monitor_t *m, uint32_t errors)
{
    console_printf("[%s RX] ! receiver error:%s%s%s\r\n", m->name,
                   (errors & IO_SERIAL_ERR_PARITY) ? " parity" : "",
                   (errors & IO_SERIAL_ERR_FRAMING) ? " framing" : "",
                   (errors & IO_SERIAL_ERR_OVERRUN) ? " overrun" : "");
}

/* ---- console commands */
static void print_stats(void)
{
    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        console_printf("%s: TX %u lines / %u bytes (skipped %u) | RX %u lines / %u bytes, "
                       "errors P%u F%u O%u | echo %u bytes (dropped %u)\r\n",
                       g_tx[ch].name, g_tx[ch].lines_sent, g_tx[ch].bytes_sent, g_tx[ch].skipped,
                       g_rx[ch].lines, g_rx[ch].bytes,
                       g_rx[ch].err_parity, g_rx[ch].err_framing, g_rx[ch].err_overrun,
                       g_echo[ch].bytes, g_echo[ch].dropped);
    }
}

static void handle_console(uint32_t now)
{
    char c;

    if (!console_getc(&c)) {
        return;
    }
    if (c == 't') {
        bool on = !g_tx[0].enabled;
        for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
            rs422_beacon_enable(&g_tx[ch], on, now);
        }
        console_printf("-- beacon %s --\r\n", on ? "ON" : "OFF");
    } else if (c == 'e') {
        bool on = !g_echo[0].enabled;
        for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
            g_echo[ch].enabled = on;
        }
        console_printf("-- echo %s --\r\n", on ? "ON" : "OFF");
    } else if (c == 's') {
        print_stats();
    }
}

int main(void)
{
    board_init();

    uint32_t now = io_time_ms();
    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        board_rs422_t c = (board_rs422_t)ch;
        uint32_t actual = board_rs422_set_baud(c, EXAMPLE_BAUD);
        console_printf("%s: %u baud (actual %u), interrupt-driven\r\n", board_rs422_name(c), EXAMPLE_BAUD,
                       actual);
        /* Offset the two channels by half a period so the lines do not interleave on the MOXA */
        rs422_beacon_init(&g_tx[ch], board_rs422(c), board_rs422_name(c), BEACON_PERIOD_MS, now,
                          ch * (BEACON_PERIOD_MS / 2u));
        rs422_monitor_init(&g_rx[ch], board_rs422(c), board_rs422_name(c), RX_IDLE_MS,
                           on_rx_line, on_rx_error);
        rs422_echo_init(&g_echo[ch], board_rs422(c), ECHO_DEFAULT);
        rs422_monitor_set_bytes_cb(&g_rx[ch], on_rx_bytes, &g_echo[ch]);
    }
    console_printf("\r\nExample 01: RS-422 <-> MOXA. Beacon every %u ms, echo %s. Keys: t = beacon "
                   "on/off, e = echo on/off, s = counters\r\n", BEACON_PERIOD_MS,
                   ECHO_DEFAULT ? "on" : "off");

    for (;;) {
        now = io_time_ms();
        uint8_t leds = ((now / 500u) & 1u) ? 0x01u : 0x00u;

        for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
            rs422_beacon_poll(&g_tx[ch], now);
            rs422_monitor_poll(&g_rx[ch], now);
            if (g_rx[ch].bytes != 0u && (uint32_t)(now - g_rx[ch].last_rx_ms) < RX_LED_HOLD_MS) {
                leds |= (uint8_t)(0x02u << ch);
            }
        }
        board_leds(leds);
        handle_console(now);
    }
}
