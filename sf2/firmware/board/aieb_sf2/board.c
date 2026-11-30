/*
 * M2S090TS kiti + AIEB FPGA tasarimi icin kart katmani.
 * Pin/adres kaynagi: aieb_pins.h (<- libero/pins/aieb_sf2_pins.csv).
 */
#include "board.h"
#include "board_sf2.h"
#include "aieb_pins.h"
#include "console/console.h"
#include "sf2/sf2_gpio.h"
#include "sf2/sf2_mmuart.h"
#include "sf2/sf2_time.h"

/* HI-3593 SPI: mod 0. APB_1 100 MHz / 64 = 1.56 MHz (STM32 projesinde 1.31 MHz ile dogrulandi;
 * kablolu baglantida guvenli). HI-3593 veri sayfasi daha yuksek hizlara izin verir. */
#define A429_SPI_CLK_DIV   64u

/* ---- Konsol */
static io_serial_t s_console;

/* ---- HI-3593 */
static const sf2_spi_cfg_t s_a429_spi_cfg = { &g_mss_spi1, MSS_SPI_MODE0, A429_SPI_CLK_DIV };
static io_spi_bus_t s_a429_spi;

static const hi3593_t s_a429[BOARD_A429_COUNT] = {
    { { &s_a429_spi, SF2_GPIO_PIN(AIEB_A429_1_CS_N) } },
    { { &s_a429_spi, SF2_GPIO_PIN(AIEB_A429_2_CS_N) } },
    { { &s_a429_spi, SF2_GPIO_PIN(AIEB_A429_3_CS_N) } },
};
static const io_pin_t s_a429_mr = SF2_GPIO_PIN(AIEB_A429_MR);
static const io_pin_t s_a429_rxint[BOARD_A429_COUNT][2] = {
    { SF2_GPIO_PIN(AIEB_A429_1_R1INT), SF2_GPIO_PIN(AIEB_A429_1_R2INT) },
    { SF2_GPIO_PIN(AIEB_A429_2_R1INT), SF2_GPIO_PIN(AIEB_A429_2_R2INT) },
    { SF2_GPIO_PIN(AIEB_A429_3_R1INT), SF2_GPIO_PIN(AIEB_A429_3_R2INT) },
};

/* HI-3593 kesmeli alim kuyruklari: entegre x alici, 64 kelime (kenar basina FIFO bosaltilir) */
#define A429_RXQ_WORDS     64u
static uint32_t s_a429_rxq_mem[BOARD_A429_COUNT][2][A429_RXQ_WORDS];
static hi3593_rxq_t s_a429_rxq[BOARD_A429_COUNT][2];

/* ---- RS-422 (fabric'teki CoreUARTapb) */
#define RS422_RX_BUF       1024u     /* 115200'de ~90 ms, 921600'de ~11 ms tampon */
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

    /* Cikislar guvenli degerle acilir: LED'ler sonuk (aktif dusuk -> 1), CS_N = 1, MR = 0. */
    sf2_gpio_init(AIEB_GPIO_OUT_MASK, AIEB_A429_INT_MASK, AIEB_LED_MASK | AIEB_A429_CS_N_MASK);

    sf2_mmuart_init(&s_console, &g_mss_uart1, 115200u);
    console_init(&s_console);

    sf2_spi_bus_init(&s_a429_spi, &s_a429_spi_cfg);
    hi3593_hw_reset(&s_a429_mr);
    for (uint32_t i = 0; i < BOARD_A429_COUNT; i++) {
        (void)hi3593_rxq_init(&s_a429_rxq[i][0], &s_a429[i], HI3593_RX1, s_a429_rxq_mem[i][0], A429_RXQ_WORDS);
        (void)hi3593_rxq_init(&s_a429_rxq[i][1], &s_a429[i], HI3593_RX2, s_a429_rxq_mem[i][1], A429_RXQ_WORDS);
    }

    for (uint32_t ch = 0; ch < BOARD_RS422_COUNT; ch++) {
        (void)sf2_coreuart_init(&s_rs422_uart[ch], &s_rs422[ch], s_rs422_base[ch],
                                AIEB_FABRIC_PCLK_HZ, BOARD_RS422_DEFAULT_BAUD);
        board_rs422_set_mode((board_rs422_t)ch, BOARD_IO_IRQ);
    }
}

/* ---- HI-3593 kesmeli alim */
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

const io_spi_bus_t *board_a429_spi(void)
{
    return &s_a429_spi;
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
    sf2_spi_bus_init(&s_a429_spi, &s_a429_spi_cfg);
}

uint32_t board_a429_spi_hz(void)
{
    return sf2_spi_sck_hz(&s_a429_spi_cfg);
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
    /* Aktif dusuk: yanacak LED'in biti 0 yazilir. */
    sf2_gpio_write_masked(AIEB_LED_MASK, (uint32_t)(uint8_t)~on_mask);
}

/* ---- SF2'ye ozgu erisim (board_sf2.h) */
const sf2_spi_cfg_t *board_sf2_a429_spi_cfg(void)
{
    return &s_a429_spi_cfg;
}

sf2_coreuart_t *board_sf2_rs422_uart(board_rs422_t ch)
{
    return (ch < BOARD_RS422_COUNT) ? &s_rs422_uart[ch] : (sf2_coreuart_t *)0;
}
