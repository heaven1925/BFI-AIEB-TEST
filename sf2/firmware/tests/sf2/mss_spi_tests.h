/*
 * MSS SPI ic dogruluk testleri (SmartFusion2'ye ozgu, kablo gerektirmez).
 *
 * Ic loopback: SYSREG->LOOPBACK_CR bit 1, MSS SPI_0 ile SPI_1'i MSS icinde birbirine baglar
 * (Microchip "SF2 MSS SPI master-slave loopback" ornegi). Test edilen birim ana (master),
 * diger birim bagimli (slave) calisir; iki yonde de veri karsilastirilir:
 *   ana gonderir -> bagimli alir   ve   bagimli gonderir -> ana alir.
 * Dort SPI modu ve birden cok saat boleni denenir.
 *
 * Bu, MSS SPI biriminin ve surucunun (mss_spi) dogru calistigini dogrular; FPGA pinlerine
 * giden yolu (fabric, J38) DOGRULAMAZ: onun icin spi_bus_tests.h (MOSI-MISO koprusu) ve
 * HI-3593 testleri vardir.
 */
#ifndef MSS_SPI_TESTS_H
#define MSS_SPI_TESTS_H

#include "testkit/testkit.h"
#include "drivers/mss_spi/mss_spi.h"

typedef struct {
    mss_spi_instance_t *master;   /* test edilen birim (AIEB: &g_mss_spi1) */
    mss_spi_instance_t *slave;    /* karsi birim (&g_mss_spi0) */
    void (*restore)(void);        /* test sonrasi master'i asil ayarlarina dondurur */
} mss_spi_lb_fixture_t;

void mss_spi_test_internal_loopback(tk_ctx_t *t, void *arg);

#endif /* MSS_SPI_TESTS_H */
