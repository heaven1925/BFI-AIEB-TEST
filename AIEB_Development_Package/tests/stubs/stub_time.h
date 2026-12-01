/**
 * @file stub_time.h
 * @brief Deterministic time base for host tests (implements include/io/io_time.h).
 *
 * The clock only moves when the code under test asks for the time or delays:
 *   io_time_ms()/io_time_us() advance the clock by a configurable step per call, so polling
 *   loops with a timeout always terminate; io_delay_ms()/io_delay_us() advance it by the delay.
 */
#ifndef STUB_TIME_H
#define STUB_TIME_H

#include <stdint.h>

void stub_time_reset(void);
/* Microseconds added by every io_time_ms()/io_time_us() call (default 1000 / 1). */
void stub_time_set_step(uint32_t ms_call_step_us, uint32_t us_call_step_us);
uint64_t stub_time_now_us(void);
uint32_t stub_time_delay_calls(void);
uint64_t stub_time_delayed_us(void);   /* total of all io_delay_* requests */

#endif /* STUB_TIME_H */
