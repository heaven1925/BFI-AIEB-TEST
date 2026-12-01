/**
 * @file aieb_hal_internal.h
 * @brief Private interfaces between the HAL modules (not installed, not for applications).
 *
 * The ARINC 429 front end (aieb_hal_arinc429.c) validates arguments, keeps the open state and
 * the transmit counters, and dispatches to one of two backends through aieb_a429_backend_t
 * (strategy): aieb_hal_arinc429_spi.c (HI-3593) and aieb_hal_arinc429_pl.c (IP core).
 * Backends own their device objects and receive queues.
 */
#ifndef AIEB_HAL_INTERNAL_H
#define AIEB_HAL_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>
#include "aieb_hal.h"
#include "io/io_status.h"

/** Port of the initialised HAL; NULL while uninitialised. */
const aieb_hal_port_t *aieb_hal_port(void);

/** Receive counters reported by a backend. */
typedef struct {
    uint32_t queued;
    uint32_t received;
    uint32_t dropped;
    uint32_t hw_overflow;
    uint32_t parity_errors;
    uint32_t frame_errors;
    uint32_t bus_errors;
} aieb_a429_rx_counters_t;

/**
 * @brief Backend operations (strategy). 'dev' is the backend's device index, 'ch' the channel
 * index inside that device. The front end guarantees valid indices, a present device and the
 * open state documented for each operation.
 */
typedef struct {
    /* Initialisation: detects and configures the devices. */
    void (*init)(const aieb_hal_port_t *port);
    void (*deinit)(void);
    void (*get_info)(uint32_t dev, aieb_a429_device_info_t *info);

    aieb_status_t (*tx_open)(uint32_t dev, uint32_t ch, const aieb_a429_tx_config_t *cfg);
    void (*tx_close)(uint32_t dev, uint32_t ch);
    /* AIEB_OK, AIEB_ERR_FULL or AIEB_ERR_BUS */
    aieb_status_t (*tx_write)(uint32_t dev, uint32_t ch, uint32_t word);
    bool (*tx_idle)(uint32_t dev, uint32_t ch);

    aieb_status_t (*rx_open)(uint32_t dev, uint32_t ch, const aieb_a429_rx_config_t *cfg);
    void (*rx_close)(uint32_t dev, uint32_t ch);
    /* Moves words into the queue when no interrupt does it (polled mode); else no effect. */
    void (*rx_poll)(uint32_t dev, uint32_t ch);
    bool (*rx_pop)(uint32_t dev, uint32_t ch, uint32_t *word);
    void (*rx_counters)(uint32_t dev, uint32_t ch, aieb_a429_rx_counters_t *c);
    void (*rx_flush)(uint32_t dev, uint32_t ch);
    aieb_status_t (*rx_label_filter)(uint32_t dev, uint32_t ch, const uint8_t *labels, uint32_t n);

    aieb_status_t (*loopback)(uint32_t dev, bool enable);
} aieb_a429_backend_t;

extern const aieb_a429_backend_t aieb_a429_spi_backend;
extern const aieb_a429_backend_t aieb_a429_pl_backend;

/* Module life cycle, called by aieb_hal_init() / aieb_hal_deinit(). */
void aieb_hal_a429_init(const aieb_hal_port_t *port);
void aieb_hal_a429_deinit(void);
void aieb_hal_rs422_init(void);
void aieb_hal_rs422_deinit(void);

#endif /* AIEB_HAL_INTERNAL_H */
