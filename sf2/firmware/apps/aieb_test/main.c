/*
 * aieb_test: verification tests of the AIEB interfaces (PL SPI (CORESPI) -> HI-3593,
 * ARINC 429 IP core -> HI-8596 / HI-8591, CoreUARTapb -> RS-422).
 *
 * All tests run once at start-up; results are written to the MMUART_1 console (115200 8N1).
 * Re-run from the console:  a = all, s = SPI, h = HI-3593, i = ARINC 429 IP, r = RS-422
 * LED0 heartbeat; LED7 on = the last run had failures, LED6 on = all passed.
 */
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"
#include "test_plan.h"

volatile tk_summary_t g_last_summary;   /* for inspection from the debugger */

static void run(test_plan_t plan)
{
    tk_summary_t s = test_plan_run(plan);

    tk_print_summary(&s);
    g_last_summary = s;
    console_puts("Re-run: a=all s=SPI h=HI-3593 i=A429 IP r=RS-422\r\n");
}

int main(void)
{
    board_init();
    console_printf("\r\n\r\nBFI-AIEB SF2 test - %s\r\n", BOARD_NAME);

    run(PLAN_ALL);

    for (;;) {
        char c;
        uint8_t status = (g_last_summary.fail != 0u) ? 0x80u : 0x40u;

        board_leds((uint8_t)(status | (((io_time_ms() / 500u) & 1u) ? 0x01u : 0x00u)));
        if (console_getc(&c)) {
            switch (c) {
            case 'a': run(PLAN_ALL);   break;
            case 's': run(PLAN_SPI);   break;
            case 'h': run(PLAN_A429);  break;
            case 'i': run(PLAN_A429IP); break;
            case 'r': run(PLAN_RS422); break;
            default:                   break;
            }
        }
    }
}
