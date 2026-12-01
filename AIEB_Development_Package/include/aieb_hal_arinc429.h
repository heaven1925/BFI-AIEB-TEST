/**
 * @file aieb_hal_arinc429.h
 * @brief ARINC 429 transmit/receive interface of the AIEB HAL (module AIEB_HAL_ARINC429).
 *
 * One interface for both ARINC 429 implementations of the AIEB:
 *
 *   SPI backend (AIEB_HAL_ARINC429_SPI): three Holt HI-3593 transceivers on PL SPI buses.
 *       Each device has 1 transmitter and 2 receivers -> AIEB_A429_TX_SPIn, AIEB_A429_RX_SPIn_1/_2.
 *   PL backend  (AIEB_HAL_ARINC429_PL): the ARINC 429 IP core in the FPGA with HI-8596 line
 *       drivers and HI-8591 line receivers -> AIEB_A429_TX_PL1/2, AIEB_A429_RX_PL1/2.
 *       #1 / #2 follow the physical AIEB wiring (the pin selection document names them the
 *       other way round, see docs/design).
 *
 * Words are 32-bit wire-order words: uint32 bit (n-1) = ARINC bit n, the label in bits 7..0 in
 * transmission order. Build and parse them with aieb_a429_word.h (a429_make(), a429_label()...).
 *
 * Differences between the backends are reported, not hidden (aieb_hal_a429_get_device_info()):
 *   - parity_check on receive: PL drops the word and counts a parity error; SPI delivers the
 *     word with bit 32 replaced by an error flag (1 = parity error) and counts nothing.
 *   - label filter: PL only (SPI returns AIEB_ERR_UNSUPPORTED).
 *   - inter-word gap: PL configurable (4..255 bit times); SPI fixed at 4 bit times.
 *   - internal loopback: SPI per device (TX -> RX1 true, RX2 complemented); PL for the whole
 *     core (TXn -> RXn, line outputs held at NULL).
 *
 * Reception: words are moved from the device FIFO into a software queue of
 * AIEB_HAL_A429_RXQ_WORDS words per channel, by the interrupt entry points (when the port
 * provides interrupt control) or by aieb_hal_a429_receive() itself (polled mode).
 *
 * Threading: application thread + ISR entry points (aieb_hal_port.h). Not reentrant.
 */
#ifndef AIEB_HAL_ARINC429_H
#define AIEB_HAL_ARINC429_H

#include <stdbool.h>
#include <stdint.h>
#include "aieb_hal_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief ARINC 429 devices (configuration scope of loopback and device information).
 *  @requirement AIEB-SW-REQ-0010 */
typedef enum {
    AIEB_A429_DEV_SPI1 = 0,   /**< HI-3593 #1 */
    AIEB_A429_DEV_SPI2 = 1,   /**< HI-3593 #2 */
    AIEB_A429_DEV_SPI3 = 2,   /**< HI-3593 #3 */
    AIEB_A429_DEV_PL   = 3,   /**< ARINC 429 IP core (FPGA) */
    AIEB_A429_DEV_COUNT
} aieb_a429_device_t;

/** @brief Transmit channel identifiers.
 *  @requirement AIEB-SW-REQ-0010 */
typedef enum {
    AIEB_A429_TX_SPI1 = 0,    /**< HI-3593 #1 transmitter */
    AIEB_A429_TX_SPI2 = 1,    /**< HI-3593 #2 transmitter */
    AIEB_A429_TX_SPI3 = 2,    /**< HI-3593 #3 transmitter */
    AIEB_A429_TX_PL1  = 3,    /**< IP core TX1 -> HI-8596 #1 */
    AIEB_A429_TX_PL2  = 4,    /**< IP core TX2 -> HI-8596 #2 */
    AIEB_A429_TX_COUNT
} aieb_a429_tx_t;

/** @brief Receive channel identifiers.
 *  @requirement AIEB-SW-REQ-0011 */
