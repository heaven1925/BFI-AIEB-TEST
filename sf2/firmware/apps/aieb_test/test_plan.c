#include "test_plan.h"
#include "board.h"
#include "board_sf2.h"
#include "console/console.h"
#include "a429ip_tests.h"
#include "hi3593_tests.h"
#include "lib_tests.h"
#include "rs422_tests.h"
#include "sf2/corespi_tests.h"
#include "sf2/coreuart_tests.h"
#include "sf2/mss_spi_tests.h"

#define RS422_FRAMES 50u

/* Operating modes and baud rates for the RS-422 line test */
static const struct {
    board_io_mode_t mode;
    uint32_t baud;
    const char *title;
} s_rs422_runs[] = {
    { BOARD_IO_IRQ,  115200u, "RS-422 lines, interrupt-driven @ 115200" },
    { BOARD_IO_IRQ,  921600u, "RS-422 lines, interrupt-driven @ 921600" },
    { BOARD_IO_POLL, 115200u, "RS-422 lines, polled @ 115200" },
};

/* ------------------------------------------------------------------ libraries */
static void plan_lib(tk_summary_t *sum)
{
    static const tk_case_t cases[] = {
        { "ringbuf (ring buffer)", lib_test_ringbuf, NULL },
        { "a429_word (label, SDI, SSM, parity, BNR, BCD)", lib_test_a429_word, NULL },
    };
    tk_run_suite("Libraries", cases, TK_COUNT(cases), sum);
}

/* ------------------------------------------------------------------ SPI */
/* PL SPI (CORESPI, HI-3593 buses) and MSS SPI internal tests: no cable or device needed,
 * no CS is asserted. */
static void plan_spi(tk_summary_t *sum)
{
    static corespi_fixture_t fx[BOARD_A429_COUNT];
    static const char *const names[BOARD_A429_COUNT] = { "PL SPI #1", "PL SPI #2", "PL SPI #3" };
    static const char *const case_names[BOARD_A429_COUNT][3] = {
        { "PL SPI #1 presence (CORESPI registers, FIFO)", "PL SPI #1 frame count + idle MISO",
          "PL SPI #1 SCK measurement (3 dividers)" },
        { "PL SPI #2 presence (CORESPI registers, FIFO)", "PL SPI #2 frame count + idle MISO",
          "PL SPI #2 SCK measurement (3 dividers)" },
        { "PL SPI #3 presence (CORESPI registers, FIFO)", "PL SPI #3 frame count + idle MISO",
          "PL SPI #3 SCK measurement (3 dividers)" },
    };
    tk_case_t cases[BOARD_A429_COUNT * 3u];
    uint32_t n = 0u;

    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        fx[i] = (corespi_fixture_t){ names[i], board_sf2_a429_corespi(i), board_a429_spi(i),
                                     board_a429_spi_restore };
        cases[n++] = (tk_case_t){ case_names[i][0], corespi_test_presence, &fx[i] };
        cases[n++] = (tk_case_t){ case_names[i][1], corespi_test_frames, &fx[i] };
        cases[n++] = (tk_case_t){ case_names[i][2], corespi_test_sck, &fx[i] };
    }
    tk_run_suite("PL SPI (CORESPI, HI-3593 buses)", cases, n, sum);

    /* MSS SPI_1 reaches no pin; only the MSS SPI block + driver are verified. */
    static const mss_spi_lb_fixture_t lb = { &g_mss_spi1, &g_mss_spi0, NULL };
    const tk_case_t mss[] = {
        { "MSS SPI_1 internal loopback (SPI_1 master <-> SPI_0 slave, 4 modes x 3 speeds)",
          mss_spi_test_internal_loopback, (void *)&lb },
    };
    tk_run_suite("MSS SPI (internal)", mss, TK_COUNT(mss), sum);
}

