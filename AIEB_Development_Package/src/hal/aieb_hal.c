/**
 * @file aieb_hal.c
 * @brief AIEB HAL core: life cycle, version, status names (module AIEB_HAL).
 */
#include "aieb_hal_internal.h"

static const aieb_hal_port_t *s_port;     /* NULL while uninitialised */

const aieb_hal_port_t *aieb_hal_port(void)
{
    return s_port;
}

/** @requirement AIEB-SW-REQ-0009 */
static bool port_valid(const aieb_hal_port_t *port)
{
    for (uint32_t ch = 0u; ch < AIEB_HAL_RS422_CHANNELS; ch++) {
        if (port->rs422[ch] != NULL && port->rs422_set_baud == NULL) {
            return false;
        }
    }
    return true;
}

/**
 * @requirement AIEB-SW-REQ-0001
 * @requirement AIEB-SW-REQ-0002
 * @requirement AIEB-SW-REQ-0003
 */
aieb_status_t aieb_hal_init(const aieb_hal_port_t *port)
{
    if (port == NULL || !port_valid(port)) {
        return AIEB_ERR_PARAM;
    }
    if (s_port != NULL) {
        return AIEB_ERR_STATE;
    }
    aieb_hal_a429_init(port);
    aieb_hal_rs422_init();
    s_port = port;
    return AIEB_OK;
}

/**
 * @requirement AIEB-SW-REQ-0005
 * @requirement AIEB-SW-REQ-0006
 */
aieb_status_t aieb_hal_deinit(void)
{
    if (s_port == NULL) {
        return AIEB_ERR_STATE;
    }
    aieb_hal_rs422_deinit();
    aieb_hal_a429_deinit();
    s_port = NULL;
    return AIEB_OK;
}

/** @requirement AIEB-SW-REQ-0004 */
bool aieb_hal_is_initialized(void)
{
    return s_port != NULL;
}

/** @requirement AIEB-SW-REQ-0007 */
const char *aieb_hal_version(void)
{
    return AIEB_HAL_VERSION_STRING;
}

/** @requirement AIEB-SW-REQ-0008 */
const char *aieb_status_str(aieb_status_t status)
{
    switch (status) {
    case AIEB_OK:              return "AIEB_OK";
    case AIEB_ERR_PARAM:       return "AIEB_ERR_PARAM";
    case AIEB_ERR_STATE:       return "AIEB_ERR_STATE";
    case AIEB_ERR_TIMEOUT:     return "AIEB_ERR_TIMEOUT";
    case AIEB_ERR_BUS:         return "AIEB_ERR_BUS";
    case AIEB_ERR_DEVICE:      return "AIEB_ERR_DEVICE";
    case AIEB_ERR_UNSUPPORTED: return "AIEB_ERR_UNSUPPORTED";
    case AIEB_ERR_FULL:        return "AIEB_ERR_FULL";
    case AIEB_ERR_EMPTY:       return "AIEB_ERR_EMPTY";
    default:                   return "AIEB_ERR_UNKNOWN";
    }
}
