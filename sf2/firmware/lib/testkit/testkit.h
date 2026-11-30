/*
 * testkit: gomulu sistemler icin kucuk test catisi (heap yok, setjmp yok).
 *
 * Bir test durumu (tk_case_t) = ad + fonksiyon + arguman (fikstur). Fonksiyon tk_check() ile
 * denetler, tk_info() ile bilgi yazar, gerekirse tk_skip() ile atlandigini bildirir.
 * Sonuc: denetimlerden biri tutmadiysa HATA, atlandiysa ATLANDI, yoksa GECTI.
 *
 * Cikti console uzerinden gider:
 *   == HI-3593 ==
 *     * #1 varlik
 *         TSR=0x01
 *       => GECTI (2 ms)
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

/* Denetim: kosul yanlissa mesaji yazar ve testi HATA olarak isaretler. Kosulu dondurur. */
bool tk_check(tk_ctx_t *t, bool cond, const char *fmt, ...);

/* Bilgi satiri (sonucu etkilemez). */
void tk_info(tk_ctx_t *t, const char *fmt, ...);

/* Testi ATLANDI olarak isaretler (on kosul yok: kablo takili degil vb.). */
void tk_skip(tk_ctx_t *t, const char *fmt, ...);

/* Simdiye kadar bir denetim tutmadi mi? (erken cikis icin) */
bool tk_failed(const tk_ctx_t *t);

/* Bir grup test durumunu calistirir; sonuclari acc'ye ekler (acc NULL olabilir). */
void tk_run_suite(const char *suite, const tk_case_t *cases, size_t n, tk_summary_t *acc);

/* "== OZET: ... ==" satiri. */
void tk_print_summary(const tk_summary_t *s);

#define TK_COUNT(a) (sizeof(a) / sizeof((a)[0]))

#endif /* TESTKIT_H */
