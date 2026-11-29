#include "aieb_test.h"
#include "hi3593.h"
#include "main.h"
#include "usart.h"

volatile aieb_result_t g_aieb;

/* ---------- HI-3593 register yaz/oku testi ---------- */

static void test_hi3593(hi3593_dev_t dev, aieb_hi3593_result_t *r)
{
    /* ACLK Division Register: yalnizca bit 4..1 kullanilir, bu yuzden cift degerler secildi. */
    static const uint8_t aclk_patterns[2] = { 0x0Au, 0x14u };
    HAL_StatusTypeDef st = HAL_OK;
    uint8_t ok = 1u;

    r->spi_error = 0u;

    st |= HI3593_ReadReg(dev, HI3593_OP_R_TSR, &r->tsr_after_reset);

    for (int i = 0; i < 2; i++) {
        r->aclk_wr[i] = aclk_patterns[i];
        r->aclk_rd[i] = 0xFFu;
        st |= HI3593_WriteReg(dev, HI3593_OP_W_ACLKDIV, r->aclk_wr[i]);
        st |= HI3593_ReadReg(dev, HI3593_OP_R_ACLKDIV, &r->aclk_rd[i]);
        if (r->aclk_rd[i] != r->aclk_wr[i]) {
            ok = 0u;
        }
    }

    r->rx1cr_wr = 0x55u;
    r->rx1cr_rd = 0xFFu;
    st |= HI3593_WriteReg(dev, HI3593_OP_W_RX1CR, r->rx1cr_wr);
    st |= HI3593_ReadReg(dev, HI3593_OP_R_RX1CR, &r->rx1cr_rd);
    if (r->rx1cr_rd != r->rx1cr_wr) {
        ok = 0u;
    }

    /* Registerlari reset degerine geri al */
    st |= HI3593_WriteReg(dev, HI3593_OP_W_RX1CR, 0x00u);
    st |= HI3593_WriteReg(dev, HI3593_OP_W_ACLKDIV, 0x00u);

    if (st != HAL_OK) {
        r->spi_error = 1u;
        ok = 0u;
    }
    r->pass = ok;
}

/* ---------- RS-422 UART testi ---------- */

static UART_HandleTypeDef *const s_uart[AIEB_UART_COUNT] = { &huart2, &huart3 };

/* SR'deki hata bitlerini (PE/FE/NE/ORE = bit0..3) dondurur ve temizler (SR ardindan DR okumasi). */
static uint32_t uart_take_errors(UART_HandleTypeDef *h)
{
    uint32_t sr = h->Instance->SR & 0x0Fu;
    __HAL_UART_CLEAR_OREFLAG(h);
    h->ErrorCode = HAL_UART_ERROR_NONE;
    return sr;
}

/* Kesme kullanmadan: bir bayt gonder, sonra her iki alicida gelen bayti yokla. */
static void test_uart(aieb_uart_result_t *r)
{
    static const uint8_t pattern[AIEB_UART_PATTERN_LEN] = {
        0x55u, 0xAAu, 0x00u, 0xFFu, 'A', 'I', 'E', 'B'
    };

    for (uint32_t ch = 0; ch < AIEB_UART_COUNT; ch++) {
        r->rx_timeout[ch] = 0u;
        r->err_flags[ch] = 0u;
        (void)uart_take_errors(s_uart[ch]); /* onceki artiklari at */
    }

    for (uint32_t tx = 0; tx < AIEB_UART_COUNT; tx++) {
        for (uint32_t rx = 0; rx < AIEB_UART_COUNT; rx++) {
            r->rx_match[tx][rx] = 0u;
        }

        for (uint32_t i = 0; i < AIEB_UART_PATTERN_LEN; i++) {
            uint8_t out = pattern[i];

            for (uint32_t rx = 0; rx < AIEB_UART_COUNT; rx++) {
                (void)uart_take_errors(s_uart[rx]);
            }

            r->rx_data[tx][i] = 0xEEu;
            if (HAL_UART_Transmit(s_uart[tx], &out, 1, 10) != HAL_OK) {
                continue;
            }

            for (uint32_t rx = 0; rx < AIEB_UART_COUNT; rx++) {
                uint8_t in = 0u;
                HAL_StatusTypeDef st = HAL_UART_Receive(s_uart[rx], &in, 1, 5);
                if (rx == tx) {
                    if (st == HAL_OK) {
                        r->rx_data[tx][i] = in;
                    } else {
                        r->rx_timeout[tx]++;
                    }
                    r->err_flags[tx] |= uart_take_errors(s_uart[rx]);
                }
                if (st == HAL_OK && in == out) {
                    r->rx_match[tx][rx]++;
                }
            }
        }
    }

    for (uint32_t ch = 0; ch < AIEB_UART_COUNT; ch++) {
        uint8_t tx_seen = 0u;
        uint8_t rx_got = 0u;
        for (uint32_t other = 0; other < AIEB_UART_COUNT; other++) {
            if (r->rx_match[ch][other] == AIEB_UART_PATTERN_LEN) {
                tx_seen = 1u;
            }
            if (r->rx_match[other][ch] == AIEB_UART_PATTERN_LEN) {
                rx_got = 1u;
            }
        }
        r->pass[ch] = (uint8_t)(tx_seen && rx_got);
    }
}

/* ---------- Ust seviye ---------- */

static void run_spi(aieb_result_t *res)
{
    HI3593_HardwareReset();
    res->all_spi_pass = 1u;
    for (int dev = 0; dev < HI3593_DEV_COUNT; dev++) {
        test_hi3593((hi3593_dev_t)dev, &res->hi3593[dev]);
        if (!res->hi3593[dev].pass) {
            res->all_spi_pass = 0u;
        }
    }
}

static void run_uart(aieb_result_t *res)
{
    test_uart(&res->uart);
    res->all_uart_pass = (uint8_t)(res->uart.pass[0] && res->uart.pass[1]);
}

static void publish(const aieb_result_t *res, uint8_t spi_ran, uint8_t uart_ran)
{
    g_aieb = *res;

    /* LED ozeti: yesil = SPI tamam, mavi = UART tamam, kirmizi = calisan testlerden biri hatali */
    uint8_t fail = (uint8_t)((spi_ran && !res->all_spi_pass) || (uart_ran && !res->all_uart_pass));
    HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, res->all_spi_pass ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, res->all_uart_pass ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, fail ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void AIEB_Test_RunSpi(void)
{
    aieb_result_t res = g_aieb;
    res.run_count++;
    run_spi(&res);
    publish(&res, 1u, 0u);
}

void AIEB_Test_RunUart(void)
{
    aieb_result_t res = g_aieb;
    res.run_count++;
    run_uart(&res);
    publish(&res, 0u, 1u);
}

void AIEB_Test_Run(void)
{
    aieb_result_t res = g_aieb;

    res.run_count++;
    run_spi(&res);
    run_uart(&res);
    publish(&res, 1u, 1u);
}
