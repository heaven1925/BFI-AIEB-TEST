#include "stub_time.h"
#include "io/io_time.h"

static uint64_t s_now_us;
static uint32_t s_ms_step = 1000u;
static uint32_t s_us_step = 1u;
static uint32_t s_delay_calls;
static uint64_t s_delayed_us;

void stub_time_reset(void)
{
    s_now_us = 0u;
    s_ms_step = 1000u;
    s_us_step = 1u;
    s_delay_calls = 0u;
    s_delayed_us = 0u;
}

void stub_time_set_step(uint32_t ms_call_step_us, uint32_t us_call_step_us)
{
    s_ms_step = ms_call_step_us;
    s_us_step = us_call_step_us;
}

uint64_t stub_time_now_us(void) { return s_now_us; }
uint32_t stub_time_delay_calls(void) { return s_delay_calls; }
uint64_t stub_time_delayed_us(void) { return s_delayed_us; }

uint32_t io_time_ms(void)
{
    s_now_us += s_ms_step;
    return (uint32_t)(s_now_us / 1000u);
}

uint32_t io_time_us(void)
{
    s_now_us += s_us_step;
    return (uint32_t)s_now_us;
}

void io_delay_ms(uint32_t ms)
{
    s_delay_calls++;
    s_delayed_us += (uint64_t)ms * 1000u;
    s_now_us += (uint64_t)ms * 1000u;
}

void io_delay_us(uint32_t us)
{
    s_delay_calls++;
    s_delayed_us += us;
    s_now_us += us;
}
