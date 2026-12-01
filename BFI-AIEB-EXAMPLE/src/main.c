/**
 * @file main.c
 * @brief BFI-AIEB-EXAMPLE: every AIEB board function in one application.
 *
 *   demo_spi_a429.c   HI-3593 #1..#3       ARINC 429 over SPI
 *   demo_pl_a429.c    FPGA ARINC 429 IP core (HI-8596 / HI-8591)
 *   demo_rs422.c      RS-422 channels 2 and 3
 *
 * Each demo sends once per second and prints what it receives; every 5 seconds a SUMMARY line
 * per device / channel is printed. Kit LED 0 blinks once per second.
 *
 * APP_A429_LOOPBACK = 1 (default): ARINC 429 internal loopback, no wiring needed.
 *                     0: external ARINC 429 lines.
 * Console: MMUART_1 (FlashPro5 channel D), 115200 8N1; also kept in RAM for
 * scripts/hw_run.py --gdb-log.
 */
#include "bfi_aieb_hal.h"
#include "demos.h"

#define APP_NAME     "BFI-AIEB-EXAMPLE"
#define APP_VERSION  "0.3.0"

#ifndef APP_A429_LOOPBACK
#define APP_A429_LOOPBACK 1
#endif

int main(void)
{
    BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();
    BFI_AIEB_Timer one_second = BFI_AIEB_HAL_TimerStart(1000u);
    uint32_t seconds = 0u;

    cfg.a429_loopback = (APP_A429_LOOPBACK != 0);
    if (!BFI_AIEB_HAL_Init(&cfg)) {                  /* opens every channel, prints the inventory */
        BFI_AIEB_HAL_Halt("AIEB initialisation failed");
    }
    BFI_AIEB_HAL_Print("%s %s: HI-3593 x3, ARINC 429 IP core, RS-422 x2 (summary every 5 s)\r\n",
                       APP_NAME, APP_VERSION);

    for (;;) {
        Demo_SpiA429_Poll();
        Demo_PlA429_Poll();
        Demo_Rs422_Poll();

        if (BFI_AIEB_HAL_TimerExpired(&one_second)) {
            seconds++;
            BFI_AIEB_HAL_LedToggle(0u);
            if (seconds % 5u == 0u) {
                Demo_SpiA429_Report();
                Demo_PlA429_Report();
                Demo_Rs422_Report();
            }
        }
    }
}
