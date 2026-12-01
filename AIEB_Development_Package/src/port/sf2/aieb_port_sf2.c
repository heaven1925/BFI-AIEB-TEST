/**
 * @file aieb_port_sf2.c
 * @brief SmartFusion2 port of the AIEB HAL: composition of the board objects and interrupt
 *        routing. Derived from the hardware-validated baseline board layer
 *        (BFI-AIEB-SF2-TEST firmware/board/aieb_sf2/board.c).
 * @requirement AIEB-IF-REQ-0001
 */
#include "aieb_port_sf2.h"
#include "aieb_board_sf2.h"
#include "aieb_hal.h"
#include "sf2/sf2_corespi.h"
#include "sf2/sf2_coreuart.h"
#include "sf2/sf2_gpio.h"
#include "sf2/sf2_mmuart.h"
#include "sf2/sf2_time.h"

#define NDEV  AIEB_HAL_A429_SPI_DEVICES
#define NRS   AIEB_HAL_RS422_CHANNELS

/* ---- Console */
static io_serial_t s_console;

/* ---- HI-3593: one PL SPI bus per device, chip select by GPIO */
static const addr_t s_spi_base[NDEV] = {
    AIEB_FPGA_A429_SPI_1_BASE, AIEB_FPGA_A429_SPI_2_BASE, AIEB_FPGA_A429_SPI_3_BASE
};
static sf2_corespi_t s_cspi[NDEV];
static io_spi_bus_t s_spi_bus[NDEV];
static io_spi_dev_t s_spi_dev[NDEV];
static const uint32_t s_cs_gpio[NDEV] = {
    AIEB_BOARD_A429_1_CS_GPIO, AIEB_BOARD_A429_2_CS_GPIO, AIEB_BOARD_A429_3_CS_GPIO
};
static const io_pin_t s_mr = SF2_GPIO_PIN(AIEB_BOARD_A429_MR_GPIO);
static const uint32_t s_rxint_gpio[NDEV][2] = {
    { AIEB_BOARD_A429_1_R1INT_GPIO, AIEB_BOARD_A429_1_R2INT_GPIO },
    { AIEB_BOARD_A429_2_R1INT_GPIO, AIEB_BOARD_A429_2_R2INT_GPIO },
    { AIEB_BOARD_A429_3_R1INT_GPIO, AIEB_BOARD_A429_3_R2INT_GPIO },
};

/* ---- RS-422: CoreUARTapb, interrupt-driven */
static sf2_coreuart_t s_uart[NRS];
static io_serial_t s_rs422[NRS];
static uint8_t s_rs422_rx_mem[NRS][AIEB_BOARD_RS422_RX_BUF];
static uint8_t s_rs422_tx_mem[NRS][AIEB_BOARD_RS422_TX_BUF];
static const addr_t s_rs422_base[NRS] = { AIEB_BOARD_RS422_2_BASE, AIEB_BOARD_RS422_3_BASE };
static const IRQn_Type s_rs422_rx_irqn[NRS] = {
    (IRQn_Type)(FabricIrq0_IRQn + AIEB_FPGA_IRQ_RS422_2_UART_RX),
    (IRQn_Type)(FabricIrq0_IRQn + AIEB_FPGA_IRQ_RS422_3_UART_RX),
};
static const IRQn_Type s_rs422_tx_irqn[NRS] = {
    (IRQn_Type)(FabricIrq0_IRQn + AIEB_FPGA_IRQ_RS422_2_UART_TX),
    (IRQn_Type)(FabricIrq0_IRQn + AIEB_FPGA_IRQ_RS422_3_UART_TX),
};

#define A429_PL_IRQN  ((IRQn_Type)(FabricIrq0_IRQn + AIEB_BOARD_A429_PL_IRQ))

/* ------------------------------------------------------------------ interrupt handlers
 * (override the weak vectors of the startup file) */
void FabricIrq0_IRQHandler(void);
void FabricIrq1_IRQHandler(void);
void FabricIrq2_IRQHandler(void);
void FabricIrq3_IRQHandler(void);
void FabricIrq4_IRQHandler(void);

void FabricIrq0_IRQHandler(void) { sf2_coreuart_rx_isr(&s_uart[0]); }
void FabricIrq1_IRQHandler(void) { sf2_coreuart_rx_isr(&s_uart[1]); }
void FabricIrq2_IRQHandler(void) { sf2_coreuart_tx_isr(&s_uart[0]); }
void FabricIrq3_IRQHandler(void) { sf2_coreuart_tx_isr(&s_uart[1]); }
void FabricIrq4_IRQHandler(void) { aieb_hal_a429_pl_isr(); }

