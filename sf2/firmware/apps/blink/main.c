/*
 * blink: smoke test of the toolchain, the board connection and the FPGA design (libero/).
 *
 * Every 500 ms:
 *   - g_blink_count is incremented (observable in the debugger),
 *   - the 8 kit LEDs show the low 8 bits of g_blink_count: LED0 toggles every 500 ms, LED1
 *     every 1 s ..., showing that every LED is driven individually,
 *   - a line is sent on MMUART_1 (console, 115200 8N1).
 *
 * The LEDs only light with the AIEB FPGA design loaded (MSS GPIO 0..7 -> fabric -> LED pins).
 */
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"

#define BLINK_PERIOD_MS  500u

volatile uint32_t g_blink_count;

int main(void)
{
    uint32_t last;

    board_init();
    console_puts("\r\n[MMUART1] BFI-AIEB SF2 blink started\r\n");

    last = io_time_ms();
    for (;;) {
        if ((uint32_t)(io_time_ms() - last) >= BLINK_PERIOD_MS) {
            last += BLINK_PERIOD_MS;
            g_blink_count++;
            board_leds((uint8_t)g_blink_count);
            console_printf("[MMUART1] blink %u  t=%u ms\r\n", g_blink_count, io_time_ms());
        }
    }
}
