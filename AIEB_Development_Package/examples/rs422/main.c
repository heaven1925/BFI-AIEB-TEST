/**
 * @file main.c
 * @brief Example rs422: both AIEB RS-422 channels (115200 8N1).
 *
 * Sends "hello from RS422_x" every second on each channel and prints every received line.
 * Wiring: an RS-422 partner (for example a USB-RS422 adapter) or a CH2 <-> CH3 cross cable.
 */
#include "bfi_aieb_hal.h"

int main(void)
{
    BFI_AIEB_Timer send_timer = BFI_AIEB_HAL_TimerStart(1000u);
    char line[64];

    if (!BFI_AIEB_HAL_Init(NULL)) {                 /* default configuration: 115200 baud */
        BFI_AIEB_HAL_Halt("initialisation failed");
    }
    BFI_AIEB_HAL_Print("Example rs422: a line every second on RS422_2 and RS422_3\r\n");

    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&send_timer)) {
            (void)BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH2, "hello from RS422_2\r\n");
            (void)BFI_AIEB_HAL_RS422_Send(BFI_RS422_CH3, "hello from RS422_3\r\n");
        }
        if (BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line))) {
            BFI_AIEB_HAL_Print("[RS422_2 RX] %s\r\n", line);
        }
        if (BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH3, line, sizeof(line))) {
            BFI_AIEB_HAL_Print("[RS422_3 RX] %s\r\n", line);
        }
    }
}
