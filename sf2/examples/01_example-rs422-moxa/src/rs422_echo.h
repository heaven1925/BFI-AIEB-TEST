/*
 * RS-422 echo: sends received bytes back on the same port.
 *
 * rs422_echo_feed() is called with every received chunk (in this example from the raw-byte
 * callback of rs422_monitor). Non-blocking: if the port's TX buffer does not accept them, the
 * remaining bytes are discarded and 'dropped' is incremented. If the peer transmits
 * continuously at full line rate, the TX capacity is exceeded (the beacon uses the same line)
 * and dropped bytes are expected.
 *
 * Uses io_serial_t only.
 */
#ifndef RS422_ECHO_H
#define RS422_ECHO_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_serial.h"

typedef struct {
    const io_serial_t *port;
    bool enabled;

    /* counters for inspection in the debugger */
    uint32_t bytes;      /* bytes echoed */
    uint32_t dropped;    /* discarded because the TX buffer was full */
} rs422_echo_t;

void rs422_echo_init(rs422_echo_t *e, const io_serial_t *port, bool enabled);
void rs422_echo_feed(rs422_echo_t *e, const uint8_t *data, uint32_t len);

#endif /* RS422_ECHO_H */
