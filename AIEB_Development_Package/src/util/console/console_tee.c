#include "console/console_tee.h"
#include <stdint.h>

/* Read by the debugger (scripts/hw_run.py --gdb-log); external linkage keeps the symbols. */
char g_aieb_console_log[AIEB_CONSOLE_TEE_BYTES];
volatile uint32_t g_aieb_console_log_len;
volatile uint32_t g_aieb_console_done;

/* @requirement AIEB-SW-REQ-0151 */
/* the signature is fixed by io_serial_ops_t (callback): ctx cannot be const */
/* cppcheck-suppress constParameterCallback */
static size_t tee_write(void *ctx, const uint8_t *buf, size_t len)
{
    const io_serial_t *out = (const io_serial_t *)ctx;
    size_t n = io_serial_write(out, buf, len);

    for (size_t i = 0u; i < n && g_aieb_console_log_len < AIEB_CONSOLE_TEE_BYTES; i++) {
        g_aieb_console_log[g_aieb_console_log_len] = (char)buf[i];
        g_aieb_console_log_len = g_aieb_console_log_len + 1u;
    }
    return n;
}

static size_t tee_read(void *ctx, uint8_t *buf, size_t len)
{
    return io_serial_read((const io_serial_t *)ctx, buf, len);
}

static uint32_t tee_errors(void *ctx)
{
    return io_serial_take_errors((const io_serial_t *)ctx);
}

static const io_serial_ops_t s_ops = { tee_write, tee_read, tee_errors };

void console_tee_init(io_serial_t *tee, const io_serial_t *out)
{
    g_aieb_console_log_len = 0u;
    g_aieb_console_done = 0u;
    tee->ops = &s_ops;
    tee->ctx = (void *)(uintptr_t)out;
}

void console_tee_mark_done(void)
{
    g_aieb_console_done = 0xD0E0D0E0u;
}