typedef enum {
    AIEB_A429_RX_SPI1_1 = 0,  /**< HI-3593 #1 receiver 1 */
    AIEB_A429_RX_SPI1_2 = 1,  /**< HI-3593 #1 receiver 2 */
    AIEB_A429_RX_SPI2_1 = 2,  /**< HI-3593 #2 receiver 1 */
    AIEB_A429_RX_SPI2_2 = 3,  /**< HI-3593 #2 receiver 2 */
    AIEB_A429_RX_SPI3_1 = 4,  /**< HI-3593 #3 receiver 1 */
    AIEB_A429_RX_SPI3_2 = 5,  /**< HI-3593 #3 receiver 2 */
    AIEB_A429_RX_PL1    = 6,  /**< IP core RX1 <- HI-8591 #1 */
    AIEB_A429_RX_PL2    = 7,  /**< IP core RX2 <- HI-8591 #2 */
    AIEB_A429_RX_COUNT
} aieb_a429_rx_t;

/** @brief Bit rate. */
typedef enum {
    AIEB_A429_SPEED_HIGH = 0, /**< 100 kbit/s */
    AIEB_A429_SPEED_LOW  = 1  /**< 12.5 kbit/s */
} aieb_a429_speed_t;

/** @brief Transmit channel configuration. */
typedef struct {
    aieb_a429_speed_t speed;
    bool parity_generate;     /**< true: hardware replaces bit 32 with odd parity; false: word sent as given */
    uint8_t gap_bits;         /**< inter-word gap in bit times: 0 = default (4); PL 4..255; SPI 0 or 4 */
} aieb_a429_tx_config_t;

/** @brief Receive channel configuration. */
typedef struct {
    aieb_a429_speed_t speed;
    bool parity_check;        /**< hardware parity check; backend-specific result, see file header */
} aieb_a429_rx_config_t;

/** @brief Device presence and capabilities.
 *  @requirement AIEB-SW-REQ-0035 */
typedef struct {
    bool present;             /**< detected by aieb_hal_init() */
    uint32_t tx_channels;     /**< transmitters of the device managed by the HAL */
    uint32_t rx_channels;     /**< receivers of the device managed by the HAL */
    uint32_t tx_fifo_words;   /**< hardware transmit FIFO depth per channel */
    uint32_t rx_fifo_words;   /**< hardware receive FIFO depth per channel */
    bool label_filter;        /**< aieb_hal_a429_rx_set_label_filter() supported */
    bool gap_configurable;    /**< tx gap_bits other than 4 supported */
    bool parity_error_drops_word; /**< true: parity_check drops bad words; false: flags bit 32 */
    bool loopback_rx2_complemented; /**< true: in loopback receiver 2 gets the complemented word (SPI) */
    bool rx_interrupt;        /**< interrupt-driven reception (port provides interrupt control) */
} aieb_a429_device_info_t;

/** @brief Transmit channel status and counters (since aieb_hal_a429_tx_open()). */
typedef struct {
    bool open;
    bool idle;                /**< FIFO empty and transmitter idle (SPI: FIFO empty) */
    uint32_t sent;            /**< words accepted by aieb_hal_a429_transmit() */
    uint32_t fifo_full;       /**< words rejected with AIEB_ERR_FULL */
    uint32_t bus_errors;      /**< SPI access errors (always 0 on PL) */
} aieb_a429_tx_status_t;

/** @brief Receive channel status and counters (since open or the last flush). */
typedef struct {
    bool open;
    uint32_t queued;          /**< words waiting in the software queue */
    uint32_t received;        /**< words moved from the device into the queue */
    uint32_t dropped;         /**< words lost because the software queue was full */
    uint32_t hw_overflow;     /**< hardware FIFO overflow events (PL) */
    uint32_t parity_errors;   /**< words dropped by the parity check (PL) */
    uint32_t frame_errors;    /**< frame errors (PL) */
    uint32_t bus_errors;      /**< SPI access errors (SPI) */
} aieb_a429_rx_status_t;

/**
 * @brief Reports presence and capabilities of a device.
 * @retval AIEB_OK, AIEB_ERR_PARAM (invalid device, info NULL), AIEB_ERR_STATE (not initialised)
 * Non-blocking, no hardware access.
 * @requirement AIEB-SW-REQ-0035
 */
