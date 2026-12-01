/**
 * @file aieb_hal_types.h
 * @brief Common types of the AIEB HAL: status codes and version.
 *
 * Module: AIEB_HAL_Types / AIEB_HAL_Status.
 */
#ifndef AIEB_HAL_TYPES_H
#define AIEB_HAL_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Package version (Semantic Versioning). Must match the VERSION file (checked by CI). */
#define AIEB_HAL_VERSION_MAJOR  1
#define AIEB_HAL_VERSION_MINOR  1
#define AIEB_HAL_VERSION_PATCH  0
#define AIEB_HAL_VERSION_STRING "1.1.0"

/**
 * @brief Result of every HAL operation.
 *
 * AIEB_OK is zero; every error is negative.
 * @requirement AIEB-SW-REQ-0008
 */
typedef enum {
    AIEB_OK              =  0,  /**< Operation completed. */
    AIEB_ERR_PARAM       = -1,  /**< Invalid argument: NULL pointer, out-of-range value or channel identifier. */
    AIEB_ERR_STATE       = -2,  /**< HAL not initialised, or channel not open / already open. */
    AIEB_ERR_TIMEOUT     = -3,  /**< Operation did not complete within the given time. */
    AIEB_ERR_BUS         = -4,  /**< Bus (SPI) access failed. */
    AIEB_ERR_DEVICE      = -5,  /**< Device absent, not provided by the port, or unexpected response. */
    AIEB_ERR_UNSUPPORTED = -6,  /**< Feature not provided by the backend of this channel. */
    AIEB_ERR_FULL        = -7,  /**< Transmit FIFO full: nothing was queued. */
    AIEB_ERR_EMPTY       = -8   /**< No received data available. */
} aieb_status_t;

/**
 * @brief Returns a constant English name for a status code ("AIEB_OK", "AIEB_ERR_PARAM", ...).
 *
 * Unknown values return "AIEB_ERR_UNKNOWN". Never returns NULL. Reentrant, ISR safe.
 * @requirement AIEB-SW-REQ-0008
 */
const char *aieb_status_str(aieb_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* AIEB_HAL_TYPES_H */
