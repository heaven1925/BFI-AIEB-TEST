/**
 * @file regression_scenarios.h
 * @brief Regression scenarios shared by the golden-trace generator (built against the validated
 *        baseline sources, scripts/gen_regression_golden.py) and the regression test (built
 *        against the package sources).
 *
 * Each scenario drives the device models and records a textual trace: every SPI transaction of
 * the HI-3593 models, every register access of the IP core model and the results returned by
 * the code under test. Identical traces mean identical hardware access sequences.
 */
#ifndef REGRESSION_SCENARIOS_H
#define REGRESSION_SCENARIOS_H

#include <stddef.h>

typedef struct {
    const char *name;       /* golden file: <name>.trace */
    void (*run)(void);
} rg_scenario_t;

extern const rg_scenario_t rg_scenarios[];
extern const size_t rg_scenario_count;

/** Trace of the last scenario run (NUL terminated). */
const char *rg_trace(void);
void rg_trace_reset(void);

#endif /* REGRESSION_SCENARIOS_H */
