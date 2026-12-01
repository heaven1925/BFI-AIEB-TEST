/*
 * Example 03: ARINC 429 - AIEB HI-3593 #2 (IC2) <-> Ballard USB 429
 *
 * This example uses HI-3593 #2 only (board index 1, PL SPI #2). Wiring (UA1420):
 *   Ballard CH12 TX+/TX- (HD44 pins 31/32) -> HI-3593 #2 RIN1A/RIN1B   (IC2 RX1)
 *   Ballard CH13 TX+/TX- (HD44 pins 33/34) -> HI-3593 #2 RIN2A/RIN2B   (IC2 RX2)
 *   HI-3593 #2 TXAOUT/TXBOUT               -> Ballard CH00 RX+/RX- (HD44 pins 2/17)
 *   Ballard GND (pin 1, 14 or 29)          -  AIEB GND
 * The HI-3593 has one transmitter and two receivers, so all IC2 TX traffic goes to CH00.
 *
 *   BEACON: every BEACON_PERIOD_MS IC2 transmits four words built with lib/a429
 *           (labels 201, 202, 310 and 001 octal). Label 201 carries a running counter.
 *           Every transmitted beacon word is printed:  "TX  W=E002E581 L=201 ... P=ok beacon"
 *   RX:     words received by IC2 (interrupt-driven, RxINT -> queue) are decoded with lib/a429
 *           and printed to the console (MMUART_1, 115200 8N1):
 *             "RX1 W=8C00A281 L=105 SDI=1 D=12345 SSM=3 P=ok echo"
 *   ECHO:   every word received on RX1 or RX2 with correct parity is transmitted back unchanged
 *           on the single IC2 transmitter (the tag "echo" on the RX line marks that TX),
 *           except words that carry one of the beacon labels: those are IC2's own words sent
 *           back by the Ballard echo and are only printed (tag "own"). This keeps the link free
 *           of an echo ping-pong when both sides echo.
 *
 * Console keys:  h / l = high / low speed      t / r = toggle TFLIP / RFLIP (label bit order)
 *                b = beacon on/off   e = echo on/off   q = quiet (no RX lines)   s = counters
 *                v = TX lines on/off   c = print the current configuration
 * The host-side test (tools/ballard/aieb_a429_link_test.py) drives these keys.
 *
 * Debugger: g_tx, g_beacon, g_mon and g_echo hold the counters; on_word() runs for every
 * received word. The FPGA design is unchanged (aieb_top).
 */
#include "a429/a429_word.h"
#include "a429link/a429_beacon.h"
#include "a429link/a429_monitor.h"
#include "a429link/a429_tx.h"
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"

#define IC2                 1u        /* board index of HI-3593 #2 */
#define BEACON_PERIOD_MS    100u
#define COUNTER_LABEL       0201u

typedef struct {
    uint32_t echoed;            /* RX1 words sent back */
    uint32_t own_returned;      /* own beacon words received back (not echoed) */
    uint32_t not_echoed_parity; /* RX1 words with a parity error (not echoed) */
} echo_stats_t;

a429_tx_t g_tx;
a429_beacon_t g_beacon;
a429_monitor_t g_mon;
echo_stats_t g_echo;

static hi3593_config_t s_cfg = {
    BOARD_A429_ACLK_DIV,   /* aclk_div */
    false,                 /* low_speed */
    false,                 /* tx_label_flip */
    false,                 /* tx_hw_parity: parity comes from lib/a429 */
    false,                 /* rx_label_flip */
    false,                 /* rx_parity_check: bit 32 kept, checked in software */
};
static uint32_t s_beacon_words[4];
static bool s_echo = true;
static bool s_quiet = false;
static bool s_show_tx = true;

/* ---- output helpers (the console printf has no %o) */
static void print_octal3(uint8_t v)
{
    console_putc((char)('0' + ((v >> 6) & 3u)));
    console_putc((char)('0' + ((v >> 3) & 7u)));
    console_putc((char)('0' + (v & 7u)));
}

static void print_word(const char *prefix, uint32_t w, bool parity_ok, const char *tag)
{
    console_printf("%s W=%08X L=", prefix, w);
    print_octal3(a429_label(w));
    console_printf(" SDI=%u D=%05X SSM=%u P=%s%s%s\r\n", a429_sdi(w), a429_data(w), a429_ssm(w),
                   parity_ok ? "ok" : "BAD", (tag[0] != '\0') ? " " : "", tag);
}

static void print_config(void)
{
    console_printf("-- config: IC2 speed=%s TFLIP=%u RFLIP=%u beacon=%s echo=%s quiet=%s "
                   "tx_lines=%s --\r\n",
                   s_cfg.low_speed ? "low" : "high", s_cfg.tx_label_flip ? 1u : 0u,
                   s_cfg.rx_label_flip ? 1u : 0u, g_beacon.enabled ? "on" : "off",
                   s_echo ? "on" : "off", s_quiet ? "on" : "off", s_show_tx ? "on" : "off");
}

