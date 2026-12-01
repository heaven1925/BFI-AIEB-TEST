/*
 * Board layer for the M2S090TS kit + AIEB FPGA design.
 * Pin/address source: aieb_pins.h (<- libero/pins/aieb_sf2_pins.csv).
 */
#include "board.h"
#include "board_sf2.h"
#include "aieb_pins.h"
#include "console/console.h"
#include "sf2/sf2_gpio.h"
#include "sf2/sf2_mmuart.h"
#include "sf2/sf2_time.h"

/* HI-3593 SPI: PL SPI (CORESPI, mode 0 fixed in the FPGA). 100 MHz / 64 = 1.5625 MHz (verified
 * at 1.31 MHz in the STM32 project; safe over the connector). The HI-3593 allows higher rates. */
#define A429_SPI_SCK_HZ    1562500u

/* ---- Console */
static io_serial_t s_console;

/* ---- HI-3593: each device on its own PL SPI bus */
static const addr_t s_a429_spi_base[BOARD_A429_COUNT] = {
    AIEB_A429_1_SPI_BASE, AIEB_A429_2_SPI_BASE, AIEB_A429_3_SPI_BASE
};
static sf2_corespi_t s_a429_cspi[BOARD_A429_COUNT];
static io_spi_bus_t s_a429_spi[BOARD_A429_COUNT];

static const hi3593_t s_a429[BOARD_A429_COUNT] = {
    { { &s_a429_spi[0], SF2_GPIO_PIN(AIEB_A429_1_CS_N) } },
    { { &s_a429_spi[1], SF2_GPIO_PIN(AIEB_A429_2_CS_N) } },
    { { &s_a429_spi[2], SF2_GPIO_PIN(AIEB_A429_3_CS_N) } },
};
static const io_pin_t s_a429_mr = SF2_GPIO_PIN(AIEB_A429_MR);
static const io_pin_t s_a429_rxint[BOARD_A429_COUNT][2] = {
    { SF2_GPIO_PIN(AIEB_A429_1_R1INT), SF2_GPIO_PIN(AIEB_A429_1_R2INT) },
    { SF2_GPIO_PIN(AIEB_A429_2_R1INT), SF2_GPIO_PIN(AIEB_A429_2_R2INT) },
    { SF2_GPIO_PIN(AIEB_A429_3_R1INT), SF2_GPIO_PIN(AIEB_A429_3_R2INT) },
};

/* HI-3593 interrupt-driven receive queues: device x receiver, 64 words (FIFO drained per edge) */
#define A429_RXQ_WORDS     64u
static uint32_t s_a429_rxq_mem[BOARD_A429_COUNT][2][A429_RXQ_WORDS];
static hi3593_rxq_t s_a429_rxq[BOARD_A429_COUNT][2];

/* ---- ARINC 429 IP core: one software queue per receiver, filled by the core's interrupt */
#define A429IP_RXQ_WORDS   128u
static a429ip_t s_a429ip;
static uint32_t s_a429ip_rxq_mem[BOARD_A429IP_RX_COUNT][A429IP_RXQ_WORDS];
static a429ip_rxq_t s_a429ip_rxq[BOARD_A429IP_RX_COUNT];
static a429ip_rxq_t *const s_a429ip_rxq_list[BOARD_A429IP_RX_COUNT] = { &s_a429ip_rxq[0], &s_a429ip_rxq[1] };
#define A429IP_IRQN        FabricIrq4_IRQn

void FabricIrq4_IRQHandler(void) { (void)a429ip_rxq_service(s_a429ip_rxq_list, BOARD_A429IP_RX_COUNT); }

/* ---- RS-422 (CoreUARTapb in the fabric) */
#define RS422_RX_BUF       1024u     /* ~90 ms of buffering at 115200, ~11 ms at 921600 */
#define RS422_TX_BUF       512u
static sf2_coreuart_t s_rs422_uart[BOARD_RS422_COUNT];
static io_serial_t s_rs422[BOARD_RS422_COUNT];
static uint8_t s_rs422_rx_mem[BOARD_RS422_COUNT][RS422_RX_BUF];
static uint8_t s_rs422_tx_mem[BOARD_RS422_COUNT][RS422_TX_BUF];
static const addr_t s_rs422_base[BOARD_RS422_COUNT] = { AIEB_RS422_2_BASE, AIEB_RS422_3_BASE };
static const char *const s_rs422_name[BOARD_RS422_COUNT] = { "RS422_2", "RS422_3" };
/* FPGA: MSS_INT_F2M[0] RS422_2 RX, [1] RS422_3 RX, [2] RS422_2 TX, [3] RS422_3 TX */
static const IRQn_Type s_rs422_rx_irqn[BOARD_RS422_COUNT] = { FabricIrq0_IRQn, FabricIrq1_IRQn };
static const IRQn_Type s_rs422_tx_irqn[BOARD_RS422_COUNT] = { FabricIrq2_IRQn, FabricIrq3_IRQn };

