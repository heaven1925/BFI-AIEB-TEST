#include "testkit/testkit.h"
#include "console/console.h"
#include "io/io_time.h"

struct tk_ctx {
    uint32_t failures;
    bool skipped;
};

static void line(const char *prefix, const char *fmt, va_list ap)
{
    console_puts(prefix);
    console_vprintf(fmt, ap);
    console_puts("\r\n");
}

bool tk_check(tk_ctx_t *t, bool cond, const char *fmt, ...)
{
    if (!cond) {
        va_list ap;
        t->failures++;
        va_start(ap, fmt);
        line("        FAIL: ", fmt, ap);
        va_end(ap);
    }
    return cond;
}

void tk_info(tk_ctx_t *t, const char *fmt, ...)
{
    va_list ap;

    (void)t;
    va_start(ap, fmt);
    line("        ", fmt, ap);
    va_end(ap);
}

void tk_skip(tk_ctx_t *t, const char *fmt, ...)
{
    va_list ap;

    t->skipped = true;
    va_start(ap, fmt);
    line("        skipped: ", fmt, ap);
    va_end(ap);
}

bool tk_failed(const tk_ctx_t *t)
{
    return t->failures != 0u;
}

void tk_run_suite(const char *suite, const tk_case_t *cases, size_t n, tk_summary_t *acc)
{
    console_printf("\r\n== %s ==\r\n", suite);
    for (size_t i = 0; i < n; i++) {
        tk_ctx_t t = { 0u, false };
        uint32_t t0;

        console_printf("  * %s\r\n", cases[i].name);
        t0 = io_time_ms();
        cases[i].fn(&t, cases[i].arg);
        t0 = io_time_ms() - t0;

        if (t.failures != 0u) {
            console_printf("      => FAIL (%u check(s), %u ms)\r\n", t.failures, t0);
            if (acc != NULL) {
                acc->fail++;
            }
        } else if (t.skipped) {
            console_printf("      => SKIP\r\n");
            if (acc != NULL) {
                acc->skip++;
            }
        } else {
            console_printf("      => PASS (%u ms)\r\n", t0);
            if (acc != NULL) {
                acc->pass++;
            }
        }
    }
}

void tk_print_summary(const tk_summary_t *s)
{
    console_printf("\r\n== SUMMARY: %u passed, %u failed, %u skipped -> %s ==\r\n",
                   s->pass, s->fail, s->skip, (s->fail == 0u) ? "PASSED" : "FAILED");
}
