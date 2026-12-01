/*
 * MSS SPI internal correctness tests (SmartFusion2 specific, no cable needed).
 *
 * Internal loopback: SYSREG->LOOPBACK_CR bit 1 connects MSS SPI_0 and SPI_1 inside the MSS
 * (Microchip "SF2 MSS SPI master-slave loopback" example). The unit under test is the master,
 * the other unit the slave; data is compared in both directions:
 *   master sends -> slave receives   and   slave sends -> master receives.
 * All four SPI modes and several clock dividers are exercised.
 *
 * This verifies the MSS SPI block and its driver (mss_spi); it does NOT verify the path to the
 * FPGA pins (in the AIEB design SPI_1 reaches no pin; the HI-3593s use PL SPI).
 */
#ifndef MSS_SPI_TESTS_H
#define MSS_SPI_TESTS_H

#include "testkit/testkit.h"
#include "drivers/mss_spi/mss_spi.h"

typedef struct {
    mss_spi_instance_t *master;   /* unit under test (AIEB: &g_mss_spi1) */
    mss_spi_instance_t *slave;    /* peer unit (&g_mss_spi0) */
    void (*restore)(void);        /* restores the master's own settings after the test */
} mss_spi_lb_fixture_t;

void mss_spi_test_internal_loopback(tk_ctx_t *t, void *arg);

#endif /* MSS_SPI_TESTS_H */
