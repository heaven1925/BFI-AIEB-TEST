/*
 * Konsol: bir io_serial_t uzerine metin cikisi ve kucuk bir printf.
 *
 * Bicimlendirici kucuk ve belirlenimlidir (heap, newlib printf kullanmaz). Desteklenenler:
 *   %d %u %x %X %c %s %%   bayraklar: '0', '-'   genislik: 1..10   'l' kabul edilir (32 bit)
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

/* Bloklamadan bir karakter okur; yoksa false. */
bool console_getc(char *c);

/* buf'i "00 11 22 ..." bicimiyle yazar. */
void console_hexdump(const uint8_t *buf, size_t len);

#endif /* CONSOLE_H */
