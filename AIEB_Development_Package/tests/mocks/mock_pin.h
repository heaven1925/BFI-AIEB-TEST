/**
 * @file mock_pin.h
 * @brief io_pin_t mock: records every write (level + timestamp) and returns injectable inputs.
 */
#ifndef MOCK_PIN_H
#define MOCK_PIN_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_pin.h"

#define MOCK_PIN_COUNT   32u
#define MOCK_PIN_LOG     64u

typedef struct {
    uint32_t id;
    bool level;
    uint64_t t_us;
} mock_pin_event_t;

extern const io_pin_ops_t mock_pin_ops;

void mock_pin_reset(void);
void mock_pin_set_input(uint32_t id, bool level);
bool mock_pin_level(uint32_t id);
uint32_t mock_pin_writes(void);
const mock_pin_event_t *mock_pin_event(uint32_t i);

#define MOCK_PIN(n) { &mock_pin_ops, (void *)0, (uint32_t)(n) }

#endif /* MOCK_PIN_H */
