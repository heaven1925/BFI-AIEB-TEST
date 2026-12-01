/*
 * testkit: small test framework for embedded systems (no heap, no setjmp).
 *
 * A test case (tk_case_t) is a name + a function + an argument (fixture). The function checks
 * with tk_check(), prints information with tk_info() and, if a precondition is missing, reports
 * the case as skipped with tk_skip().
 * Result: FAIL if any check failed, SKIP if skipped, otherwise PASS.
 *
 * Output goes to the console:
 *   == HI-3593 ==
 *     * #1 presence
 *         TSR=0x01
 *       => PASS (2 ms)
 */
#ifndef TESTKIT_H
#define TESTKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct tk_ctx tk_ctx_t;
typedef void (*tk_fn_t)(tk_ctx_t *t, void *arg);

typedef struct {
    const char *name;
    tk_fn_t fn;
    void *arg;
} tk_case_t;

typedef struct {
    uint32_t pass;
    uint32_t fail;
    uint32_t skip;
} tk_summary_t;

/* Check: if the condition is false, prints the message and marks the test FAIL.
 * Returns the condition. */
bool tk_check(tk_ctx_t *t, bool cond, const char *fmt, ...);

/* Information line (does not affect the result). */
void tk_info(tk_ctx_t *t, const char *fmt, ...);

/* Marks the test SKIP (precondition not met: cable not fitted, etc.). */
void tk_skip(tk_ctx_t *t, const char *fmt, ...);

/* Has any check failed so far? (for early exit) */
bool tk_failed(const tk_ctx_t *t);

/* Runs a group of test cases and adds the results to acc (acc may be NULL). */
void tk_run_suite(const char *suite, const tk_case_t *cases, size_t n, tk_summary_t *acc);

/* Prints the "== SUMMARY: ... ==" line. */
void tk_print_summary(const tk_summary_t *s);

#define TK_COUNT(a) (sizeof(a) / sizeof((a)[0]))

#endif /* TESTKIT_H */
