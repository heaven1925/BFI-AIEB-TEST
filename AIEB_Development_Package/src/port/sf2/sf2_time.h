/*
 * SmartFusion2 time base: SysTick (1 ms interrupt) + microseconds from the SysTick counter.
 * Implements the functions declared in io_time.h.
 */
#ifndef SF2_TIME_H
#define SF2_TIME_H

#include "io/io_time.h"

/* Sets the vector table (VTOR), updates SystemCoreClock and starts SysTick. */
void sf2_time_init(void);

#endif /* SF2_TIME_H */