void FabricIrq0_IRQHandler(void) { sf2_coreuart_rx_isr(&s_rs422_uart[BOARD_RS422_2]); }
void FabricIrq1_IRQHandler(void) { sf2_coreuart_rx_isr(&s_rs422_uart[BOARD_RS422_3]); }
void FabricIrq2_IRQHandler(void) { sf2_coreuart_tx_isr(&s_rs422_uart[BOARD_RS422_2]); }
void FabricIrq3_IRQHandler(void) { sf2_coreuart_tx_isr(&s_rs422_uart[BOARD_RS422_3]); }

void board_init(void)
{
    sf2_time_init();

    /* Outputs start in a safe state: LEDs off (active low -> 1), CS_N = 1, MR = 0. */
    sf2_gpio_init(AIEB_GPIO_OUT_MASK, AIEB_A429_INT_MASK, AIEB_LED_MASK | AIEB_A429_CS_N_MASK);

    sf2_mmuart_init(&s_console, &g_mss_uart1, 115200u);
    console_init(&s_console);

    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        (void)sf2_corespi_init(&s_a429_cspi[i], &s_a429_spi[i], s_a429_spi_base[i],
                               AIEB_FABRIC_PCLK_HZ, A429_SPI_SCK_HZ);
    }
    hi3593_hw_reset(&s_a429_mr);
    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        (void)hi3593_rxq_init(&s_a429_rxq[i][0], &s_a429[i], HI3593_RX1, s_a429_rxq_mem[i][0], A429_RXQ_WORDS);
        (void)hi3593_rxq_init(&s_a429_rxq[i][1], &s_a429[i], HI3593_RX2, s_a429_rxq_mem[i][1], A429_RXQ_WORDS);
    }

    /* ARINC 429 IP: every channel off, transmitters at NULL, interrupt off */
    a429ip_init(&s_a429ip, AIEB_A429IP_BASE);
    if (a429ip_probe(&s_a429ip)) {
        a429ip_reset(&s_a429ip);
    }
    for (uint32_t r = 0; r < BOARD_A429IP_RX_COUNT; r++) {
        (void)a429ip_rxq_init(&s_a429ip_rxq[r], &s_a429ip, r, s_a429ip_rxq_mem[r], A429IP_RXQ_WORDS);
    }
    NVIC_DisableIRQ(A429IP_IRQN);
    NVIC_ClearPendingIRQ(A429IP_IRQN);

    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        (void)sf2_coreuart_init(&s_rs422_uart[ch], &s_rs422[ch], s_rs422_base[ch],
                                AIEB_FABRIC_PCLK_HZ, BOARD_RS422_DEFAULT_BAUD);
        board_rs422_set_mode((board_rs422_t)ch, BOARD_IO_IRQ);
    }
}

/* ---- HI-3593 interrupt-driven reception */
static void a429_rx_irq_cb(void *arg)
{
    (void)hi3593_rxq_service((hi3593_rxq_t *)arg);
}

hi3593_rxq_t *board_a429_rxq(uint32_t idx, hi3593_rx_t rx)
{
    return (idx < BOARD_A429_COUNT) ? &s_a429_rxq[idx][(rx == HI3593_RX1) ? 0 : 1] : (hi3593_rxq_t *)0;
}

void board_a429_rx_irq(uint32_t idx, bool enable)
{
    if (idx >= BOARD_A429_COUNT) {
        return;
    }
    for (uint32_t r = 0; r < 2u; r++) {
        uint32_t gpio = s_a429_rxint[idx][r].id;
        if (enable) {
            sf2_gpio_irq_attach(gpio, a429_rx_irq_cb, &s_a429_rxq[idx][r]);
        } else {
            sf2_gpio_irq_detach(gpio);
        }
    }
}

uint32_t board_sf2_a429_rxint_gpio(uint32_t idx, hi3593_rx_t rx)
{
    return (idx < BOARD_A429_COUNT) ? s_a429_rxint[idx][(rx == HI3593_RX1) ? 0 : 1].id : 0u;
}

const io_serial_t *board_console(void)
{
    return &s_console;
}

const hi3593_t *board_a429(uint32_t idx)
{
    return (idx < BOARD_A429_COUNT) ? &s_a429[idx] : (const hi3593_t *)0;
}