/* ------------------------------------------------------------------ HI-3593 */
static void plan_a429(tk_summary_t *sum)
{
    static hi3593_fixture_t fx[BOARD_A429_COUNT];
    static hi3593_irq_fixture_t ifx[BOARD_A429_COUNT];
    static const char *const names[BOARD_A429_COUNT] = { "#1", "#2", "#3" };
    static const char *const case_names[BOARD_A429_COUNT][4] = {
        { "HI-3593 #1 presence", "HI-3593 #1 registers + CS isolation",
          "HI-3593 #1 internal loopback (SELFTEST)", "HI-3593 #1 interrupt-driven RX (RxINT -> queue)" },
        { "HI-3593 #2 presence", "HI-3593 #2 registers + CS isolation",
          "HI-3593 #2 internal loopback (SELFTEST)", "HI-3593 #2 interrupt-driven RX (RxINT -> queue)" },
        { "HI-3593 #3 presence", "HI-3593 #3 registers + CS isolation",
          "HI-3593 #3 internal loopback (SELFTEST)", "HI-3593 #3 interrupt-driven RX (RxINT -> queue)" },
    };
    tk_case_t cases[BOARD_A429_COUNT * 4u];
    uint32_t n = 0u;

    console_printf("\r\nHI-3593: PL SPI (CORESPI) %u kHz, mode 0, ACLKDIV 0x%02X; applying MR pulse\r\n",
                   board_a429_spi_hz() / 1000u, BOARD_A429_ACLK_DIV);
    hi3593_hw_reset(board_a429_mr());

    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        fx[i].name = names[i];
        fx[i].dev = board_a429(i);
        fx[i].r1int = board_a429_rxint(i, HI3593_RX1);
        fx[i].r2int = board_a429_rxint(i, HI3593_RX2);
        fx[i].aclk_div = BOARD_A429_ACLK_DIV;
        fx[i].peers = fx;
        fx[i].n_peers = BOARD_A429_COUNT;
        fx[i].present = false;
        ifx[i].base = &fx[i];
        ifx[i].rxq[0] = board_a429_rxq(i, HI3593_RX1);
        ifx[i].rxq[1] = board_a429_rxq(i, HI3593_RX2);
        ifx[i].irq_ctl = board_a429_rx_irq;
        ifx[i].idx = i;
    }
    /* Presence of all three devices first (CS isolation needs all of them), then the rest */
    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        cases[n++] = (tk_case_t){ case_names[i][0], hi3593_test_presence, &fx[i] };
    }
    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        cases[n++] = (tk_case_t){ case_names[i][1], hi3593_test_registers, &fx[i] };
        cases[n++] = (tk_case_t){ case_names[i][2], hi3593_test_selftest, &fx[i] };
        cases[n++] = (tk_case_t){ case_names[i][3], hi3593_test_irq_rx, &ifx[i] };
    }
    tk_run_suite("HI-3593 (ARINC 429)", cases, n, sum);
}

/* ------------------------------------------------------------------ ARINC 429 IP core */
/* FPGA ARINC 429 IP (HI-8596 / HI-8591 path): internal tests only, no cable needed. The line
 * outputs stay at NULL during the internal loopback. */
static void plan_a429ip(tk_summary_t *sum)
{
    static a429ip_fixture_t fx;
    fx = (a429ip_fixture_t){ board_a429ip(), BOARD_A429IP_TX_COUNT, BOARD_A429IP_RX_COUNT,
                             { board_a429ip_rxq(0), board_a429ip_rxq(1), 0, 0 },
                             board_a429ip_rx_irq, false };
    static const tk_case_t cases[] = {
        { "A429 IP presence (ID, CFG, SCRATCH)", a429ip_test_presence, &fx },
        { "A429 IP internal loopback (TX1->RX1, TX2->RX2, 100k + 12.5k, timing)", a429ip_test_loopback, &fx },
        { "A429 IP parity check (PERR, software parity)", a429ip_test_parity, &fx },
        { "A429 IP label filter", a429ip_test_label_filter, &fx },
        { "A429 IP TX FIFO depth / full", a429ip_test_tx_fifo, &fx },
        { "A429 IP interrupt-driven RX (MSS_INT_F2M[4] -> queues)", a429ip_test_irq_rx, &fx },
    };
    tk_run_suite("ARINC 429 IP core (FPGA, HI-8596 / HI-8591 path)", cases, TK_COUNT(cases), sum);
}

