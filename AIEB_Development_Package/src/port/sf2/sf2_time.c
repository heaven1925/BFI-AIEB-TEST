#include "sf2/sf2_time.h"
#include "CMSIS/m2sxxx.h"
#include "CMSIS/system_m2sxxx.h"

/* Defined in the linker script: run-time address of the vector table
 * (0x20000000 for the eSRAM build, 0x00000000 for the eNVM build). */
extern uint32_t __vector_table_vma_base_address;

static volatile uint32_t s_ms;
static uint32_t s_ticks_per_us = 1u;

void SysTick_Handler(void);   /* overrides the weak vector of the startup file */

void SysTick_Handler(void)
{
    s_ms++;
}

void sf2_time_init(void)
{
    /* When running from eSRAM the vector table is at 0x20000000; without setting VTOR the
     * interrupts would go to the table of the old application in eNVM. */
    SCB->VTOR = (uint32_t)&__vector_table_vma_base_address;

    SystemCoreClockUpdate();
    s_ticks_per_us = SystemCoreClock / 1000000u;
    if (s_ticks_per_us == 0u) {
        s_ticks_per_us = 1u;
    }
    s_ms = 0u;
    (void)SysTick_Config(SystemCoreClock / 1000u);
}

uint32_t io_time_ms(void)
{
    return s_ms;
}

uint32_t io_time_us(void)
{
    uint32_t ms;
    uint32_t val;

    /* ms and the counter must belong to the same millisecond: re-read if an interrupt hit. */
    do {
        ms = s_ms;
        val = SysTick->VAL;
    } while (ms != s_ms);
    return ms * 1000u + (SysTick->LOAD - val) / s_ticks_per_us;
}

/* Waits at least ms milliseconds. (The baseline waited for ms SysTick increments, which can
 * return up to 1 ms early, e.g. after a few microseconds for io_delay_ms(1); found by the
 * hardware stress test AIEB-TC-0407, see docs/decisions.) */
/* @requirement AIEB-IF-REQ-0012 */
void io_delay_ms(uint32_t ms)
{
    while (ms-- != 0u) {
        io_delay_us(1000u);
    }
}

/* @requirement AIEB-IF-REQ-0012 */
void io_delay_us(uint32_t us)
{
    uint32_t start = io_time_us();

    while ((uint32_t)(io_time_us() - start) < us) {
    }
}
