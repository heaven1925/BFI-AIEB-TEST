/*
 * aieb_test: AIEB arayuzlerinin (MSS SPI -> HI-3593, CoreUARTapb -> RS-422) dogrulama testleri.
 *
 * Acilista tum testler bir kez calisir; sonuc MMUART_1 konsoluna (115200 8N1) yazilir.
 * Konsoldan tekrar calistirma:  a = hepsi, s = SPI, h = HI-3593, r = RS-422
 * LED0 kalp atisi; LED7 yanik = son calistirmada hata var, LED6 yanik = hepsi gecti.
 */
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"
#include "test_plan.h"

volatile tk_summary_t g_last_summary;   /* debugger'dan izlemek icin */

static void run(test_plan_t plan)
{
    tk_summary_t s = test_plan_run(plan);

    tk_print_summary(&s);
    g_last_summary = s;
    console_puts("Tekrar: a=hepsi s=SPI h=HI-3593 r=RS-422\r\n");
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
            case 'r': run(PLAN_RS422); break;
            default:                   break;
            }
        }
    }
}
