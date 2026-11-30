/*
 * aieb_test test plani: hangi testin hangi kart kaynagiyla, hangi sirada calistigi.
 * Testlerin kendisi tests/ altindadir; burasi yalnizca onlari kart nesnelerine baglar.
 */
#ifndef TEST_PLAN_H
#define TEST_PLAN_H

#include "testkit/testkit.h"

typedef enum {
    PLAN_ALL = 0,     /* hepsi */
    PLAN_SPI,         /* MSS SPI ic + pin testleri */
    PLAN_A429,        /* HI-3593 */
    PLAN_RS422        /* CoreUARTapb + RS-422 hatlari */
} test_plan_t;

tk_summary_t test_plan_run(test_plan_t plan);

#endif /* TEST_PLAN_H */
