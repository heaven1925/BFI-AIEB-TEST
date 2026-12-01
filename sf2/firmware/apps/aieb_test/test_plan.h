/*
 * aieb_test test plan: which test runs with which board resource and in which order.
 * The tests themselves live in tests/; this file only binds them to the board objects.
 */
#ifndef TEST_PLAN_H
#define TEST_PLAN_H

#include "testkit/testkit.h"

typedef enum {
    PLAN_ALL = 0,     /* everything */
    PLAN_SPI,         /* PL SPI + MSS SPI internal tests */
    PLAN_A429,        /* HI-3593 */
    PLAN_A429IP,      /* ARINC 429 IP core (FPGA, internal loopback) */
    PLAN_RS422        /* CoreUARTapb + RS-422 lines */
} test_plan_t;

tk_summary_t test_plan_run(test_plan_t plan);

#endif /* TEST_PLAN_H */
