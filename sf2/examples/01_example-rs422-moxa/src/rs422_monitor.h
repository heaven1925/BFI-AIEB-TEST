/*
 * RS-422 receive monitor: splits the bytes received on a serial port into lines and reports
 * each line through a callback (printed to the console in this example).
 *
 * End of line: CR or LF, a full buffer (RS422_MONITOR_LINE_MAX) or no new byte for idle_ms
 * (for terminals that send no line terminator). Consecutive CR/LF do not create empty lines.
 * Receiver errors (parity, framing, overrun) are counted and reported through a separate
 * callback.
 *
 * Non-blocking; uses io_serial_t only.
 */
#ifndef RS422_MONITOR_H
#define RS422_MONITOR_H

#include <stdint.h>
#include "io/io_serial.h"

#define RS422_MONITOR_LINE_MAX  80u

typedef struct rs422_monitor rs422_monitor_t;

/* Line complete: line[0..len) (terminating CR/LF not included) */
typedef void (*rs422_line_cb_t)(rs422_monitor_t *m, const uint8_t *line, uint32_t len);
/* Receiver error: errors = IO_SERIAL_ERR_* mask */
typedef void (*rs422_error_cb_t)(rs422_monitor_t *m, uint32_t errors);
/* Raw bytes: every chunk read from the port, before line splitting (for example for echo) */
typedef void (*rs422_bytes_cb_t)(rs422_monitor_t *m, const uint8_t *data, uint32_t len);

struct rs422_monitor {
    const io_serial_t *port;
    const char *name;
    uint32_t idle_ms;
    rs422_line_cb_t on_line;
    rs422_error_cb_t on_error;
    rs422_bytes_cb_t on_bytes;  /* optional (rs422_monitor_set_bytes_cb) */
    void *user;                 /* user context for the callbacks */

    uint8_t line[RS422_MONITOR_LINE_MAX];
    uint32_t len;
    uint32_t last_rx_ms;

    /* counters for inspection in the debugger */
    uint32_t bytes;
    uint32_t lines;
    uint32_t err_parity;
    uint32_t err_framing;
    uint32_t err_overrun;
};

void rs422_monitor_init(rs422_monitor_t *m, const io_serial_t *port, const char *name,
                        uint32_t idle_ms, rs422_line_cb_t on_line, rs422_error_cb_t on_error);
void rs422_monitor_poll(rs422_monitor_t *m, uint32_t now_ms);
/* Raw-byte callback and user context (user is available as m->user in the callbacks) */
void rs422_monitor_set_bytes_cb(rs422_monitor_t *m, rs422_bytes_cb_t cb, void *user);

#endif /* RS422_MONITOR_H */
