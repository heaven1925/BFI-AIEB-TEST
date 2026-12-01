/**
 * @file aieb_hal_config.h
 * @brief Compile-time configuration of the AIEB HAL (capacities, limits, buffer sizes).
 *
 * Board-independent limits of the HAL. Board-specific values (addresses, pins, interrupt
 * numbers, clocks) are defined only in config/aieb_board_sf2.h and the generated FPGA map
 * config/generated/aieb_fpga_map.h. Every value may be overridden by defining it before this
 * header is included (for example with a compiler -D option).
 *
 * @requirement AIEB-SW-REQ-0092
 */
#ifndef AIEB_HAL_CONFIG_H
#define AIEB_HAL_CONFIG_H

/* ---- ARINC 429 over SPI (HI-3593): number of devices the HAL manages */
#ifndef AIEB_HAL_A429_SPI_DEVICES
#define AIEB_HAL_A429_SPI_DEVICES      3u
#endif

/* ---- ARINC 429 IP core (PL): channels the HAL manages */
#ifndef AIEB_HAL_A429_PL_TX
#define AIEB_HAL_A429_PL_TX            2u
#endif
#ifndef AIEB_HAL_A429_PL_RX
#define AIEB_HAL_A429_PL_RX            2u
#endif

/* Software receive queue per ARINC 429 receive channel, in words (power of 2). The HI-3593 FIFO
 * holds 32 words and the IP core RX FIFO 64 words; 128 gives > 4.6 ms of high-speed traffic
 * (36 us per word) between two calls of the application. */
#ifndef AIEB_HAL_A429_RXQ_WORDS
#define AIEB_HAL_A429_RXQ_WORDS        128u
#endif

/* ---- RS-422 */
#ifndef AIEB_HAL_RS422_CHANNELS
#define AIEB_HAL_RS422_CHANNELS        2u
#endif
/* Accepted baud range. Hardware-verified rates (baseline, 01.12.2026): 115200 and 921600. */
#ifndef AIEB_HAL_RS422_BAUD_MIN
#define AIEB_HAL_RS422_BAUD_MIN        1200u
#endif
#ifndef AIEB_HAL_RS422_BAUD_MAX
#define AIEB_HAL_RS422_BAUD_MAX        921600u
#endif

#endif /* AIEB_HAL_CONFIG_H */
