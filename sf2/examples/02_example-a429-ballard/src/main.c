/*
 * Example 02: ARINC 429 - AIEB HI-3593 #1 <-> Ballard USB 429
 *
 * Wiring (UA1420):  Ballard CH12 TX+/TX- (pins 31/32) -> HI-3593 #1 RIN1A/RIN1B
 *                   HI-3593 #1 TXAOUT/TXBOUT          -> Ballard CH00 RX+/RX- (pins 2/17)
 *                   GND (pin 1, 14 or 29)             -  AIEB GND
 *
 *   BEACON: every BEACON_PERIOD_MS the HI-3593 transmits a table of four words built with
 *           lib/a429 (labels 201, 202, 310 and 001 octal). Label 201 carries a running counter.
 *   RX:     words received on RX1/RX2 (interrupt-driven, RxINT -> queue) are decoded with
 *           lib/a429 and printed to the console (MMUART_1, 115200 8N1):
 *             "RX1 W=8C00A281 L=201 SDI=1 D=00028 SSM=0 P=ok"
 *   ECHO:   every word received on RX1 with correct parity is transmitted back unchanged.
 *
 * Console keys:  h / l = high / low speed      t / r = toggle TFLIP / RFLIP (label bit order)
 *                b = beacon on/off   e = echo on/off   q = quiet (no RX lines)   s = counters
 *                c = print the current configuration
 * The host-side test (tools/ballard/aieb_a429_link_test.py) drives these keys.
 *
 * Debugger: g_tx, g_beacon and g_mon hold the counters; on_word() runs for every received word.
 * The FPGA design is unchanged (aieb_top).
 */
#include "a429/a429_word.h"
#include "a429_beacon.h"
#include "a429_monitor.h"
#include "a429_tx.h"
#include "board.h"
#include "console/console.h"
#include "io/io_time.h"

#define A429_IDX            0u        /* HI-3593 #1 */
#define BEACON_PERIOD_MS    100u
#define COUNTER_LABEL       0201u

a429_tx_t g_tx;
a429_beacon_t g_beacon;
a429_monitor_t g_mon;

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

/* ---- output helpers (the console printf has no %o) */
static void print_octal3(uint8_t v)
{
    console_putc((char)('0' + ((v >> 6) & 3u)));
    console_putc((char)('0' + ((v >> 3) & 7u)));
    console_putc((char)('0' + (v & 7u)));
}

static void print_word(const char *prefix, uint32_t w, bool parity_ok)
{
    console_printf("%s W=%08X L=", prefix, w);
    print_octal3(a429_label(w));
    console_printf(" SDI=%u D=%05X SSM=%u P=%s\r\n", a429_sdi(w), a429_data(w), a429_ssm(w),
                   parity_ok ? "ok" : "BAD");
}

static void print_config(void)
{
    console_printf("-- config: speed=%s TFLIP=%u RFLIP=%u beacon=%s echo=%s quiet=%s --\r\n",
                   s_cfg.low_speed ? "low" : "high", s_cfg.tx_label_flip ? 1u : 0u,
                   s_cfg.rx_label_flip ? 1u : 0u, g_beacon.enabled ? "on" : "off",
                   s_echo ? "on" : "off", s_quiet ? "on" : "off");
}

/* ---- device (re)configuration: receive interrupts off while the registers change */
static void apply_config(void)
{
    board_a429_rx_irq(A429_IDX, false);
    io_status_t st = hi3593_configure(board_a429(A429_IDX), &s_cfg);
    hi3593_rxq_clear(board_a429_rxq(A429_IDX, HI3593_RX1));
    hi3593_rxq_clear(board_a429_rxq(A429_IDX, HI3593_RX2));
    board_a429_rx_irq(A429_IDX, true);
    if (st != IO_OK) {
        console_printf("-- ERROR: HI-3593 #%u configuration failed (%d) --\r\n", A429_IDX + 1u, (int)st);
    }
    print_config();
}

/* ---- receive callback: print and echo */
static void on_word(void *user, uint32_t rx_index, uint32_t word, bool parity_ok)
{
    (void)user;
    if (!s_quiet) {
        print_word((rx_index == 0u) ? "RX1" : "RX2", word, parity_ok);
    }
    if (s_echo && rx_index == 0u && parity_ok) {
        (void)a429_tx_send(&g_tx, word);
    }
}

static void print_stats(void)
{
    console_printf("-- stats: tx sent=%u fifo_full=%u spi_err=%u | beacon frames=%u skipped=%u | "
                   "rx1=%u (parity err %u) rx2=%u (parity err %u) dropped=%u --\r\n",
                   g_tx.sent, g_tx.fifo_full, g_tx.spi_errors, g_beacon.seq, g_beacon.skipped,
                   g_mon.words[0], g_mon.parity_errors[0], g_mon.words[1], g_mon.parity_errors[1],
                   a429_monitor_dropped(&g_mon));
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

    a429_tx_init(&g_tx, board_a429(A429_IDX));
    a429_beacon_init(&g_beacon, &g_tx, s_beacon_words, 4u, COUNTER_LABEL, BEACON_PERIOD_MS,
                     io_time_ms());
    a429_monitor_init(&g_mon, board_a429_rxq(A429_IDX, HI3593_RX1),
                      board_a429_rxq(A429_IDX, HI3593_RX2), on_word, 0);

    console_printf("\r\nExample 02: ARINC 429 HI-3593 #%u <-> Ballard. Beacon every %u ms (labels 201 "
                   "202 310 001). Keys: h/l speed, t/r label flip, b beacon, e echo, q quiet, s stats, c config\r\n",
                   A429_IDX + 1u, BEACON_PERIOD_MS);
    apply_config();

    for (;;) {
        uint32_t now = io_time_ms();

        a429_beacon_poll(&g_beacon, now);
        a429_monitor_poll(&g_mon);
        board_leds((uint8_t)(((now / 500u) & 1u) | (g_mon.words[0] != 0u ? 0x02u : 0x00u)));
        handle_console();
    }
}
