/**
 * @file main.c
 * @brief Example pl_a429: ARINC 429 IP core in the FPGA (HI-8596 / HI-8591).
 *
 * TX1 sends label 201 and TX2 label 221 every 200 ms; every received word is printed.
 * EXAMPLE_INTERNAL_LOOPBACK = 1 (default): internal loopback, no wiring needed.
 * EXAMPLE_INTERNAL_LOOPBACK = 0 and EXAMPLE_ECHO = 1: external lines; every received word that is
 * not one of our own labels is sent back (used with a Ballard USB 429, see GUIDE 8.3).
 */
#include "bfi_aieb_hal.h"

#ifndef EXAMPLE_INTERNAL_LOOPBACK
#define EXAMPLE_INTERNAL_LOOPBACK 1
#endif
#ifndef EXAMPLE_ECHO
#define EXAMPLE_ECHO 0
#endif

#define LABEL_TX1 0201u
#define LABEL_TX2 0221u

static void receive(BFI_A429_Rx rx, BFI_A429_Tx echo_tx, const char *tag)
{
    BFI_A429_Msg msg;

    while (BFI_AIEB_HAL_A429_Receive(rx, &msg)) {
        BFI_AIEB_HAL_A429_Print(tag, &msg);
        if (EXAMPLE_ECHO != 0 && msg.label != LABEL_TX1 && msg.label != LABEL_TX2) {
            (void)BFI_AIEB_HAL_A429_SendMsg(echo_tx, &msg);
        }
    }
}

int main(void)
{
    BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();
    BFI_AIEB_Timer send_timer = BFI_AIEB_HAL_TimerStart(200u);
    BFI_AIEB_Timer status_timer = BFI_AIEB_HAL_TimerStart(10000u);
    uint32_t counter = 0u;

    cfg.a429_loopback = (EXAMPLE_INTERNAL_LOOPBACK != 0);
    if (!BFI_AIEB_HAL_Init(&cfg)) {
        BFI_AIEB_HAL_Halt("initialisation failed");
    }
    BFI_AIEB_HAL_Print("Example pl_a429: TX1 label 201, TX2 label 221 every 200 ms, echo %s\r\n",
                       EXAMPLE_ECHO ? "on" : "off");

    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&send_timer)) {
            (void)BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, LABEL_TX1, counter);
            (void)BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL2, LABEL_TX2, counter);
            counter++;
        }
        receive(BFI_A429_RX_PL1, BFI_A429_TX_PL1, "RX1");
        receive(BFI_A429_RX_PL2, BFI_A429_TX_PL2, "RX2");
        if (BFI_AIEB_HAL_TimerExpired(&status_timer)) {
            BFI_AIEB_HAL_PrintStatus();
        }
    }
}
