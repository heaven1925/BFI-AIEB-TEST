/*
 * Example 05: ARINC 429 - FPGA ARINC 429 IP core + HI-8596 / HI-8591 <-> Ballard USB 429
 *
 * The ARINC 429 protocol (bit timing, word assembly, parity, FIFOs) runs in the FPGA IP core
 * (libero/external/a429_ipcore); the HI-8596 / HI-8591 are only the line driver / receiver.
 * Wiring (UA1420), all four lines at the same time:
 *   Ballard CH12 TX+/TX- (HD44 pins 31/32) -> HI-8591 #1 RINA/RINB   (IP RX1)
 *   Ballard CH13 TX+/TX- (HD44 pins 33/34) -> HI-8591 #2 RINA/RINB   (IP RX2)
 *   HI-8596 #1 TXAOUT/TXBOUT               -> Ballard CH00 RX+/RX- (pins 2/17)   (IP TX1)
 *   HI-8596 #2 TXAOUT/TXBOUT               -> Ballard CH01 RX+/RX- (pins 3/18)   (IP TX2)
 *   Ballard GND (pin 1, 14 or 29)          -  AIEB GND
 *
 *   BEACON: every BEACON_PERIOD_MS each transmitter sends four words built with lib/a429:
 *             TX1: labels 201 (counter), 202, 310, 001     TX2: labels 221 (counter), 222, 330, 003
 *           Every transmitted beacon word is printed:  "TX1 W=E002E581 L=201 ... P=ok beacon"
 *   RX:     words received by RX1 / RX2 (core interrupt -> queues) are decoded with lib/a429 and
 *           printed:  "RX1 W=E00001A2 L=105 SDI=1 D=00000 SSM=3 P=ok echo"
 *   ECHO:   a word received on RXn with correct parity is transmitted back unchanged on TXn,
 *           except words that carry a beacon label of this board (tag "own"): those are the
 *           board's own words sent back by the Ballard echo (no echo ping-pong).
 *
 * Console keys:  h / l = high / low speed (all channels; also drives the HI-8596 SLP pins)
 *                b = beacon on/off   e = echo on/off   q = quiet   v = TX lines on/off
 *                k = internal loopback on/off (TXn -> RXn inside the FPGA, lines held at NULL)
 *                s = counters   c = configuration
 * The host-side test (tools/ballard/aieb_a429ip_link_test.py) drives these keys.
 *
 * Debugger: g_tx[], g_beacon[], g_mon and g_echo hold the counters; on_word() runs for every
 * received word. FPGA design: aieb_top with the ARINC 429 IP core (APB slot 5, 0x50005000).
 */
#include "a429/a429_word.h"
#include "a429link/a429_beacon.h"
#include "a429link/a429_monitor.h"
#include "a429link/a429_tx.h"
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"

#define NCH                 2u        /* TX1/RX1 and TX2/RX2 */
#define BEACON_PERIOD_MS    100u

typedef struct {
    uint32_t echoed;            /* words sent back */
    uint32_t own_returned;      /* own beacon words received back (not echoed) */
    uint32_t not_echoed_parity; /* words with a parity error (not echoed) */
} echo_stats_t;

a429_tx_t g_tx[NCH];
a429_beacon_t g_beacon[NCH];
a429_monitor_t g_mon;
echo_stats_t g_echo;

static const uint8_t s_counter_label[NCH] = { 0201u, 0221u };
static uint32_t s_beacon_words[NCH][4];
static bool s_high_speed = true;
static bool s_echo = true;
static bool s_quiet = false;
static bool s_show_tx = true;
static bool s_loopback = false;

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
    console_printf("-- config: A429 IP speed=%s beacon=%s echo=%s quiet=%s tx_lines=%s loopback=%s --\r\n",
                   s_high_speed ? "high" : "low", g_beacon[0].enabled ? "on" : "off",
                   s_echo ? "on" : "off", s_quiet ? "on" : "off", s_show_tx ? "on" : "off",
                   s_loopback ? "on" : "off");
}

static void print_stats(void)
{
    const a429ip_rxq_t *q1 = board_a429ip_rxq(0);
    const a429ip_rxq_t *q2 = board_a429ip_rxq(1);

    console_printf("-- stats: tx1 sent=%u fifo_full=%u tx2 sent=%u fifo_full=%u | beacon frames=%u/%u "
                   "skipped=%u/%u | rx1=%u (parity err %u, frame err %u, ovf %u) "
                   "rx2=%u (parity err %u, frame err %u, ovf %u) dropped=%u | echoed=%u own=%u --\r\n",
                   g_tx[0].sent, g_tx[0].fifo_full, g_tx[1].sent, g_tx[1].fifo_full,
                   g_beacon[0].seq, g_beacon[1].seq, g_beacon[0].skipped, g_beacon[1].skipped,
                   g_mon.words[0], g_mon.parity_errors[0], q1->err_frame, q1->err_overflow,
                   g_mon.words[1], g_mon.parity_errors[1], q2->err_frame, q2->err_overflow,
                   a429_monitor_dropped(&g_mon), g_echo.echoed, g_echo.own_returned);
}

/* ---- IP core (re)configuration: receive interrupt off while the registers change */
static void apply_config(void)
{
    const a429ip_t *d = board_a429ip();
    const a429ip_tx_config_t tx = { s_high_speed, false, 4u };   /* parity from lib/a429 */
    const a429ip_rx_config_t rx = { s_high_speed, false };       /* parity checked in software */

    board_a429ip_rx_irq(false);
    a429ip_set_loopback(d, s_loopback);
    for (uint32_t ch = 0; ch < NCH; ch++) {
        a429ip_tx_enable(d, ch, &tx);
        a429ip_rx_enable(d, ch, &rx);
        a429ip_rxq_clear(board_a429ip_rxq(ch));
    }
    board_a429ip_rx_irq(true);
    print_config();
}

