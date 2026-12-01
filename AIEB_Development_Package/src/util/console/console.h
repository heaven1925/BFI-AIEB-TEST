/*
 * Console: text output and a small printf on top of an io_serial_t.
 *
 * The formatter is small and deterministic (no heap, no newlib printf). Supported:
 *   %d %u %x %X %c %s %%   flags: '0', '-'   width: 1..10   'l' is accepted (32 bit)
 */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include "io/io_serial.h"

void console_init(const io_serial_t *port);

void console_putc(char c);
void console_puts(const char *s);
void console_printf(const char *fmt, ...);
void console_vprintf(const char *fmt, va_list ap);

/* Formats into buf like console_vprintf() (same conversions); at most size - 1 characters are
 * written, buf is always NUL-terminated (size > 0). Returns the number of characters written.
 * Not reentrant (shares the formatter state with the console). */
size_t console_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

/* Reads one character without blocking; returns false if none is available. */
bool console_getc(char *c);

/* Prints buf as "00 11 22 ...". */
void console_hexdump(const uint8_t *buf, size_t len);

#endif /* CONSOLE_H */
