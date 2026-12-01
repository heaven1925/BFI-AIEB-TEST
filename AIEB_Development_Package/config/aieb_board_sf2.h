/**
 * @file aieb_board_sf2.h
 * @brief Board configuration: M2S090TS Security Eval Kit + AIEB, FPGA design aieb_top.
 *
 * The single authoritative place for board-specific values used by the SF2 port
 * (src/port/sf2). FPGA addresses and interrupt lines come from the generated map
 * (config/generated/aieb_fpga_map.h <- fpga/regmap/aieb_fpga_regmap.yaml); the pin assignment
 * comes from fpga/constraints/aieb_sf2_pins.csv. Changing the board means changing this file
 * (and the FPGA design), not the HAL.
 *
 * Hardware configuration of the AIEB: P18 = 2-3 (PL SPI), P19 = 2-3 (switch enabled).
 * @requirement AIEB-SW-REQ-0092
 */
#ifndef AIEB_BOARD_SF2_H
#define AIEB_BOARD_SF2_H

#include "aieb_fpga_map.h"

#define AIEB_BOARD_NAME              "M2S090TS-EVAL-KIT + AIEB (FPGA design aieb_top)"

/* ---- Clocks */
#define AIEB_BOARD_FABRIC_PCLK_HZ    AIEB_FPGA_PCLK_HZ   /* CoreUARTapb, CORESPI, A429 IP clock */

/* ---- Console: MMUART_1 = FlashPro5 USB serial channel D, 8N1 */
#define AIEB_BOARD_CONSOLE_BAUD      115200u

/* ---- Kit LEDs (E1, F4, F3, G7, H7, J6, H6, H5): MSS GPIO 0..7, active low */
#define AIEB_BOARD_LED_MASK          0x000000FFu

/* ---- HI-3593 #1..#3: one CORESPI per device (PL SPI, mode 0, 8 bit, 32-frame FIFO)
 *   #1: SCK Y19 (J1-15), MOSI Y18 (J1-13), MISO AA18 (J1-14), CS_N AB17 (J1-12)
 *   #2: SCK U15 (J1-26), MOSI V16 (J1-21), MISO U14  (J1-24), CS_N W16  (J1-19)
 *   #3: SCK V13 (J1-30), MOSI V14 (J1-32), MISO Y15  (J1-31), CS_N W15  (J1-33)
 * SCK = 100 MHz / 64 = 1.5625 MHz (baseline value, hardware-verified). */
#define AIEB_BOARD_A429_SPI_SCK_HZ   1562500u
#define AIEB_BOARD_A429_ACLK_DIV     0x04u      /* 4 MHz AIEB oscillator -> DS3593 Table 2 */
#define AIEB_BOARD_A429_1_CS_GPIO    8u
#define AIEB_BOARD_A429_2_CS_GPIO    9u
#define AIEB_BOARD_A429_3_CS_GPIO    10u
#define AIEB_BOARD_A429_CS_MASK      0x00000700u
#define AIEB_BOARD_A429_MR_GPIO      16u        /* AA15, J1-3, active high, shared */
#define AIEB_BOARD_A429_MR_MASK      0x00010000u
/* RxINT (R1INT, R2INT) of each device: AA17/AB18, Y17/W17, C22/B22 */
#define AIEB_BOARD_A429_1_R1INT_GPIO 17u
#define AIEB_BOARD_A429_1_R2INT_GPIO 18u
#define AIEB_BOARD_A429_2_R1INT_GPIO 19u
#define AIEB_BOARD_A429_2_R2INT_GPIO 20u
#define AIEB_BOARD_A429_3_R1INT_GPIO 21u
#define AIEB_BOARD_A429_3_R2INT_GPIO 22u
#define AIEB_BOARD_A429_INT_MASK     0x007E8000u  /* GPIO 15 (spare common IRQ), 17..22 */
#define AIEB_BOARD_GPIO_OUT_MASK     (AIEB_BOARD_LED_MASK | AIEB_BOARD_A429_CS_MASK | AIEB_BOARD_A429_MR_MASK)
/* Safe output states after reset: LEDs off (1), CS_N inactive (1), MR inactive (0) */
#define AIEB_BOARD_GPIO_OUT_INIT     (AIEB_BOARD_LED_MASK | AIEB_BOARD_A429_CS_MASK)

/* ---- ARINC 429 IP core: TX1/2 -> HI-8596 #1/#2, RX1/2 <- HI-8591 #1/#2 (physical wiring;
 * the pin selection document names #1 and #2 the other way round, verified 01.12.2026). */
#define AIEB_BOARD_A429_PL_BASE      AIEB_FPGA_A429_PL_BASE
#define AIEB_BOARD_A429_PL_IRQ       AIEB_FPGA_IRQ_A429_PL

/* ---- RS-422 channels 2 and 3: CoreUARTapb, interrupt-driven ring buffers */
#define AIEB_BOARD_RS422_2_BASE      AIEB_FPGA_RS422_2_UART_BASE
#define AIEB_BOARD_RS422_3_BASE      AIEB_FPGA_RS422_3_UART_BASE
#define AIEB_BOARD_RS422_DEFAULT_BAUD 115200u
#define AIEB_BOARD_RS422_RX_BUF      1024u      /* ~90 ms at 115200, ~11 ms at 921600 */
#define AIEB_BOARD_RS422_TX_BUF      512u

#endif /* AIEB_BOARD_SF2_H */
