/*
 * RS-422 beacon: sends a single line of text on a serial port at a fixed interval.
 *
 *   "RS422_2 TX #00042 t=12345 ms\r\n"
 *
 * Non-blocking: rs422_beacon_poll() is called frequently from the main loop; the line is sent
 * in pieces as far as the port accepts. If the next line is due before the previous one has
 * been sent, the new line is skipped and 'skipped' is incremented (slow port or full buffer).
 *
 * Uses io_serial_t only; it does not know which UART it drives.
 */
#ifndef RS422_BEACON_H
#define RS422_BEACON_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_serial.h"

#define RS422_BEACON_LINE_MAX  64u

typedef struct {
    const io_serial_t *port;
    const char *name;           /* name at the start of the line: "RS422_2" */
    uint32_t period_ms;
    uint32_t next_ms;           /* time of the next line */
    bool enabled;

    uint8_t line[RS422_BEACON_LINE_MAX];
    uint32_t len;               /* length of the pending line */
    uint32_t pos;               /* part already sent */

    /* counters for inspection in the debugger */
    uint32_t seq;               /* sequence number of the last line */
    uint32_t lines_sent;
    uint32_t bytes_sent;
    uint32_t skipped;
} rs422_beacon_t;

/* phase_ms: delay of the first line (so that two channels do not start together) */
void rs422_beacon_init(rs422_beacon_t *b, const io_serial_t *port, const char *name,
                       uint32_t period_ms, uint32_t now_ms, uint32_t phase_ms);
void rs422_beacon_poll(rs422_beacon_t *b, uint32_t now_ms);
void rs422_beacon_enable(rs422_beacon_t *b, bool on, uint32_t now_ms);

#endif /* RS422_BEACON_H */
