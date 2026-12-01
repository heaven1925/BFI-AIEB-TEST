/**
 * @file main.c
 * @brief Example integrated: SPI ARINC 429 -> PL ARINC 429 gateway with an RS-422 report.
 *
 *   1. HI-3593 #1 sends label 205 every 100 ms (internal loopback -> its receiver 1).
 *   2. Every word received there is forwarded on the FPGA IP core TX1 as label 206.
 *   3. The IP core (internal loopback) receives it on RX1.
 *   4. Every second a report line is printed and sent on RS-422 channel 2; LED 0 blinks.
 * No wiring needed.
 */
#include "bfi_aieb_hal.h"

int main(void)
{
    BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();
    BFI_AIEB_Timer source_timer = BFI_AIEB_HAL_TimerStart(100u);
    BFI_AIEB_Timer report_timer = BFI_AIEB_HAL_TimerStart(1000u);
    BFI_A429_Msg msg;
    uint32_t sent = 0u;
    uint32_t forwarded = 0u;
    uint32_t arrived = 0u;

    cfg.a429_loopback = true;
    if (!BFI_AIEB_HAL_Init(&cfg)) {
        BFI_AIEB_HAL_Halt("initialisation failed");
    }
    BFI_AIEB_HAL_Print("Example integrated: SPI label 205 -> PL label 206, report on RS422_2\r\n");

    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&source_timer) && BFI_AIEB_HAL_A429_Send(BFI_A429_TX_SPI1, 0205u, sent)) {
            sent++;
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_SPI1_1, &msg) &&
            BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0206u, msg.data)) {
            forwarded++;
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &msg) && msg.label == 0206u && msg.parity_ok) {
            arrived++;
        }
        if (BFI_AIEB_HAL_TimerExpired(&report_timer)) {
            BFI_AIEB_HAL_LedToggle(0u);
            BFI_AIEB_HAL_Print("GW sent=%u forwarded=%u arrived=%u\r\n", sent, forwarded, arrived);
            (void)BFI_AIEB_HAL_RS422_Printf(BFI_RS422_CH2, "GW sent=%u forwarded=%u arrived=%u\r\n",
                                            sent, forwarded, arrived);
        }
    }
}
