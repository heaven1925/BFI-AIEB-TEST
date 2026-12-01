/**
 * @file mock_serial.h
 * @brief io_serial_t mock with a bounded transmit buffer, an injectable receive buffer,
 *        injectable receiver errors and call counters.
 */
#ifndef MOCK_SERIAL_H
#define MOCK_SERIAL_H

#include <stddef.h>
#include <stdint.h>
#include "io/io_serial.h"

#define MOCK_SERIAL_BUF 2048u

typedef struct {
    uint8_t tx[MOCK_SERIAL_BUF];
    size_t tx_len;
    size_t tx_capacity;        /* total bytes the "hardware" accepts before it is full */
    size_t tx_per_call;        /* maximum bytes accepted per write call (0 = unlimited) */
    uint8_t rx[MOCK_SERIAL_BUF];
    size_t rx_len;
    size_t rx_pos;
    uint32_t errors;           /* returned (and cleared) by take_errors */
    uint32_t write_calls;
    uint32_t read_calls;
    uint32_t take_error_calls;
} mock_serial_t;

extern const io_serial_ops_t mock_serial_ops;

void mock_serial_init(mock_serial_t *m, io_serial_t *port);
void mock_serial_inject_rx(mock_serial_t *m, const uint8_t *data, size_t len);
void mock_serial_drain_tx(mock_serial_t *m);   /* "line" took the bytes: buffer empty again */

#endif /* MOCK_SERIAL_H */