const io_spi_bus_t *board_a429_spi(uint32_t idx)
{
    return (idx < BOARD_A429_COUNT) ? &s_a429_spi[idx] : (const io_spi_bus_t *)0;
}

const io_pin_t *board_a429_mr(void)
{
    return &s_a429_mr;
}

const io_pin_t *board_a429_rxint(uint32_t idx, hi3593_rx_t rx)
{
    return (idx < BOARD_A429_COUNT) ? &s_a429_rxint[idx][(rx == HI3593_RX1) ? 0 : 1]
                                    : (const io_pin_t *)0;
}

void board_a429_spi_restore(void)
{
    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        (void)sf2_corespi_set_sck(&s_a429_cspi[i], A429_SPI_SCK_HZ);
    }
}

uint32_t board_a429_spi_hz(void)
{
    return sf2_corespi_sck_hz(&s_a429_cspi[0]);
}

/* ---- ARINC 429 IP core */
const a429ip_t *board_a429ip(void)
{
    return &s_a429ip;
}

a429ip_rxq_t *board_a429ip_rxq(uint32_t rx)
{
    return (rx < BOARD_A429IP_RX_COUNT) ? &s_a429ip_rxq[rx] : (a429ip_rxq_t *)0;
}

void board_a429ip_rx_irq(bool enable)
{
    uint32_t mask = 0u;

    for (uint32_t r = 0; r < BOARD_A429IP_RX_COUNT; r++) {
        mask |= A429IP_IRQ_RX_DATA(r);
    }
    if (enable) {
        a429ip_irq_enable(&s_a429ip, mask);
        NVIC_ClearPendingIRQ(A429IP_IRQN);
        NVIC_EnableIRQ(A429IP_IRQN);
    } else {
        NVIC_DisableIRQ(A429IP_IRQN);
        a429ip_irq_enable(&s_a429ip, 0u);
        NVIC_ClearPendingIRQ(A429IP_IRQN);
    }
}

IRQn_Type board_sf2_a429ip_irqn(void)
{
    return A429IP_IRQN;
}

const io_serial_t *board_rs422(board_rs422_t ch)
{
    return (ch < BOARD_RS422_COUNT) ? &s_rs422[ch] : (const io_serial_t *)0;
}

const char *board_rs422_name(board_rs422_t ch)
{
    return (ch < BOARD_RS422_COUNT) ? s_rs422_name[ch] : "?";
}

void board_rs422_set_mode(board_rs422_t ch, board_io_mode_t mode)
{
    if (ch >= BOARD_RS422_COUNT) {
        return;
    }
    if (mode == BOARD_IO_IRQ) {
        (void)sf2_coreuart_enable_irq(&s_rs422_uart[ch], s_rs422_rx_irqn[ch], s_rs422_tx_irqn[ch],
                                      s_rs422_rx_mem[ch], RS422_RX_BUF,
                                      s_rs422_tx_mem[ch], RS422_TX_BUF);
    } else {
        sf2_coreuart_disable_irq(&s_rs422_uart[ch]);
    }
}

board_io_mode_t board_rs422_mode(board_rs422_t ch)
{
    return (ch < BOARD_RS422_COUNT && s_rs422_uart[ch].irq_mode) ? BOARD_IO_IRQ : BOARD_IO_POLL;
}

IRQn_Type board_sf2_rs422_rx_irqn(board_rs422_t ch)
{
    return s_rs422_rx_irqn[(ch < BOARD_RS422_COUNT) ? ch : 0];
}

IRQn_Type board_sf2_rs422_tx_irqn(board_rs422_t ch)
{
    return s_rs422_tx_irqn[(ch < BOARD_RS422_COUNT) ? ch : 0];
}

uint32_t board_rs422_set_baud(board_rs422_t ch, uint32_t baud)
{
    if (ch >= BOARD_RS422_COUNT || sf2_coreuart_set_baud(&s_rs422_uart[ch], baud) != IO_OK) {
        return 0u;
    }
    return s_rs422_uart[ch].baud_actual;
}

void board_leds(uint8_t on_mask)
{
    /* Active low: write 0 for each LED to be lit. */
    sf2_gpio_write_masked(AIEB_LED_MASK, (uint32_t)(uint8_t)~on_mask);
}

/* ---- SF2-specific access (board_sf2.h) */
sf2_corespi_t *board_sf2_a429_corespi(uint32_t idx)
{
    return (idx < BOARD_A429_COUNT) ? &s_a429_cspi[idx] : (sf2_corespi_t *)0;
}

sf2_coreuart_t *board_sf2_rs422_uart(board_rs422_t ch)
{
    return (ch < BOARD_RS422_COUNT) ? &s_rs422_uart[ch] : (sf2_coreuart_t *)0;
}
