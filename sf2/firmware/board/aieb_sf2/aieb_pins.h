/*
 * MSS and fabric sources of the AIEB / kit signals.
 *
 * Source: libero/pins/aieb_sf2_pins.csv (single source of truth of the FPGA design). This file
 * is valid together with the FPGA design (bitstream); update it whenever the CSV changes.
 *
 * MSS GPIOs reach the pins through the fabric. Reset states are set in the FPGA design:
 *   GPIO 0-7   (LED)   : 1 -> LEDs off (active low)
 *   GPIO 8-15  (CS_N)  : 1 -> HI-3593s not selected
 *   GPIO 16-23 (MR)    : 0 -> HI-3593 reset not applied
 */
#ifndef AIEB_PINS_H
#define AIEB_PINS_H

/* For board.c and SF2-specific code only; applications and tests use board.h. */
#include "drivers/mss_gpio/mss_gpio.h"

/* ---- Kit LEDs (E1, F4, F3, G7, H7, J6, H6, H5), active low */
#define AIEB_LED_GPIO_FIRST     MSS_GPIO_0
#define AIEB_LED_COUNT          8u
#define AIEB_LED_MASK           0x000000FFu

/* ---- HI-3593 (ARINC 429) - PL SPI (CORESPI in the fabric, one bus per device) + GPIO
 * On the AIEB: P18 = 2-3 (PL SPI), P19 = 2-3 (switch enabled).
 *   #1: SCK Y19 (J1-15), MOSI Y18 (J1-13), MISO AA18 (J1-14)   CORESPI @ FIC_0 APB slot 2
 *   #2: SCK U15 (J1-26), MOSI V16 (J1-21), MISO U14  (J1-24)   CORESPI @ FIC_0 APB slot 3
 *   #3: SCK V13 (J1-30), MOSI V14 (J1-32), MISO Y15  (J1-31)   CORESPI @ FIC_0 APB slot 4
 * The CORESPI SS outputs are not connected to pins; the CS lines below are driven by software
 * through GPIO. MSS SPI_1 exists in the design but reaches no pin (MSS-internal loopback test
 * only). */
#define AIEB_A429_COUNT         3u
#define AIEB_A429_1_SPI_BASE    0x50002000u
#define AIEB_A429_2_SPI_BASE    0x50003000u
#define AIEB_A429_3_SPI_BASE    0x50004000u
#define AIEB_A429_1_CS_N        MSS_GPIO_8      /* AB17, J1-12 */
#define AIEB_A429_2_CS_N        MSS_GPIO_9      /* W16,  J1-19 */
#define AIEB_A429_3_CS_N        MSS_GPIO_10     /* W15,  J1-33 */
#define AIEB_A429_CS_N_MASK     0x00000700u
#define AIEB_A429_MR            MSS_GPIO_16     /* AA15, J1-3, active high */
#define AIEB_A429_MR_MASK       0x00010000u
#define AIEB_A429_IRQ_COMMON    MSS_GPIO_15     /* AB15, J1-1, spare */
#define AIEB_A429_1_R1INT       MSS_GPIO_17     /* AA17, J1-8  */
#define AIEB_A429_1_R2INT       MSS_GPIO_18     /* AB18, J1-7  */
#define AIEB_A429_2_R1INT       MSS_GPIO_19     /* Y17,  J1-18 */
#define AIEB_A429_2_R2INT       MSS_GPIO_20     /* W17,  J1-20 */
#define AIEB_A429_3_R1INT       MSS_GPIO_21     /* C22,  J1-25 */
#define AIEB_A429_3_R2INT       MSS_GPIO_22     /* B22,  J1-27 */
#define AIEB_A429_INT_MASK      0x007E8000u     /* GPIO 15, 17-22 */

/* All output GPIOs */
#define AIEB_GPIO_OUT_MASK      (AIEB_LED_MASK | AIEB_A429_CS_N_MASK | AIEB_A429_MR_MASK)

/* ---- RS-422 channels 2 and 3: CoreUARTapb in the fabric (FIC_0 APB)
 * RS422_2: TXD D1 (J1-55), RXD B1 (J1-56)   RS422_3: TXD D3 (J1-60), RXD D4 (J1-62) */
#define AIEB_RS422_2_BASE       0x50000000u     /* FIC_0 APB slot 0 */
#define AIEB_RS422_3_BASE       0x50001000u     /* FIC_0 APB slot 1 */
#define AIEB_FABRIC_PCLK_HZ     100000000u      /* CoreUARTapb / CORESPI / A429 IP clock (FIC_0, GL0) */

/* ---- ARINC 429 IP core in the fabric (FIC_0 APB slot 5) + HI-8596 / HI-8591
 *   TX1 -> HI-8596 #1: TX1IN E5 (J1-44), TX0IN D5 (J1-45), SLP E4 (J1-42)
 *   TX2 -> HI-8596 #2: TX1IN G6 (J1-38), TX0IN F5 (J1-37), SLP G5 (J1-36)
 *   RX1 <- HI-8591 #1: ROUTA C1 (J1-54), ROUTB A2 (J1-51)
 *   RX2 <- HI-8591 #2: ROUTA B3 (J1-50), ROUTB B2 (J1-49)
 * #1 / #2 follow the AIEB board (verified with the Ballard on 01.12.2026). The pin selection
 * document names these pins the other way round (its CH1 = HI-8596 / HI-8591 #2 on the board).
 * SLP follows the TX speed setting of the core (1 = 100 kbit/s). Interrupt: MSS_INT_F2M[4]. */
#define AIEB_A429IP_BASE        0x50005000u

#endif /* AIEB_PINS_H */