/* ------------------------------------------------------------------ RS-422 */
static void plan_rs422(tk_summary_t *sum)
{
    static coreuart_fixture_t cu[BOARD_RS422_COUNT];
    static rs422_fixture_t fx[BOARD_RS422_COUNT];
    static const char *const presence_names[BOARD_RS422_COUNT] = {
        "RS422_2 presence (registers, fractional baud, FIFO)", "RS422_3 presence (registers, fractional baud, FIFO)"
    };
    static const char *const line_names[BOARD_RS422_COUNT] = {
        "RS422_2 interrupt lines (MSS_INT_F2M)", "RS422_3 interrupt lines (MSS_INT_F2M)"
    };
    static const char *const tx_names[BOARD_RS422_COUNT] = { "RS422_2 transmits", "RS422_3 transmits" };
    rs422_port_t ports[BOARD_RS422_COUNT];
    tk_case_t cases[BOARD_RS422_COUNT * 2u];

    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        board_rs422_t c = (board_rs422_t)ch;
        cu[ch] = (coreuart_fixture_t){ board_rs422_name(c), board_sf2_rs422_uart(c),
                                       board_sf2_rs422_rx_irqn(c), board_sf2_rs422_tx_irqn(c) };
        cases[2u * ch] = (tk_case_t){ presence_names[ch], coreuart_test_presence, &cu[ch] };
        cases[2u * ch + 1u] = (tk_case_t){ line_names[ch], coreuart_test_irq_lines, &cu[ch] };
        ports[ch].name = board_rs422_name(c);
        ports[ch].port = board_rs422(c);
    }
    tk_run_suite("CoreUARTapb (FPGA UART)", cases, BOARD_RS422_COUNT * 2u, sum);

    /* Idle line first: a noisy receiver would otherwise look like a false path in discovery */
    static rs422_idle_fixture_t idle;
    idle = (rs422_idle_fixture_t){ ports, BOARD_RS422_COUNT, 50u };
    const tk_case_t idle_case[] = {
        { "RS-422 receivers idle (no data/errors while transmitters are quiet)", rs422_test_idle, &idle },
    };
    console_printf("\r\nRS-422: interrupt-driven, baud %u\r\n", BOARD_RS422_DEFAULT_BAUD);
    tk_run_suite("RS-422 idle line", idle_case, TK_COUNT(idle_case), sum);

    for (uint32_t r = 0; r < TK_COUNT(s_rs422_runs); r++) {
        uint32_t actual = 0u;

        for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
            board_rs422_set_mode((board_rs422_t)ch, s_rs422_runs[r].mode);
            actual = board_rs422_set_baud((board_rs422_t)ch, s_rs422_runs[r].baud);
            fx[ch] = (rs422_fixture_t){ ports, BOARD_RS422_COUNT, ch, actual, RS422_FRAMES };
            cases[ch] = (tk_case_t){ tx_names[ch], rs422_test_tx_paths, &fx[ch] };
        }
        console_printf("\r\nRS-422: %s, baud requested %u, actual %u\r\n",
                       (s_rs422_runs[r].mode == BOARD_IO_IRQ) ? "interrupt-driven" : "polled",
                       s_rs422_runs[r].baud, actual);
        tk_run_suite(s_rs422_runs[r].title, cases, BOARD_RS422_COUNT, sum);
    }

    /* Product setting: interrupt-driven, default baud */
    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        board_rs422_set_mode((board_rs422_t)ch, BOARD_IO_IRQ);
        (void)board_rs422_set_baud((board_rs422_t)ch, BOARD_RS422_DEFAULT_BAUD);
    }
}

tk_summary_t test_plan_run(test_plan_t plan)
{
    tk_summary_t sum = { 0u, 0u, 0u };

    if (plan == PLAN_ALL) {
        plan_lib(&sum);
    }
    if (plan == PLAN_ALL || plan == PLAN_SPI) {
        plan_spi(&sum);
    }
    if (plan == PLAN_ALL || plan == PLAN_A429) {
        plan_a429(&sum);
    }
    if (plan == PLAN_ALL || plan == PLAN_A429IP) {
        plan_a429ip(&sum);
    }
    if (plan == PLAN_ALL || plan == PLAN_RS422) {
        plan_rs422(&sum);
    }
    return sum;
}
