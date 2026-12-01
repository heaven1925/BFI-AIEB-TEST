/**
 * @file aieb_test_runner.h
 * @brief CUnit runner shared by the host test executables.
 *
 * Every test case name starts with its test case identifier ("AIEB-TC-0101 ..."), which the
 * traceability tool (scripts/trace.py) uses to map JUnit results to test cases. The runner
 * prints the CUnit basic report and writes a JUnit XML file (--junit <path>) for CI systems.
 */
#ifndef AIEB_TEST_RUNNER_H
#define AIEB_TEST_RUNNER_H

#include <stddef.h>
#include "CUnit.h"

typedef struct {
    const char *name;     /* "AIEB-TC-xxxx short description" */
    CU_TestFunc fn;
} aieb_test_case_t;

/** Adds a suite with its cases; returns 0 on success. */
int aieb_add_suite(const char *name, CU_InitializeFunc init, CU_CleanupFunc clean,
                   const aieb_test_case_t *cases, size_t n);

/** Runs every registered suite. Exit code: 0 = all passed, 1 = failures, 2 = setup error. */
int aieb_test_main(int argc, char **argv, const char *program, void (*register_suites)(void));

#define AIEB_COUNT(a) (sizeof(a) / sizeof((a)[0]))

#endif /* AIEB_TEST_RUNNER_H */
