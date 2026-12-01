/*
 * HI-3593 tests (portable: only the hi3593 driver + io interfaces).
 *
 *  presence         : TSR is read. Must be 0x01 when idle. 0xFF = MISO floating (no board or
 *                     cable, CS/MISO open), 0x00 = MISO stuck low.
 *  registers        : patterns are written to the control registers and read back (MOSI +
 *                     MISO + CS + SCK timing). Also CS isolation: a value written to this device
 *                     must not appear in the others (CS lines swapped / shorted?).
 *  internal loopback: TCR.SELFTEST connects the transmitter to both receivers inside the
 *                     device (nothing goes onto the line). High speed 8 words, parity, low speed
 *                     2 words; RX2 receives the complement (DS3593 p.12). The ACLK divider is
 *                     verified from the measured word time.
 *
 * If "presence" fails, the other tests of that device are reported as SKIP.
 */
#ifndef HI3593_TESTS_H
#define HI3593_TESTS_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"
#include "testkit/testkit.h"

typedef struct hi3593_fixture {
    const char *name;                      /* "#1" */
    const hi3593_t *dev;
    const io_pin_t *r1int;                 /* may be NULL */
    const io_pin_t *r2int;                 /* may be NULL */
    uint8_t aclk_div;                      /* according to the board oscillator (AIEB: 0x04 = 4 MHz) */
    const struct hi3593_fixture *peers;    /* other devices for the CS isolation check (may be NULL) */
    uint32_t n_peers;
    bool present;                          /* set by the presence test */
} hi3593_fixture_t;

void hi3593_test_presence(tk_ctx_t *t, void *arg);
void hi3593_test_registers(tk_ctx_t *t, void *arg);
void hi3593_test_selftest(tk_ctx_t *t, void *arg);

/* Interrupt-driven reception: 8 words are sent in SELFTEST mode; the RxINT interrupt must
 * drain the FIFO into the queue. The application reads from the queue; the main loop does not
 * touch the device (except for transmitting). */
typedef struct {
    hi3593_fixture_t *base;
    hi3593_rxq_t *rxq[2];                          /* RX1, RX2 */
    void (*irq_ctl)(uint32_t idx, bool enable);    /* board: enable/disable the RxINT interrupts */
    uint32_t idx;
} hi3593_irq_fixture_t;

void hi3593_test_irq_rx(tk_ctx_t *t, void *arg);

#endif /* HI3593_TESTS_H */