aieb_status_t aieb_hal_a429_get_device_info(aieb_a429_device_t dev, aieb_a429_device_info_t *info);

/**
 * @brief Opens (configures and enables) a transmit channel.
 *
 * SPI: writes TCR (TMODE = 1, RATE, TPARITY; SELFTEST kept) and verifies it by read-back.
 * PL : writes GAP and CTRL (EN, HS, PAR) and clears the transmit FIFO.
 * @retval AIEB_OK
 * @retval AIEB_ERR_PARAM        invalid channel, cfg NULL, invalid speed, gap_bits 1..3
 * @retval AIEB_ERR_STATE        not initialised or already open
 * @retval AIEB_ERR_DEVICE       device absent, or TCR read-back mismatch (SPI)
 * @retval AIEB_ERR_UNSUPPORTED  SPI with gap_bits other than 0 or 4
 * @retval AIEB_ERR_BUS          SPI transfer failed
 * Blocking: no (SPI: a few short transfers).
 * @requirement AIEB-SW-REQ-0012
 * @requirement AIEB-SW-REQ-0014
 * @requirement AIEB-SW-REQ-0015
 * @requirement AIEB-SW-REQ-0016
 * @requirement AIEB-SW-REQ-0017
 * @requirement AIEB-SW-REQ-0044
 * @requirement AIEB-SW-REQ-0045
 * @requirement AIEB-SW-REQ-0053
 * @requirement AIEB-SW-REQ-0072
 */
aieb_status_t aieb_hal_a429_tx_open(aieb_a429_tx_t tx, const aieb_a429_tx_config_t *cfg);

/**
 * @brief Closes a transmit channel. PL: the transmitter is disabled and its FIFO cleared (line
 *        at NULL). SPI: words already in the device FIFO are still transmitted.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE (not initialised or not open)
 * @requirement AIEB-SW-REQ-0038
 * @requirement AIEB-SW-REQ-0073
 */
aieb_status_t aieb_hal_a429_tx_close(aieb_a429_tx_t tx);

/**
 * @brief Queues one word for transmission (non-blocking).
 * @param tx    transmit channel
 * @param word  wire-order word; transmitted unchanged unless parity_generate is set.
 * @retval AIEB_OK          queued
 * @retval AIEB_ERR_FULL    transmit FIFO full, nothing queued (retry later)
 * @retval AIEB_ERR_PARAM   invalid channel
 * @retval AIEB_ERR_STATE   not initialised or not open
 * @retval AIEB_ERR_BUS     SPI transfer failed
 * Blocking: no. Not callable from an ISR.
 * @requirement AIEB-SW-REQ-0018
 * @requirement AIEB-SW-REQ-0019
 * @requirement AIEB-SW-REQ-0020
 * @requirement AIEB-SW-REQ-0021
 * @requirement AIEB-SW-REQ-0022
 * @requirement AIEB-SW-REQ-0056
 * @requirement AIEB-SW-REQ-0057
 */
aieb_status_t aieb_hal_a429_transmit(aieb_a429_tx_t tx, uint32_t word);

/**
 * @brief Reads the status and counters of a transmit channel (open or closed).
 * @retval AIEB_OK, AIEB_ERR_PARAM (invalid channel, st NULL), AIEB_ERR_STATE (not initialised)
 * @requirement AIEB-SW-REQ-0031
 */
aieb_status_t aieb_hal_a429_tx_get_status(aieb_a429_tx_t tx, aieb_a429_tx_status_t *st);

/**
 * @brief Opens (configures and enables) a receive channel and discards older words.
 *
 * SPI: writes the receiver's RxCR (RATE, PARITY; all labels) and verifies it by read-back,
 *      empties the device FIFO, enables RxINT if the port supports it.
 * PL : writes CTRL (EN, HS, PAR; label filter kept), clears the FIFO and error flags, enables
 *      the RX_DATA interrupt if the port supports it. The receiver accepts the first word after
 *      1.5 bit times of NULL on the line.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE, AIEB_ERR_DEVICE, AIEB_ERR_BUS
 * @requirement AIEB-SW-REQ-0013
 * @requirement AIEB-SW-REQ-0023
 * @requirement AIEB-SW-REQ-0036
 * @requirement AIEB-SW-REQ-0054
 * @requirement AIEB-SW-REQ-0055
 * @requirement AIEB-SW-REQ-0074
 */
