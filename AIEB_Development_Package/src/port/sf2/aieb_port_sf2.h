/**
 * @file aieb_port_sf2.h
 * @brief SmartFusion2 (M2S090 MSS, Cortex-M3) port of the AIEB HAL.
 *
 * Composition root of the platform: creates the PL SPI buses, GPIO pins and RS-422 UARTs from
 * config/aieb_board_sf2.h, installs the interrupt handlers and fills an aieb_hal_port_t for
 * aieb_hal_init(). Provides the io_time functions (SysTick time base).
 *
 * Interrupts handled here:
 *   FabricIrq0..3  RS-422 CH2/CH3 RX/TX (CoreUARTapb, src/port/sf2/sf2_coreuart.c)
 *   FabricIrq4     ARINC 429 IP core  -> aieb_hal_a429_pl_isr()
 *   GPIO17..22     HI-3593 RxINT      -> aieb_hal_a429_spi_rx_isr()
 */
#ifndef AIEB_PORT_SF2_H
#define AIEB_PORT_SF2_H

#include <stdint.h>
#include "aieb_hal_port.h"
#include "io/io_serial.h"

/**
 * @brief Initialises the platform and fills *port.
 *
 * Order: vector table + SysTick, GPIO safe states (LEDs off, CS_N = 1, MR = 0), console UART,
 * CORESPI x3, RS-422 UARTs (8N1, default baud, interrupt-driven). First call in main().
 */
void aieb_port_sf2_init(aieb_hal_port_t *port);

/** Console serial port (MMUART_1, FlashPro5 channel D, 115200 8N1). */
const io_serial_t *aieb_port_sf2_console(void);

/** Kit LEDs: bit i = 1 lights LED i. */
void aieb_port_sf2_leds(uint8_t on_mask);

#endif /* AIEB_PORT_SF2_H */
