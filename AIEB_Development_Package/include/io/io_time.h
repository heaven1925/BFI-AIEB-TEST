/*
 * Time base. The platform (port/<platform>/) provides these functions; lib/ modules only call
 * them. The counters wrap at 32 bits: always compute durations as (now - start).
 */
#ifndef IO_TIME_H
#define IO_TIME_H

#include <stdint.h>

uint32_t io_time_ms(void);
uint32_t io_time_us(void);
/* Busy waits of AT LEAST the given time (the platform may return later, never earlier). */
void io_delay_ms(uint32_t ms);
void io_delay_us(uint32_t us);

#endif /* IO_TIME_H */
