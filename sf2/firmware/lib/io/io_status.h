/*
 * Common return codes, used by every module under lib/.
 * Platform independent (the IO_ prefix avoids clashes with e.g. HAL_OK of the STM32 HAL).
 */
#ifndef IO_STATUS_H
#define IO_STATUS_H

#include <stdint.h>

typedef int32_t io_status_t;

#define IO_OK            ((io_status_t)0)
#define IO_ERR_PARAM     ((io_status_t)-1)   /* invalid argument */
#define IO_ERR_TIMEOUT   ((io_status_t)-2)   /* timeout */
#define IO_ERR_BUS       ((io_status_t)-3)   /* bus / peripheral error */
#define IO_ERR_DEVICE    ((io_status_t)-4)   /* device not responding / unexpected response */
#define IO_ERR_UNSUPPORTED ((io_status_t)-5) /* not available on this platform/hardware */

#endif /* IO_STATUS_H */
