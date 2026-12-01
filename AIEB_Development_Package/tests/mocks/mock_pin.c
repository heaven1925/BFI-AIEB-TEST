#include "mock_pin.h"
#include <stddef.h>
#include "stub_time.h"

static bool s_level[MOCK_PIN_COUNT];
static mock_pin_event_t s_log[MOCK_PIN_LOG];
static uint32_t s_writes;

static void pin_write(void *ctx, uint32_t id, bool level)
{
    (void)ctx;
    if (id < MOCK_PIN_COUNT) {
        s_level[id] = level;
    }
    if (s_writes < MOCK_PIN_LOG) {
        s_log[s_writes] = (mock_pin_event_t){ id, level, stub_time_now_us() };
    }
    s_writes++;
}

static bool pin_read(void *ctx, uint32_t id)
{
    (void)ctx;
    return (id < MOCK_PIN_COUNT) ? s_level[id] : false;
}

const io_pin_ops_t mock_pin_ops = { pin_write, pin_read };

void mock_pin_reset(void)
{
    for (uint32_t i = 0u; i < MOCK_PIN_COUNT; i++) {
        s_level[i] = false;
    }
    s_writes = 0u;
}

void mock_pin_set_input(uint32_t id, bool level)
{
    if (id < MOCK_PIN_COUNT) {
        s_level[id] = level;
    }
}

bool mock_pin_level(uint32_t id)
{
    return (id < MOCK_PIN_COUNT) ? s_level[id] : false;
}

uint32_t mock_pin_writes(void)
{
    return s_writes;
}

const mock_pin_event_t *mock_pin_event(uint32_t i)
{
    return (i < s_writes && i < MOCK_PIN_LOG) ? &s_log[i] : NULL;
}
