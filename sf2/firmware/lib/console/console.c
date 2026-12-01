#include "console/console.h"
#include <stdint.h>

#define CONSOLE_TIMEOUT_MS 100u

static const io_serial_t *s_port;

void console_init(const io_serial_t *port)
{
    s_port = port;
}

static void out(const char *s, size_t n)
{
    if (s_port != NULL && n > 0u) {
        (void)io_serial_write_all(s_port, (const uint8_t *)s, n, CONSOLE_TIMEOUT_MS);
    }
}

void console_putc(char c)
{
    out(&c, 1u);
}

void console_puts(const char *s)
{
    size_t n = 0u;

    while (s[n] != '\0') {
        n++;
    }
    out(s, n);
}

/* Writes the number backwards from end and returns the address of the first character. */
static char *utoa_rev(uint32_t v, uint32_t base, bool upper, char *end)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char *p = end;

    do {
        *--p = digits[v % base];
        v /= base;
    } while (v != 0u);
    return p;
}

static void pad(char c, int n)
{
    while (n-- > 0) {
        out(&c, 1u);
    }
}

void console_vprintf(const char *fmt, va_list ap)
{
    char num[12];
    char *num_end = &num[sizeof(num)];

    while (*fmt != '\0') {
        const char *lit = fmt;
        while (*fmt != '\0' && *fmt != '%') {
            fmt++;
        }
        out(lit, (size_t)(fmt - lit));
        if (*fmt == '\0') {
            break;
        }
        fmt++; /* '%' */

        bool zero = false;
        bool left = false;
        int width = 0;
        for (;; fmt++) {
            if (*fmt == '0') {
                zero = true;
            } else if (*fmt == '-') {
                left = true;
            } else {
                break;
            }
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
        if (width > 10) {
            width = 10;
        }
        while (*fmt == 'l') {
            fmt++;
        }

        const char *s;
        size_t len = 0u;
        bool neg = false;
        bool numeric = true;
        char ch;

        switch (*fmt) {
        case 'd': {
            int32_t v = va_arg(ap, int32_t);
            uint32_t u = (v < 0) ? ((uint32_t)(-(v + 1)) + 1u) : (uint32_t)v;
            neg = (v < 0);
            s = utoa_rev(u, 10u, false, num_end);
            break;
        }
        case 'u':
            s = utoa_rev(va_arg(ap, uint32_t), 10u, false, num_end);
            break;
        case 'x':
        case 'X':
            s = utoa_rev(va_arg(ap, uint32_t), 16u, *fmt == 'X', num_end);
            break;
        case 'c':
            ch = (char)va_arg(ap, int);
            s = &ch;
            len = 1u;
            numeric = false;
            break;
        case 's':
            s = va_arg(ap, const char *);
            if (s == NULL) {
                s = "(null)";
            }
            numeric = false;
            break;
        case '%':
            s = "%";
            len = 1u;
            numeric = false;
            break;
        case '\0':
            return;
        default: /* unknown: print as is */
            s = fmt - 1;
            len = 2u;
            numeric = false;
            break;
        }
        fmt++;

        if (numeric) {
            len = (size_t)(num_end - s);
        } else if (len == 0u) {
            while (s[len] != '\0') {
                len++;
            }
        }
        int fill = width - (int)len - (neg ? 1 : 0);
        if (!left && !(zero && numeric)) {
            pad(' ', fill);
        }
        if (neg) {
            out("-", 1u);
        }
        if (!left && zero && numeric) {
            pad('0', fill);
        }
        out(s, len);
        if (left) {
            pad(' ', fill);
        }
    }
}

void console_printf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    console_vprintf(fmt, ap);
    va_end(ap);
}

bool console_getc(char *c)
{
    return s_port != NULL && io_serial_read(s_port, (uint8_t *)c, 1u) == 1u;
}

void console_hexdump(const uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        console_printf((i == 0u) ? "%02X" : " %02X", buf[i]);
    }
}
