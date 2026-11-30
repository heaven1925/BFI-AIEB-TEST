#include "test_plan.h"
#include "board.h"
#include "board_sf2.h"
#include "console/console.h"
#include "hi3593_tests.h"
#include "lib_tests.h"
#include "rs422_tests.h"
#include "spi_bus_tests.h"
#include "sf2/coreuart_tests.h"
#include "sf2/mss_spi_tests.h"

#define RS422_FRAMES 50u

/* RS-422 hat testinin denendigi calisma bicimleri ve hizlar */
static const struct {
    board_io_mode_t mode;
    uint32_t baud;
    const char *title;
} s_rs422_runs[] = {
    { BOARD_IO_IRQ,  115200u, "RS-422 hatlari, kesmeli @ 115200" },
    { BOARD_IO_IRQ,  921600u, "RS-422 hatlari, kesmeli @ 921600" },
    { BOARD_IO_POLL, 115200u, "RS-422 hatlari, yoklamali @ 115200" },
};

/* ------------------------------------------------------------------ kutuphaneler */
static void plan_lib(tk_summary_t *sum)
{
    static const tk_case_t cases[] = {
        { "ringbuf (halka tampon)", lib_test_ringbuf, NULL },
        { "a429_word (etiket, SDI, SSM, parite, BNR, BCD)", lib_test_a429_word, NULL },
    };
    tk_run_suite("Kutuphaneler", cases, TK_COUNT(cases), sum);
}

/* ------------------------------------------------------------------ SPI */
static void plan_spi(tk_summary_t *sum)
{
    static const mss_spi_lb_fixture_t lb = { &g_mss_spi1, &g_mss_spi0, board_a429_spi_restore };
    spi_bus_fixture_t bridge = { board_a429_spi(), "J38-2 (MOSI) <-> J38-3 (MISO)" };
    const tk_case_t cases[] = {
        { "MSS SPI_1 ic loopback (SPI_1 ana <-> SPI_0 bagimli, 4 mod x 3 hiz)",
          mss_spi_test_internal_loopback, (void *)&lb },
        { "SPI_1 pinleri: MOSI-MISO koprusu (FPGA -> J38)", spi_bus_test_mosi_miso_bridge, &bridge },
    };
    tk_run_suite("MSS SPI", cases, TK_COUNT(cases), sum);
}

/* ------------------------------------------------------------------ HI-3593 */
static void plan_a429(tk_summary_t *sum)
{
    static hi3593_fixture_t fx[BOARD_A429_COUNT];
    static hi3593_irq_fixture_t ifx[BOARD_A429_COUNT];
    static const char *const names[BOARD_A429_COUNT] = { "#1", "#2", "#3" };
    static const char *const case_names[BOARD_A429_COUNT][4] = {
        { "HI-3593 #1 varlik", "HI-3593 #1 yazmaclar + CS yalitimi",
          "HI-3593 #1 ic loopback (SELFTEST)", "HI-3593 #1 kesmeli alim (RxINT -> kuyruk)" },
        { "HI-3593 #2 varlik", "HI-3593 #2 yazmaclar + CS yalitimi",
          "HI-3593 #2 ic loopback (SELFTEST)", "HI-3593 #2 kesmeli alim (RxINT -> kuyruk)" },
        { "HI-3593 #3 varlik", "HI-3593 #3 yazmaclar + CS yalitimi",
          "HI-3593 #3 ic loopback (SELFTEST)", "HI-3593 #3 kesmeli alim (RxINT -> kuyruk)" },
    };
    tk_case_t cases[BOARD_A429_COUNT * 4u];
    uint32_t n = 0u;

    console_printf("\r\nHI-3593: SPI_1 %u kHz, mod 0, ACLKDIV 0x%02X; MR darbesi uygulaniyor\r\n",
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
    /* Once uc entegrenin varligi (CS yalitimi icin hepsi bilinmeli), sonra digerleri */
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

/* ------------------------------------------------------------------ RS-422 */
static void plan_rs422(tk_summary_t *sum)
{
    static coreuart_fixture_t cu[BOARD_RS422_COUNT];
    static rs422_fixture_t fx[BOARD_RS422_COUNT];
    static const char *const presence_names[BOARD_RS422_COUNT] = {
        "RS422_2 varlik (yazmaclar, kesirli baud, FIFO)", "RS422_3 varlik (yazmaclar, kesirli baud, FIFO)"
    };
    static const char *const line_names[BOARD_RS422_COUNT] = {
        "RS422_2 kesme hatlari (MSS_INT_F2M)", "RS422_3 kesme hatlari (MSS_INT_F2M)"
    };
    static const char *const tx_names[BOARD_RS422_COUNT] = { "RS422_2 gonderir", "RS422_3 gonderir" };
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

    for (uint32_t r = 0; r < TK_COUNT(s_rs422_runs); r++) {
        uint32_t actual = 0u;

        for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
            board_rs422_set_mode((board_rs422_t)ch, s_rs422_runs[r].mode);
            actual = board_rs422_set_baud((board_rs422_t)ch, s_rs422_runs[r].baud);
            fx[ch] = (rs422_fixture_t){ ports, BOARD_RS422_COUNT, ch, actual, RS422_FRAMES };
            cases[ch] = (tk_case_t){ tx_names[ch], rs422_test_tx_paths, &fx[ch] };
        }
        console_printf("\r\nRS-422: %s, baud istenen %u, gercek %u\r\n",
                       (s_rs422_runs[r].mode == BOARD_IO_IRQ) ? "kesmeli" : "yoklamali",
                       s_rs422_runs[r].baud, actual);
        tk_run_suite(s_rs422_runs[r].title, cases, BOARD_RS422_COUNT, sum);
    }

    /* Urun ayari: kesmeli, varsayilan baud */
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
    if (plan == PLAN_ALL || plan == PLAN_RS422) {
        plan_rs422(&sum);
    }
    return sum;
}
