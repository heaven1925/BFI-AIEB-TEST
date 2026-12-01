#include "console/console.h"
#include <stdint.h>

#define CONSOLE_TIMEOUT_MS 100u

static const io_serial_t *s_port;

/* Buffer sink of console_vsnprintf(): while active, out() writes into it instead of the port. */
static char *s_buf;
static size_t s_buf_size;
static size_t s_buf_len;

void console_init(const io_serial_t *port)
{
    s_port = port;
}

static void out(const char *s, size_t n)
{
    if (s_buf != NULL) {
        for (size_t i = 0u; i < n && s_buf_len + 1u < s_buf_size; i++) {
            s_buf[s_buf_len++] = s[i];
        }
        return;
    }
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

/* @requirement AIEB-SW-REQ-0150 */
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
        /* cppcheck false positive: after the flag loop *fmt can be '1'..'9' (width digits) */
        /* cppcheck-suppress knownConditionTrueFalse */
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
            /* cppcheck false positive: s == &ch only with len == 1 (%c), never in this branch */
            /* cppcheck-suppress objectIndex */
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

/* @requirement AIEB-SW-REQ-0179 */
size_t console_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    if (buf == NULL || size == 0u) {
        return 0u;
    }
    s_buf = buf;
    s_buf_size = size;
    s_buf_len = 0u;
    console_vprintf(fmt, ap);
    buf[s_buf_len] = '\0';
    s_buf = NULL;
    return s_buf_len;
}
