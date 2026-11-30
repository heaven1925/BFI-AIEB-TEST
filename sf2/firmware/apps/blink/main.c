/*
 * blink: arac zinciri, kart baglantisi ve FPGA tasarimi (libero/) denemesi.
 *
 * Her 500 ms'de bir:
 *   - g_blink_count artar (debugger'da izlenebilir),
 *   - 8 kit LED'i g_blink_count'un alt 8 bitini gosterir: LED0 her 500 ms'de, LED1 her 1 s'de ...
 *     degisir; boylece her LED'in ayri ayri suruldugu gorulur,
 *   - MMUART_1 (konsol) uzerinden bir satir gonderilir (115200 8N1).
 *
 * LED'ler yalnizca AIEB FPGA tasarimi yukluyken yanar (MSS GPIO 0..7 -> fabric -> LED pinleri).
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
    console_puts("\r\n[MMUART1] BFI-AIEB SF2 blink basladi\r\n");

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
