/**
 * @file aieb_hal.h
 * @brief AIEB HAL: public entry point (module AIEB_HAL).
 *
 * Includes every public module:
 *   aieb_hal_types.h     status codes, version          (AIEB_HAL_Types, AIEB_HAL_Status)
 *   aieb_hal_port.h      platform port interface        (AIEB_HAL_Port)
 *   aieb_hal_arinc429.h  ARINC 429 over SPI and PL      (AIEB_HAL_ARINC429, _SPI, _PL)
 *   aieb_hal_rs422.h     RS-422                         (AIEB_HAL_RS422)
 *   aieb_a429_word.h     ARINC 429 word helpers         (AIEB_HAL_ARINC429_Word)
 *
 * Typical use:
 * @code
 *   aieb_hal_port_t port;                  // filled by the platform port
 *   aieb_port_sf2_init(&port);             // SmartFusion2 + AIEB: src/port/sf2
 *   if (aieb_hal_init(&port) != AIEB_OK) { ... }
 *   aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &cfg);
 * @endcode
 *
 * Threading model: single application thread plus interrupt handlers. Public functions are not
 * reentrant and must not be called concurrently from several threads; only the functions
 * declared as ISR entry points in aieb_hal_port.h may run in interrupt context.
 */
#ifndef AIEB_HAL_H
#define AIEB_HAL_H

#include "aieb_hal_types.h"
#include "aieb_hal_port.h"
#include "aieb_hal_arinc429.h"
#include "aieb_hal_rs422.h"
#include "aieb_a429_word.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialises the HAL with the platform port.
 *
 * Sequence: validates the port; pulses the HI-3593 master reset (if provided); configures every
 * fitted HI-3593 (soft reset, ACLKDIV, TCR.TMODE = 1, receivers all labels, FLAGINT = 0) and
 * verifies it by read-back; detects the ARINC 429 IP core by its ID register and resets it
 * (all channels disabled, lines at NULL, interrupt disabled). Every channel starts closed.
 *
 * Devices that do not respond are marked absent (see aieb_hal_a429_get_device_info()); this is
 * not an error of the initialisation.
 *
 * @param port  platform description; must remain valid until aieb_hal_deinit().
 * @retval AIEB_OK          initialised
 * @retval AIEB_ERR_PARAM   port is NULL, or an RS-422 channel is fitted without rs422_set_baud
 * @retval AIEB_ERR_STATE   already initialised
 * @pre    The port's time base runs. Not called from an ISR.
 * @post   aieb_hal_is_initialized() returns true.
 * Blocking: yes, about 5 ms (HI-3593 master-reset pulse and recovery).
 * @requirement AIEB-SW-REQ-0001
 * @requirement AIEB-SW-REQ-0002
 * @requirement AIEB-SW-REQ-0003
 * @requirement AIEB-SW-REQ-0009
 */
aieb_status_t aieb_hal_init(const aieb_hal_port_t *port);

/**
 * @brief Closes every open channel, disables the HAL interrupts, resets the IP core and returns
 *        the HAL to the uninitialised state.
 * @retval AIEB_OK          deinitialised
 * @retval AIEB_ERR_STATE   not initialised
 * Blocking: no (bounded register accesses). Not callable from an ISR.
 * @requirement AIEB-SW-REQ-0005
 * @requirement AIEB-SW-REQ-0006
 */
aieb_status_t aieb_hal_deinit(void);

/**
 * @brief True between a successful aieb_hal_init() and aieb_hal_deinit().
 * @requirement AIEB-SW-REQ-0004
 */
bool aieb_hal_is_initialized(void);

/**
 * @brief Package version "MAJOR.MINOR.PATCH" (constant string).
 * @requirement AIEB-SW-REQ-0007
 */
const char *aieb_hal_version(void);

#ifdef __cplusplus
}
#endif

#endif /* AIEB_HAL_H */
