/*
 * Library unit tests (no hardware needed, portable):
 *   ringbuf  : fill/drain, wrap-around, bulk byte operations, dropped counter
 *   a429_word: label (octal, reversed bits), SDI, SSM, data, parity, BNR, BCD
 */
#ifndef LIB_TESTS_H
#define LIB_TESTS_H

#include "testkit/testkit.h"

void lib_test_ringbuf(tk_ctx_t *t, void *arg);
void lib_test_a429_word(tk_ctx_t *t, void *arg);

#endif /* LIB_TESTS_H */
