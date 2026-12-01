/**
 * @file main.c
 * @brief Example spi_a429: ARINC 429 over SPI (HI-3593 #1).
 *
 * Sends label 310 with a counter every 500 ms and prints every received word.
 * EXAMPLE_INTERNAL_LOOPBACK = 1 (default): internal loopback, no wiring needed
 * (receiver 1 gets the word, receiver 2 its complement). 0: external ARINC 429 lines.
 */
#include "bfi_aieb_hal.h"

#ifndef EXAMPLE_INTERNAL_LOOPBACK
#define EXAMPLE_INTERNAL_LOOPBACK 1
#endif

int main(void)
{
    BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();
    BFI_AIEB_Timer send_timer = BFI_AIEB_HAL_TimerStart(500u);
    BFI_A429_Msg msg;
    uint32_t counter = 0u;

    cfg.a429_loopback = (EXAMPLE_INTERNAL_LOOPBACK != 0);
    if (!BFI_AIEB_HAL_Init(&cfg)) {
        BFI_AIEB_HAL_Halt("initialisation failed");
    }
    BFI_AIEB_HAL_Print("Example spi_a429: HI-3593 #1 sends label 310 every 500 ms\r\n");

    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&send_timer)) {
            if (BFI_AIEB_HAL_A429_Send(BFI_A429_TX_SPI1, 0310u, counter)) {
                BFI_AIEB_HAL_Print("TX  label 310 data %u\r\n", counter);
            }
            counter++;
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_SPI1_1, &msg)) {
            BFI_AIEB_HAL_A429_Print("RX1", &msg);
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_SPI1_2, &msg)) {
            BFI_AIEB_HAL_A429_Print("RX2", &msg);
        }
    }
}
