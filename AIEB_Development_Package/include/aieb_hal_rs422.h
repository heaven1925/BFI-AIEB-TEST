/**
 * @file aieb_hal_rs422.h
 * @brief RS-422 interface of the AIEB HAL (module AIEB_HAL_RS422).
 *
 * The AIEB has two RS-422 channels (SN65HVD33 transceivers) driven by CoreUARTapb UARTs in the
 * FPGA: AIEB_RS422_CH2 and AIEB_RS422_CH3 (names of the AIEB schematic). Frame format 8N1.
 * Buffering and interrupts are provided by the port (src/port/sf2: interrupt-driven ring buffers,
 * 1024 bytes RX / 512 bytes TX per channel).
 *
 * All transfer functions are non-blocking except aieb_hal_rs422_write_all(), which waits at most
 * the given time. Threading: application thread only; not reentrant.
 */
#ifndef AIEB_HAL_RS422_H
#define AIEB_HAL_RS422_H

#include <stddef.h>
#include <stdint.h>
#include "aieb_hal_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief RS-422 channel identifiers.
 *  @requirement AIEB-SW-REQ-0100 */
typedef enum {
    AIEB_RS422_CH2 = 0,   /**< RS422_2: TXD D1 (J1-55), RXD B1 (J1-56) */
    AIEB_RS422_CH3 = 1,   /**< RS422_3: TXD D3 (J1-60), RXD D4 (J1-62) */
    AIEB_RS422_COUNT
} aieb_rs422_t;

/** @brief Receiver error flags returned by aieb_hal_rs422_get_errors(). */
#define AIEB_RS422_ERR_PARITY   0x01u
#define AIEB_RS422_ERR_OVERRUN  0x02u   /**< hardware FIFO or software buffer overflow */
#define AIEB_RS422_ERR_FRAMING  0x04u
#define AIEB_RS422_ERR_OTHER    0x80u

/** @brief Channel configuration. */
typedef struct {
    uint32_t baud;        /**< AIEB_HAL_RS422_BAUD_MIN .. AIEB_HAL_RS422_BAUD_MAX */
} aieb_rs422_config_t;

/** @brief Channel status and counters (since aieb_hal_rs422_open()). */
typedef struct {
    bool open;
    uint32_t baud_requested;
    uint32_t baud_actual;     /**< rate produced by the UART divider */
    uint32_t tx_bytes;        /**< bytes accepted for transmission */
    uint32_t rx_bytes;        /**< bytes returned by aieb_hal_rs422_read() */
} aieb_rs422_status_t;

/**
 * @brief Opens a channel: sets the baud rate, discards pending received bytes, clears errors.
 * @param ch           channel
 * @param cfg          configuration (baud rate)
 * @param actual_baud  optional (may be NULL): receives the baud rate produced by the divider
 * @retval AIEB_OK
 * @retval AIEB_ERR_PARAM    invalid channel, cfg NULL, baud outside the accepted range
 * @retval AIEB_ERR_STATE    not initialised or already open
 * @retval AIEB_ERR_DEVICE   channel not fitted, or the port cannot generate the baud rate
 * @requirement AIEB-SW-REQ-0101
 * @requirement AIEB-SW-REQ-0102
 * @requirement AIEB-SW-REQ-0103
 * @requirement AIEB-SW-REQ-0104
 * @requirement AIEB-SW-REQ-0105
 * @requirement AIEB-SW-REQ-0106
 * @requirement AIEB-SW-REQ-0116
 */
aieb_status_t aieb_hal_rs422_open(aieb_rs422_t ch, const aieb_rs422_config_t *cfg,
                                  uint32_t *actual_baud);

/**
 * @brief Closes a channel and discards pending received bytes.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0115
 */
aieb_status_t aieb_hal_rs422_close(aieb_rs422_t ch);

/**
 * @brief Queues up to len bytes for transmission (non-blocking).
 * @param ch       channel
 * @param data     bytes to send (may be NULL when len is 0)
 * @param len      number of bytes
 * @param written  receives the number of bytes accepted (0..len)
 * @retval AIEB_OK (also when fewer than len bytes were accepted), AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0107
 * @requirement AIEB-SW-REQ-0111
 * @requirement AIEB-SW-REQ-0113
 */
aieb_status_t aieb_hal_rs422_write(aieb_rs422_t ch, const uint8_t *data, size_t len,
                                   size_t *written);

/**
 * @brief Queues all len bytes, waiting at most timeout_ms for buffer space.
 * @retval AIEB_OK, AIEB_ERR_TIMEOUT (not all bytes queued), AIEB_ERR_PARAM, AIEB_ERR_STATE
 * Blocking: yes, bounded by timeout_ms.
 * @requirement AIEB-SW-REQ-0108
 */
aieb_status_t aieb_hal_rs422_write_all(aieb_rs422_t ch, const uint8_t *data, size_t len,
                                       uint32_t timeout_ms);

/**
 * @brief Takes up to len received bytes (non-blocking).
 * @param ch     channel
 * @param buf    destination buffer
 * @param len    buffer size in bytes (at least 1)
 * @param nread  receives the number of bytes copied (1..len on AIEB_OK)
 * @retval AIEB_OK, AIEB_ERR_EMPTY (nothing received), AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0109
 */
aieb_status_t aieb_hal_rs422_read(aieb_rs422_t ch, uint8_t *buf, size_t len, size_t *nread);

/**
 * @brief Returns and clears the receiver error flags (AIEB_RS422_ERR_*) accumulated since the
 *        previous call or since open.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0110
 */
aieb_status_t aieb_hal_rs422_get_errors(aieb_rs422_t ch, uint32_t *errors);

/**
 * @brief Discards every pending received byte and clears the error flags.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0105
 */
aieb_status_t aieb_hal_rs422_flush_rx(aieb_rs422_t ch);

/**
 * @brief Reads the status and counters of a channel (open or closed).
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE (not initialised)
 * @requirement AIEB-SW-REQ-0114
 */
aieb_status_t aieb_hal_rs422_get_status(aieb_rs422_t ch, aieb_rs422_status_t *st);

#ifdef __cplusplus
}
#endif

#endif /* AIEB_HAL_RS422_H */
