/**
 * @file console_tee.h
 * @brief Serial-port "tee": everything written to the console is also copied into a RAM buffer,
 *        so the console output can be read with the debugger when the console port is used by
 *        another program (scripts/hw_run.py --gdb-log reads g_aieb_console_log).
 *
 * RAM symbols (fixed names, read by scripts/hw_run.py):
 *   g_aieb_console_log[]     copy of the output (first AIEB_CONSOLE_TEE_BYTES bytes)
 *   g_aieb_console_log_len   number of valid bytes
 *   g_aieb_console_done      0xD0E0D0E0 after console_tee_mark_done()
 */
#ifndef CONSOLE_TEE_H
#define CONSOLE_TEE_H

#include "io/io_serial.h"

#ifndef AIEB_CONSOLE_TEE_BYTES
#define AIEB_CONSOLE_TEE_BYTES 8192u
#endif

/** Makes *tee an io_serial_t that writes to out and to the RAM buffer; reads come from out. */
void console_tee_init(io_serial_t *tee, const io_serial_t *out);

/** Marks the end of a run (g_aieb_console_done = 0xD0E0D0E0). */
void console_tee_mark_done(void);

#endif /* CONSOLE_TEE_H */
