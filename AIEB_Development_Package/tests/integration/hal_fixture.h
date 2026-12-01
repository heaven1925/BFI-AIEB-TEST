/**
 * @file hal_fixture.h
 * @brief Software integration fixture: the production HAL and drivers on top of the device
 *        models (3 x HI-3593, ARINC 429 IP core, 2 x serial ports, MR pin, time base).
 */
#ifndef HAL_FIXTURE_H
#define HAL_FIXTURE_H

#include <stdbool.h>
#include <stdint.h>
#include "aieb_hal.h"
#include "fake_a429ip.h"
#include "fake_hi3593.h"
#include "mock_pin.h"
#include "mock_serial.h"
#include "stub_time.h"

#define FX_MR_PIN  16u

typedef struct {
    fake_hi3593_t spi[AIEB_HAL_A429_SPI_DEVICES];
    io_pin_t mr;
    mock_serial_t ser[AIEB_HAL_RS422_CHANNELS];
    io_serial_t ser_port[AIEB_HAL_RS422_CHANNELS];
    aieb_hal_port_t port;

    /* recorded port hook activity */
    uint32_t spi_irq_calls;
    bool spi_irq_on[AIEB_HAL_A429_SPI_DEVICES][2];
    uint32_t pl_irq_calls;
    bool pl_irq_on;
    uint32_t baud_calls;
    uint32_t baud_last[AIEB_HAL_RS422_CHANNELS];
    bool baud_fail;                 /* rs422_set_baud returns 0 */
} hal_fx_t;

extern hal_fx_t g_fx;

/** Resets every model and fills g_fx.port (irq: provide the interrupt hooks). No HAL init. */
void fx_setup(bool irq);
/** fx_setup() + aieb_hal_init(); returns the init status. */
aieb_status_t fx_init(bool irq);
/** Deinitialises the HAL if it is initialised (test cleanup). */
void fx_teardown(void);
/** Number of HI-3593 transactions with op-code op since the last log clear. */
uint32_t fx_spi_ops(uint32_t dev, uint8_t op);

#endif /* HAL_FIXTURE_H */