static void print_stats(void)
{
    console_printf("-- stats: tx sent=%u fifo_full=%u spi_err=%u | beacon frames=%u skipped=%u | "
                   "rx1=%u (parity err %u) rx2=%u (parity err %u) dropped=%u | "
                   "echoed=%u own=%u --\r\n",
                   g_tx.sent, g_tx.fifo_full, g_tx.io_errors, g_beacon.seq, g_beacon.skipped,
                   g_mon.words[0], g_mon.parity_errors[0], g_mon.words[1], g_mon.parity_errors[1],
                   a429_monitor_dropped(&g_mon), g_echo.echoed, g_echo.own_returned);
}

/* ---- IC2 (re)configuration: receive interrupts off while the registers change */
static void apply_config(void)
{
    board_a429_rx_irq(IC2, false);
    io_status_t st = hi3593_configure(board_a429(IC2), &s_cfg);
    hi3593_rxq_clear(board_a429_rxq(IC2, HI3593_RX1));
    hi3593_rxq_clear(board_a429_rxq(IC2, HI3593_RX2));
    board_a429_rx_irq(IC2, true);
    if (st != IO_OK) {
        console_printf("-- ERROR: HI-3593 #2 configuration failed (%d) --\r\n", (int)st);
    }
    print_config();
}

/* ---- echo decision for one received word; returns the tag printed after the word */
static const char *echo_word(uint32_t rx_index, uint32_t word, bool parity_ok)
{
    (void)rx_index;                              /* RX1 and RX2 share the single transmitter */
    if (!parity_ok) {
        g_echo.not_echoed_parity++;
        return "";
    }
    if (a429_beacon_has_label(&g_beacon, a429_label(word))) {
        g_echo.own_returned++;
        return "own";
    }
    if (!s_echo) {
        return "";
    }
    if (!a429_tx_send(&g_tx, word)) {
        return "echo-fifo-full";
    }
    g_echo.echoed++;
    return "echo";
}

/* ---- receive callback: echo, then print */
static void on_word(void *user, uint32_t rx_index, uint32_t word, bool parity_ok)
{
    (void)user;
    const char *tag = echo_word(rx_index, word, parity_ok);

    if (!s_quiet) {
        print_word((rx_index == 0u) ? "RX1" : "RX2", word, parity_ok, tag);
    }
}

/* ---- beacon callback: print every transmitted beacon word */
static void on_beacon_word(void *user, uint32_t word, bool sent)
{
    (void)user;
    if (s_show_tx && !s_quiet) {
        print_word("TX ", word, true, sent ? "beacon" : "beacon-fifo-full");
    }
}

static void handle_console(void)
{
    char c;

    if (!console_getc(&c)) {
        return;
    }
    switch (c) {
    case 'h': s_cfg.low_speed = false; apply_config(); break;
    case 'l': s_cfg.low_speed = true;  apply_config(); break;
    case 't': s_cfg.tx_label_flip = !s_cfg.tx_label_flip; apply_config(); break;
    case 'r': s_cfg.rx_label_flip = !s_cfg.rx_label_flip; apply_config(); break;
    case 'b': g_beacon.enabled = !g_beacon.enabled; print_config(); break;
    case 'e': s_echo = !s_echo; print_config(); break;
    case 'q': s_quiet = !s_quiet; print_config(); break;
    case 'v': s_show_tx = !s_show_tx; print_config(); break;
    case 's': print_stats(); break;
    case 'c': print_config(); break;
    default: break;
    }
}

int main(void)
{
    board_init();

    s_beacon_words[0] = a429_make(COUNTER_LABEL, 1u, 0x00000u, A429_SSM_BNR_NORMAL);
    s_beacon_words[1] = a429_make(0202u, 2u, 0x55555u, 0u);
    s_beacon_words[2] = a429_make(0310u, 0u, 0x2AAAAu, A429_SSM_BNR_NORMAL);
    s_beacon_words[3] = a429_make(0001u, 3u, 0x00001u, 1u);

    a429_tx_init_hi3593(&g_tx, board_a429(IC2));
    a429_beacon_init(&g_beacon, &g_tx, s_beacon_words, 4u, COUNTER_LABEL, BEACON_PERIOD_MS,
                     io_time_ms());
    g_beacon.on_word = on_beacon_word;
    a429_monitor_init_hi3593(&g_mon, board_a429_rxq(IC2, HI3593_RX1), board_a429_rxq(IC2, HI3593_RX2),
                      on_word, 0);

    console_printf("\r\nExample 03: ARINC 429 HI-3593 #2 <-> Ballard USB 429\r\n"
                   "  IC2 TX (TXAOUT/TXBOUT) -> Ballard CH00\r\n"
                   "  Ballard CH12 -> IC2 RX1 (RIN1A/RIN1B), Ballard CH13 -> IC2 RX2 (RIN2A/RIN2B)\r\n"
                   "  Beacon every %u ms: labels 201 (counter) 202 310 001. "
                   "Echo: RX1/RX2 words with correct parity, except own beacon labels.\r\n"
                   "  Keys: h/l speed, t/r label flip, b beacon, e echo, q quiet, v TX lines, "
                   "s stats, c config\r\n",
                   BEACON_PERIOD_MS);
    apply_config();

    for (;;) {
        uint32_t now = io_time_ms();

        a429_beacon_poll(&g_beacon, now);
        a429_monitor_poll(&g_mon);
        board_leds((uint8_t)(((now / 500u) & 1u) | (g_mon.words[0] != 0u ? 0x02u : 0x00u)));
        handle_console();
    }
}
