/*
 * RS-422 / UART line test (portable: io_serial_t only).
 *
 * One test case covers one TRANSMITTER:
 *   1. Discovery: the transmitter sends a short probe and the test checks which receivers see
 *      it, so the wiring is not hard-coded:
 *        - self loopback (Y-A, Z-B bridge on each SN65)  -> RS422_2 -> RS422_2
 *        - cross (both channels wired to each other)      -> RS422_2 -> RS422_3
 *   2. Verification: N frames are sent on every path found and compared byte by byte; parity,
 *      framing and overrun errors are counted.
 *
 * Frame (RS422_FRAME_LEN bytes): [0] 0xA5  [1] transmitter no  [2] sequence no  [3..] pseudo random
 */
#ifndef RS422_TESTS_H
#define RS422_TESTS_H

#include <stdint.h>
#include "io/io_serial.h"
#include "testkit/testkit.h"

#define RS422_FRAME_LEN  16u

typedef struct {
    const char *name;
    const io_serial_t *port;
} rs422_port_t;

typedef struct {
    const rs422_port_t *ports;   /* all channels in the system (receiver candidates) */
    uint32_t n_ports;
    uint32_t tx;                 /* ports[] index of the transmitting channel */
    uint32_t baud;               /* for timeouts (actual baud rate) */
    uint32_t frames;             /* frames per path */
} rs422_fixture_t;

void rs422_test_tx_paths(tk_ctx_t *t, void *arg);

/* Idle line test: while no channel transmits, all receivers are monitored for ms; no byte and
 * no receiver error (framing/parity/overrun) may arrive. Otherwise the receiver's line is not
 * idle: one of the A/B legs may be open, wired to the wrong channel or reversed (a reversed
 * idle line looks like a continuous "break": 0x00 + framing error). Run before the wiring
 * discovery; a noisy receiver could otherwise appear as a false "path". */
typedef struct {
    const rs422_port_t *ports;
    uint32_t n_ports;
    uint32_t ms;
} rs422_idle_fixture_t;

void rs422_test_idle(tk_ctx_t *t, void *arg);

#endif /* RS422_TESTS_H */
