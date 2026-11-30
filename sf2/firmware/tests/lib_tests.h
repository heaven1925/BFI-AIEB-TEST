/*
 * Kutuphane birim testleri (donanim gerektirmez, tasinabilir):
 *   ringbuf  : dolma/bosalma, sarma, bayt toplu islemleri, dropped sayaci
 *   a429_word: etiket (sekizlik, ters bit), SDI, SSM, veri, parite, BNR, BCD
 */
#ifndef LIB_TESTS_H
#define LIB_TESTS_H

#include "testkit/testkit.h"

void lib_test_ringbuf(tk_ctx_t *t, void *arg);
void lib_test_a429_word(tk_ctx_t *t, void *arg);

#endif /* LIB_TESTS_H */
