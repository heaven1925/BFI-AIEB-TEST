/*
 * Ortak donus kodlari. lib/ altindaki tum moduller bunu kullanir.
 * Platformdan bagimsizdir (STM32 HAL'deki HAL_OK ile cakismamasi icin IO_ oneki).
 */
#ifndef IO_STATUS_H
#define IO_STATUS_H

#include <stdint.h>

typedef int32_t io_status_t;

#define IO_OK            ((io_status_t)0)
#define IO_ERR_PARAM     ((io_status_t)-1)   /* gecersiz arguman */
#define IO_ERR_TIMEOUT   ((io_status_t)-2)   /* zaman asimi */
#define IO_ERR_BUS       ((io_status_t)-3)   /* veri yolu / cevre birimi hatasi */
#define IO_ERR_DEVICE    ((io_status_t)-4)   /* cihaz yanit vermiyor / beklenmeyen yanit */
#define IO_ERR_UNSUPPORTED ((io_status_t)-5) /* bu platformda/donanimda yok */

#endif /* IO_STATUS_H */
