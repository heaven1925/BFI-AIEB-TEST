/**
 * @file bfi_aieb_hal_internal.h
 * @brief Private start function of BFI_AIEB_HAL (portable part, host-testable). The platform
 *        binding (bfi_aieb_hal_sf2.c) creates the port and the console and calls it.
 */
#ifndef BFI_AIEB_HAL_INTERNAL_H
#define BFI_AIEB_HAL_INTERNAL_H

#include <stdbool.h>
#include "aieb_hal_port.h"
#include "bfi_aieb_hal.h"
#include "io/io_serial.h"

/** Starts the console on 'console', initialises the HAL with 'port' and opens the channels. */
bool bfi_aieb_hal_start(const aieb_hal_port_t *port, const io_serial_t *console, const BFI_AIEB_Config *cfg);

/** Line buffer of BFI_AIEB_HAL_RS422_ReadLine() per channel (characters + NUL). */
#define BFI_AIEB_RS422_LINE_MAX 128u

#endif /* BFI_AIEB_HAL_INTERNAL_H */
