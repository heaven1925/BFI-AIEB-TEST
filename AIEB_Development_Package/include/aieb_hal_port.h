/**
 * @file aieb_hal_port.h
 * @brief Platform port interface of the AIEB HAL (dependency inversion).
 *
 * The HAL contains no MCU-, FPGA- or pin-specific code. The platform (the "port", for example
 * src/port/sf2 for the SmartFusion2 MSS) creates the bus, pin and serial objects of the io_*
 * interfaces and passes them to aieb_hal_init() in an aieb_hal_port_t. The port also forwards
 * the hardware interrupts to the HAL interrupt entry points declared at the end of this file.
 *
 * A NULL entry (or base address 0) means "not fitted on this board": opening such a channel
 * returns AIEB_ERR_DEVICE.
 *
 * The time base (io_time_ms, io_time_us, io_delay_ms, io_delay_us; include/io/io_time.h) is
 * provided by the port at link time.
 */
#ifndef AIEB_HAL_PORT_H
#define AIEB_HAL_PORT_H

#include <stdbool.h>
#include <stdint.h>
#include "aieb_hal_config.h"
#include "io/io_pin.h"
#include "io/io_serial.h"
#include "io/io_spi.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Everything the HAL needs from the platform. Must stay valid until aieb_hal_deinit().
 * @requirement AIEB-IF-REQ-0001
 */
typedef struct aieb_hal_port {
    /* ---- ARINC 429 over SPI (Holt HI-3593: 1 transmitter + 2 receivers per device) */
    /** SPI device (bus + chip select) of HI-3593 number n+1 (index n); NULL: not fitted. */
    const io_spi_dev_t *a429_spi_dev[AIEB_HAL_A429_SPI_DEVICES];
    /** Shared master-reset output (MR, active high); NULL: no hardware reset. */
    const io_pin_t *a429_spi_master_reset;
    /** ACLKDIV value matching the board oscillator (AIEB, 4 MHz: 0x04). */
    uint8_t a429_spi_aclk_div;
    /** Enables (true) or disables the receive interrupt (RxINT) of one receiver
     *  (device 0..2, receiver 0..1). NULL: polled reception. */
    void (*a429_spi_rx_irq_enable)(uint32_t device, uint32_t receiver, bool enable);

    /* ---- ARINC 429 IP core in the FPGA (PL) */
    /** Base address of the IP core APB window; 0: not fitted. */
    uintptr_t a429_pl_base;
    /** Enables (true) or disables the IP core interrupt line in the interrupt controller.
     *  NULL: polled reception. */
    void (*a429_pl_irq_enable)(bool enable);

    /* ---- RS-422 */
    /** Serial port of RS-422 channel n; NULL: not fitted. */
    const io_serial_t *rs422[AIEB_HAL_RS422_CHANNELS];
    /** Sets the baud rate of channel n; returns the actual baud rate, 0 if not possible.
     *  Required when at least one RS-422 channel is fitted. */
    uint32_t (*rs422_set_baud)(uint32_t channel, uint32_t baud);
} aieb_hal_port_t;

/**
 * @brief HI-3593 receive interrupt entry point. The port calls it from the RxINT interrupt
 *        handler of (device, receiver). Moves the device FIFO into the receive queue.
 *
 * ISR context only (or polled context with the interrupt disabled). Non-blocking: at most
 * 32 words (one device FIFO) are read. Ignores invalid indices and closed channels.
 * @requirement AIEB-SW-REQ-0060
 * @requirement AIEB-SW-REQ-0141
 */
void aieb_hal_a429_spi_rx_isr(uint32_t device, uint32_t receiver);

/**
 * @brief ARINC 429 IP core interrupt entry point. The port calls it from the core's interrupt
 *        handler. Moves the hardware FIFOs of the open receivers into their receive queues.
 *
 * ISR context. Non-blocking: bounded by the hardware FIFO depth.
 * @requirement AIEB-SW-REQ-0078
 * @requirement AIEB-SW-REQ-0141
 */
void aieb_hal_a429_pl_isr(void);

#ifdef __cplusplus
}
#endif

#endif /* AIEB_HAL_PORT_H */
