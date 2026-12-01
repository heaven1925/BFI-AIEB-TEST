/*
 * CORESPI (PL SPI, SPI core in the FPGA) internal correctness tests - SmartFusion2 specific.
 *
 * No CS is asserted; the attached device (HI-3593) is never addressed. Verified:
 *   presence: the core is at the expected APB address; CLK_DIV and CTRL1 write/read-back; after
 *             a FIFO reset RX is empty and TX is not full.
 *   frames  : in a transfer longer than the FIFO depth exactly one frame is received for every
 *             frame sent, the RX FIFO does not overflow and the FIFO is empty at the end. With
 *             all CS inactive nothing may drive MISO (HI-3593 SO is high impedance, pull-up on
 *             the FPGA input) -> all bytes 0xFF.
 *   SCK     : the transfer time is measured at several dividers; the measured bit rate cannot
 *             exceed the programmed SCK and must stay within a reasonable margin including the
 *             inter-frame gaps. Catches a CLK_DIV register that has no effect (wrong core
 *             version / fixed divider).
 * At the end the bus is returned to the default SCK through the fixture's restore callback.
 */
#ifndef CORESPI_TESTS_H
#define CORESPI_TESTS_H

#include "sf2/sf2_corespi.h"
#include "testkit/testkit.h"

typedef struct {
    const char *name;
    sf2_corespi_t *spi;
    const io_spi_bus_t *bus;      /* io_spi_bus_t of spi */
    void (*restore)(void);        /* return to the default SCK (may be NULL) */
} corespi_fixture_t;

void corespi_test_presence(tk_ctx_t *t, void *arg);
void corespi_test_frames(tk_ctx_t *t, void *arg);
void corespi_test_sck(tk_ctx_t *t, void *arg);

#endif /* CORESPI_TESTS_H */
