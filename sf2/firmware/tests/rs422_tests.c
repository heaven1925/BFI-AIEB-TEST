#include "rs422_tests.h"
#include <stdbool.h>
#include "io/io_time.h"

#define MAX_PORTS      4u
#define PROBE_LEN      4u

typedef struct {
    uint32_t frames_ok;
    uint32_t frames_bad;
    uint32_t bytes_ok;
    uint32_t bytes_bad;
    uint32_t bytes_missing;
    uint32_t bytes_extra;    /* received outside a frame */
    uint32_t errors;         /* union of IO_SERIAL_ERR_* */
    uint32_t first_bad_frame;
    uint8_t last_tx[RS422_FRAME_LEN];
    uint8_t last_rx[RS422_FRAME_LEN];
} path_stats_t;

/* Byte time (us, 10 bits) */
static uint32_t byte_us(uint32_t baud)
{
    return (baud != 0u) ? (10000000u + baud - 1u) / baud : 1000u;
}

static void build_frame(uint8_t *buf, uint8_t tx_no, uint8_t seq)
{
    uint32_t s = 0x9E3779B9u ^ ((uint32_t)seq << 8) ^ tx_no;

    buf[0] = 0xA5u;
    buf[1] = tx_no;
    buf[2] = seq;
    for (uint32_t i = 3u; i < RS422_FRAME_LEN; i++) {
        s = s * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(s >> 24);
    }
}

static void flush_ports(const rs422_port_t *ports, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        io_serial_flush_rx(ports[i].port);
    }
}

/* Reads all receivers while and after sending. got[i] = bytes received by receiver i. */
static void send_and_collect(const rs422_fixture_t *f, const uint8_t *data, uint32_t len,
                             uint8_t rx[][RS422_FRAME_LEN], uint32_t *got, uint32_t *extra)
{
    const io_serial_t *tx = f->ports[f->tx].port;
    uint32_t sent = 0u;
    uint32_t timeout = byte_us(f->baud) * (len * 2u + 4u) + 2000u;
    uint32_t t0 = io_time_us();

    for (uint32_t i = 0; i < f->n_ports; i++) {
        got[i] = 0u;
        extra[i] = 0u;
    }
    for (;;) {
        bool all_done = true;

        if (sent < len) {
            sent += (uint32_t)io_serial_write(tx, &data[sent], len - sent);
        }
        for (uint32_t i = 0; i < f->n_ports; i++) {
            uint8_t b;
            while (io_serial_read(f->ports[i].port, &b, 1u) == 1u) {
                if (got[i] < len) {
                    rx[i][got[i]++] = b;
                } else {
                    extra[i]++;
                }
            }
            if (got[i] != 0u && got[i] < len) {
                all_done = false;
            }
        }
        uint32_t el = io_time_us() - t0;
        /* For a receiver that got nothing, wait at least the timeout (discovery) */
        if (sent == len && el > timeout) {
            break;
        }
        if (sent == len && all_done && el > byte_us(f->baud) * (len + 3u)) {
            break;
        }
    }
}