/* GPIO callback argument: device * 2 + receiver */
/* @requirement AIEB-IF-REQ-0007 */
static void rxint_cb(void *arg)
{
    uint32_t idx = (uint32_t)(uintptr_t)arg;

    aieb_hal_a429_spi_rx_isr(idx / 2u, idx % 2u);
}

/* ------------------------------------------------------------------ port hooks */
static void a429_spi_rx_irq_enable(uint32_t device, uint32_t receiver, bool enable)
{
    if (device >= NDEV || receiver >= 2u) {
        return;
    }
    if (enable) {
        sf2_gpio_irq_attach(s_rxint_gpio[device][receiver], rxint_cb,
                            (void *)(uintptr_t)(device * 2u + receiver));
    } else {
        sf2_gpio_irq_detach(s_rxint_gpio[device][receiver]);
    }
}

static void a429_pl_irq_enable(bool enable)
{
    if (enable) {
        NVIC_ClearPendingIRQ(A429_PL_IRQN);
        NVIC_EnableIRQ(A429_PL_IRQN);
    } else {
        NVIC_DisableIRQ(A429_PL_IRQN);
        NVIC_ClearPendingIRQ(A429_PL_IRQN);
    }
}

static uint32_t rs422_set_baud(uint32_t channel, uint32_t baud)
{
    if (channel >= NRS || sf2_coreuart_set_baud(&s_uart[channel], baud) != IO_OK) {
        return 0u;
    }
    return s_uart[channel].baud_actual;
}

/* ------------------------------------------------------------------ init */
/* @requirement AIEB-IF-REQ-0001 @requirement AIEB-IF-REQ-0010 */
void aieb_port_sf2_init(aieb_hal_port_t *port)
{
    sf2_time_init();
    sf2_gpio_init(AIEB_BOARD_GPIO_OUT_MASK, AIEB_BOARD_A429_INT_MASK, AIEB_BOARD_GPIO_OUT_INIT);
    sf2_mmuart_init(&s_console, &g_mss_uart1, AIEB_BOARD_CONSOLE_BAUD);

    for (uint32_t i = 0u; i < NDEV; i++) {
        (void)sf2_corespi_init(&s_cspi[i], &s_spi_bus[i], s_spi_base[i],
                               AIEB_BOARD_FABRIC_PCLK_HZ, AIEB_BOARD_A429_SPI_SCK_HZ);
        s_spi_dev[i].bus = &s_spi_bus[i];
        s_spi_dev[i].cs_n = (io_pin_t)SF2_GPIO_PIN(s_cs_gpio[i]);
        port->a429_spi_dev[i] = &s_spi_dev[i];
    }
    port->a429_spi_master_reset = &s_mr;
    port->a429_spi_aclk_div = AIEB_BOARD_A429_ACLK_DIV;
    port->a429_spi_rx_irq_enable = a429_spi_rx_irq_enable;

    NVIC_DisableIRQ(A429_PL_IRQN);
    NVIC_ClearPendingIRQ(A429_PL_IRQN);
    port->a429_pl_base = AIEB_BOARD_A429_PL_BASE;
    port->a429_pl_irq_enable = a429_pl_irq_enable;

    for (uint32_t ch = 0u; ch < NRS; ch++) {
        (void)sf2_coreuart_init(&s_uart[ch], &s_rs422[ch], s_rs422_base[ch],
                                AIEB_BOARD_FABRIC_PCLK_HZ, AIEB_BOARD_RS422_DEFAULT_BAUD);
        (void)sf2_coreuart_enable_irq(&s_uart[ch], s_rs422_rx_irqn[ch], s_rs422_tx_irqn[ch],
                                      s_rs422_rx_mem[ch], AIEB_BOARD_RS422_RX_BUF,
                                      s_rs422_tx_mem[ch], AIEB_BOARD_RS422_TX_BUF);
        port->rs422[ch] = &s_rs422[ch];
    }
    port->rs422_set_baud = rs422_set_baud;
}

const io_serial_t *aieb_port_sf2_console(void)
{
    return &s_console;
}

void aieb_port_sf2_leds(uint8_t on_mask)
{
    sf2_gpio_write_masked(AIEB_BOARD_LED_MASK, (uint32_t)(uint8_t)~on_mask);   /* active low */
}