static bool own_label(uint8_t label)
{
    for (uint32_t ch = 0; ch < NCH; ch++) {
        if (a429_beacon_has_label(&g_beacon[ch], label)) {
            return true;
        }
    }
    return false;
}

/* ---- echo decision for one received word; returns the tag printed after the word */
static const char *echo_word(uint32_t rx_index, uint32_t word, bool parity_ok)
{
    if (!parity_ok) {
        g_echo.not_echoed_parity++;
        return "";
    }
    if (own_label(a429_label(word))) {
        g_echo.own_returned++;
        return "own";
    }
    if (!s_echo) {
        return "";
    }
    if (!a429_tx_send(&g_tx[rx_index], word)) {                 /* RXn -> TXn */
        return "echo-fifo-full";
    }
    g_echo.echoed++;
    return "echo";
}

/* ---- receive callback: echo, then print */
static void on_word(void *user, uint32_t rx_index, uint32_t word, bool parity_ok)
{
    static const char *const names[NCH] = { "RX1", "RX2" };
    const char *tag = echo_word(rx_index, word, parity_ok);

    (void)user;
    if (!s_quiet) {
        print_word(names[rx_index], word, parity_ok, tag);
    }
}

/* ---- beacon callback: print every transmitted beacon word */
static void on_beacon_word(void *user, uint32_t word, bool sent)
{
    if (s_show_tx && !s_quiet) {
        print_word((const char *)user, word, true, sent ? "beacon" : "beacon-fifo-full");
    }
}

static void handle_console(void)
{
    char c;

    if (!console_getc(&c)) {
        return;
    }
    switch (c) {
    case 'h': s_high_speed = true;  apply_config(); break;
    case 'l': s_high_speed = false; apply_config(); break;
    case 'k': s_loopback = !s_loopback; apply_config(); break;
    case 'b':
        for (uint32_t ch = 0; ch < NCH; ch++) {
            g_beacon[ch].enabled = !g_beacon[ch].enabled;
        }
        print_config();
        break;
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
    static const char *const tx_names[NCH] = { "TX1", "TX2" };
    a429ip_rxq_t *queues[NCH];

    board_init();

    s_beacon_words[0][0] = a429_make(0201u, 1u, 0x00000u, A429_SSM_BNR_NORMAL);
    s_beacon_words[0][1] = a429_make(0202u, 2u, 0x55555u, 0u);
    s_beacon_words[0][2] = a429_make(0310u, 0u, 0x2AAAAu, A429_SSM_BNR_NORMAL);
    s_beacon_words[0][3] = a429_make(0001u, 3u, 0x00001u, 1u);
    s_beacon_words[1][0] = a429_make(0221u, 2u, 0x00000u, A429_SSM_BNR_NORMAL);
    s_beacon_words[1][1] = a429_make(0222u, 1u, 0x33333u, 0u);
    s_beacon_words[1][2] = a429_make(0330u, 0u, 0x0CCCCu, A429_SSM_BNR_NORMAL);
    s_beacon_words[1][3] = a429_make(0003u, 3u, 0x00003u, 1u);

    console_printf("\r\nExample 05: ARINC 429 FPGA IP core (HI-8596 / HI-8591) <-> Ballard USB 429\r\n");
    if (!a429ip_probe(board_a429ip())) {
        console_printf("-- ERROR: ARINC 429 IP core not found (ID 0x%08X): program the FPGA with the "
                       "aieb_top design that contains the IP core --\r\n", a429ip_id(board_a429ip()));
    }

    for (uint32_t ch = 0; ch < NCH; ch++) {
        a429_tx_init_a429ip(&g_tx[ch], board_a429ip(), ch);
        /* the second transmitter starts half a period later: the two lines do not burst together */
        a429_beacon_init(&g_beacon[ch], &g_tx[ch], s_beacon_words[ch], 4u, s_counter_label[ch],
                         BEACON_PERIOD_MS, io_time_ms() + ch * (BEACON_PERIOD_MS / 2u));
        g_beacon[ch].on_word = on_beacon_word;
        g_beacon[ch].user = (void *)tx_names[ch];
        queues[ch] = board_a429ip_rxq(ch);
    }
    a429_monitor_init_a429ip(&g_mon, queues, NCH, on_word, 0);

    console_printf("  TX1 -> HI-8596 #1 -> Ballard CH00, TX2 -> HI-8596 #2 -> Ballard CH01\r\n"
                   "  Ballard CH12 -> HI-8591 #1 -> RX1, Ballard CH13 -> HI-8591 #2 -> RX2\r\n"
                   "  Beacon every %u ms: TX1 labels 201 (counter) 202 310 001, TX2 labels 221 (counter) "
                   "222 330 003. Echo: RXn -> TXn, except own beacon labels.\r\n"
                   "  Keys: h/l speed, b beacon, e echo, q quiet, v TX lines, k internal loopback, "
                   "s stats, c config\r\n", BEACON_PERIOD_MS);
    apply_config();

    for (;;) {
        uint32_t now = io_time_ms();

        for (uint32_t ch = 0; ch < NCH; ch++) {
            a429_beacon_poll(&g_beacon[ch], now);
        }
        a429_monitor_poll(&g_mon);
        board_leds((uint8_t)(((now / 500u) & 1u) | (g_mon.words[0] != 0u ? 0x02u : 0x00u) |
                             (g_mon.words[1] != 0u ? 0x04u : 0x00u)));
        handle_console();
    }
}