void rs422_test_tx_paths(tk_ctx_t *t, void *arg)
{
    const rs422_fixture_t *f = (const rs422_fixture_t *)arg;
    const char *tx_name = f->ports[f->tx].name;
    static const uint8_t probe[PROBE_LEN] = { 0x5Au, 0xC3u, 0x3Cu, 0xA5u };
    uint8_t rx[MAX_PORTS][RS422_FRAME_LEN];
    uint32_t got[MAX_PORTS];
    uint32_t extra[MAX_PORTS];
    bool path[MAX_PORTS];
    uint32_t n_paths = 0u;

    if (!tk_check(t, f->n_ports <= MAX_PORTS && f->tx < f->n_ports, "invalid fixture")) {
        return;
    }

    /* ---- 1. Discovery */
    flush_ports(f->ports, f->n_ports);
    send_and_collect(f, probe, PROBE_LEN, rx, got, extra);
    for (uint32_t i = 0; i < f->n_ports; i++) {
        uint32_t match = 0u;
        for (uint32_t k = 0; k < got[i] && k < PROBE_LEN; k++) {
            match += (rx[i][k] == probe[k]) ? 1u : 0u;
        }
        path[i] = (got[i] != 0u);
        if (path[i]) {
            n_paths++;
            tk_info(t, "path found: %s -> %s (%u/%u probe bytes received, %u correct%s)", tx_name,
                    f->ports[i].name, got[i], PROBE_LEN, match, (i == f->tx) ? ", own receiver" : "");
        }
    }
    if (n_paths == 0u) {
        tk_check(t, false, "%s transmitted but no receiver saw anything. Is the AIEB connected? "
                 "A self test needs a Y-A/Z-B bridge on the SN65 or a cable between channels", tx_name);
        return;
    }

    /* ---- 2. Verification */
    path_stats_t st[MAX_PORTS];
    for (uint32_t i = 0; i < f->n_ports; i++) {
        path_stats_t z = { 0u };
        st[i] = z;
    }
    flush_ports(f->ports, f->n_ports);
    for (uint32_t k = 0; k < f->frames; k++) {
        uint8_t frame[RS422_FRAME_LEN];
        build_frame(frame, (uint8_t)f->tx, (uint8_t)k);
        send_and_collect(f, frame, RS422_FRAME_LEN, rx, got, extra);

        for (uint32_t i = 0; i < f->n_ports; i++) {
            if (!path[i]) {
                if (got[i] != 0u) {
                    st[i].bytes_extra += got[i] + extra[i];   /* not seen during discovery, arrived now */
                }
                continue;
            }
            uint32_t bad = 0u;
            for (uint32_t b = 0; b < RS422_FRAME_LEN; b++) {
                if (b >= got[i]) {
                    st[i].bytes_missing++;
                    bad++;
                    rx[i][b] = 0xEEu;
                } else if (rx[i][b] != frame[b]) {
                    st[i].bytes_bad++;
                    bad++;
                } else {
                    st[i].bytes_ok++;
                }
            }
            st[i].bytes_extra += extra[i];
            st[i].errors |= io_serial_take_errors(f->ports[i].port);
            if (bad == 0u) {
                st[i].frames_ok++;
            } else {
                if (st[i].frames_bad == 0u) {
                    st[i].first_bad_frame = k;
                    for (uint32_t b = 0; b < RS422_FRAME_LEN; b++) {
                        st[i].last_tx[b] = frame[b];
                        st[i].last_rx[b] = rx[i][b];
                    }
                }
                st[i].frames_bad++;
            }
        }
    }

    for (uint32_t i = 0; i < f->n_ports; i++) {
        const char *rx_name = f->ports[i].name;
        if (!path[i]) {
            tk_check(t, st[i].bytes_extra == 0u, "%s -> %s: no path during discovery but %u bytes arrived",
                     tx_name, rx_name, st[i].bytes_extra);
            continue;
        }
        tk_info(t, "%s -> %s: %u/%u frames correct, %u bytes correct, %u wrong, %u missing, %u extra",
                tx_name, rx_name, st[i].frames_ok, f->frames, st[i].bytes_ok, st[i].bytes_bad,
                st[i].bytes_missing, st[i].bytes_extra);
        tk_check(t, st[i].frames_ok == f->frames && st[i].bytes_extra == 0u,
                 "%s -> %s: %u bad frames (first #%u)", tx_name, rx_name,
                 st[i].frames_bad, st[i].first_bad_frame);
        tk_check(t, st[i].errors == 0u, "%s receiver errors:%s%s%s%s", rx_name,
                 (st[i].errors & IO_SERIAL_ERR_PARITY) ? " parity" : "",
                 (st[i].errors & IO_SERIAL_ERR_FRAMING) ? " framing" : "",
                 (st[i].errors & IO_SERIAL_ERR_OVERRUN) ? " overrun" : "",
                 (st[i].errors & IO_SERIAL_ERR_OTHER) ? " other" : "");
        if (st[i].frames_bad != 0u) {
            tk_info(t, "first bad frame sent/received (EE = missing):");
            tk_info(t, "  %02X %02X %02X %02X %02X %02X %02X %02X ...",
                    st[i].last_tx[0], st[i].last_tx[1], st[i].last_tx[2], st[i].last_tx[3],
                    st[i].last_tx[4], st[i].last_tx[5], st[i].last_tx[6], st[i].last_tx[7]);
            tk_info(t, "  %02X %02X %02X %02X %02X %02X %02X %02X ...",
                    st[i].last_rx[0], st[i].last_rx[1], st[i].last_rx[2], st[i].last_rx[3],
                    st[i].last_rx[4], st[i].last_rx[5], st[i].last_rx[6], st[i].last_rx[7]);
        }
    }
}

void rs422_test_idle(tk_ctx_t *t, void *arg)
{
    const rs422_idle_fixture_t *f = (const rs422_idle_fixture_t *)arg;
    uint32_t bytes[MAX_PORTS];
    uint32_t errors[MAX_PORTS];
    uint8_t first[MAX_PORTS];

    if (!tk_check(t, f->n_ports <= MAX_PORTS, "invalid fixture")) {
        return;
    }
    /* Discard data and error flags left by previous tests; let the transmitters go quiet */
    io_delay_ms(5u);
    flush_ports(f->ports, f->n_ports);
    for (uint32_t i = 0; i < f->n_ports; i++) {
        bytes[i] = 0u;
        errors[i] = 0u;
        first[i] = 0u;
    }

    uint32_t t0 = io_time_ms();
    while ((uint32_t)(io_time_ms() - t0) < f->ms) {
        for (uint32_t i = 0; i < f->n_ports; i++) {
            uint8_t b;
            while (io_serial_read(f->ports[i].port, &b, 1u) == 1u) {
                if (bytes[i] == 0u) {
                    first[i] = b;
                }
                bytes[i]++;
            }
        }
    }
    for (uint32_t i = 0; i < f->n_ports; i++) {
        errors[i] = io_serial_take_errors(f->ports[i].port);
        tk_info(t, "%s: %u bytes received during %u ms idle%s%s%s", f->ports[i].name, bytes[i], f->ms,
                (errors[i] & IO_SERIAL_ERR_FRAMING) ? ", framing error" : "",
                (errors[i] & IO_SERIAL_ERR_PARITY) ? ", parity error" : "",
                (errors[i] & IO_SERIAL_ERR_OVERRUN) ? ", overrun" : "");
        tk_check(t, bytes[i] == 0u && errors[i] == 0u,
                 "%s receiver sees data/errors while all transmitters are quiet (first byte 0x%02X): "
                 "line not idle. An A/B leg may be open, wired to the wrong channel or reversed", f->ports[i].name,
                 first[i]);
    }
}