aieb_status_t aieb_hal_a429_rx_open(aieb_a429_rx_t rx, const aieb_a429_rx_config_t *cfg);

/**
 * @brief Closes a receive channel: interrupt disabled, receiver disabled (PL), queue emptied.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0038
 * @requirement AIEB-SW-REQ-0039
 * @requirement AIEB-SW-REQ-0075
 */
aieb_status_t aieb_hal_a429_rx_close(aieb_a429_rx_t rx);

/**
 * @brief Takes the oldest received word (non-blocking).
 *
 * Polled mode (no interrupt control in the port): first moves the device FIFO into the queue.
 * @retval AIEB_OK          *word holds the word
 * @retval AIEB_ERR_EMPTY   no word available
 * @retval AIEB_ERR_PARAM   invalid channel or word NULL
 * @retval AIEB_ERR_STATE   not initialised or not open
 * Blocking: no. Not callable from an ISR.
 * @requirement AIEB-SW-REQ-0024
 * @requirement AIEB-SW-REQ-0025
 * @requirement AIEB-SW-REQ-0026
 * @requirement AIEB-SW-REQ-0027
 * @requirement AIEB-SW-REQ-0037
 */
aieb_status_t aieb_hal_a429_receive(aieb_a429_rx_t rx, uint32_t *word);

/**
 * @brief Reads the status and counters of a receive channel.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE (not initialised)
 * @requirement AIEB-SW-REQ-0030
 */
aieb_status_t aieb_hal_a429_rx_get_status(aieb_a429_rx_t rx, aieb_a429_rx_status_t *st);

/**
 * @brief Discards the queued words and resets the receive counters of an open channel.
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE
 * @requirement AIEB-SW-REQ-0032
 */
aieb_status_t aieb_hal_a429_rx_flush(aieb_a429_rx_t rx);

/**
 * @brief Sets the label filter of a PL receive channel.
 * @param rx      receive channel (AIEB_A429_RX_PL1 or AIEB_A429_RX_PL2)
 * @param labels  octal labels to accept (for example 0310); ignored when count is 0
 * @param count   number of labels; 0 disables the filter (all labels accepted)
 * @retval AIEB_OK, AIEB_ERR_PARAM (invalid channel, labels NULL with count > 0),
 *         AIEB_ERR_STATE, AIEB_ERR_UNSUPPORTED (SPI channel), AIEB_ERR_DEVICE
 * @requirement AIEB-SW-REQ-0040
 * @requirement AIEB-SW-REQ-0041
 * @requirement AIEB-SW-REQ-0042
 * @requirement AIEB-SW-REQ-0043
 */
aieb_status_t aieb_hal_a429_rx_set_label_filter(aieb_a429_rx_t rx, const uint8_t *labels,
                                                uint32_t count);

/**
 * @brief Enables or disables the internal loopback of a device.
 *
 * SPI: TCR.SELFTEST (transmitter -> receiver 1 true, receiver 2 complemented).
 * PL : CTRL.LOOPBACK for the whole core (TXn -> RXn, line outputs held at NULL).
 * @retval AIEB_OK, AIEB_ERR_PARAM, AIEB_ERR_STATE, AIEB_ERR_DEVICE, AIEB_ERR_BUS
 * @requirement AIEB-SW-REQ-0033
 * @requirement AIEB-SW-REQ-0034
 * @requirement AIEB-SW-REQ-0059
 * @requirement AIEB-SW-REQ-0079
 */
aieb_status_t aieb_hal_a429_set_loopback(aieb_a429_device_t dev, bool enable);

#ifdef __cplusplus
}
#endif

#endif /* AIEB_HAL_ARINC429_H */
