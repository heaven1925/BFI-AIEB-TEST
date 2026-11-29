#include "uart_live.h"
#include "main.h"
#include "usart.h"

volatile uart_live_t g_uart_live;

/* Debug'dan 1 yazilirsa sayaclar sifirlanir (bir kez). */
volatile uint8_t g_uart_live_reset = 0;

static UART_HandleTypeDef *const s_huart[UART_LIVE_CH_COUNT] = { &huart2, &huart3 };
static const uint8_t s_channel_no[UART_LIVE_CH_COUNT] = { 2u, 3u };

static uint32_t s_last_run_tick;
static uint32_t s_last_error_tick;
static uint8_t  s_active_mode;

/* Bir bayt gonderip ayni kanalin alicisindan beklerken izin verilen sure. */
#define BYTE_RX_TIMEOUT_MS 2u

static uint8_t frame_byte(uint8_t ch_no, uint8_t seq, uint32_t i)
{
    switch (i) {
    case 0:  return 0xA5u;
    case 1:  return ch_no;
    case 2:  return seq;
    default: {
        /* Basit karistirma: her seq ve konumda farkli bir bayt */
        uint32_t x = ((uint32_t)seq << 8) ^ (i * 0x9Du) ^ ((uint32_t)ch_no * 0x3Bu);
        x ^= x >> 3;
        x *= 0x45u;
        return (uint8_t)(x ^ (x >> 8));
    }
    }
}

/* SR hata bitlerini sayaclara ekler, sonra temizler (SR ardindan DR okumasi). */
static uint8_t collect_errors(UART_HandleTypeDef *h, volatile uart_live_ch_t *c)
{
    uint32_t sr = h->Instance->SR;
    uint8_t any = 0u;

    if (sr & USART_SR_PE)  { c->err_parity++;  any = 1u; }
    if (sr & USART_SR_FE)  { c->err_framing++; any = 1u; }
    if (sr & USART_SR_NE)  { c->err_noise++;   any = 1u; }
    if (sr & USART_SR_ORE) { c->err_overrun++; any = 1u; }
    if (any) {
        __HAL_UART_CLEAR_OREFLAG(h); /* PE/FE/NE/ORE: SR + DR okumasi ile temizlenir */
    }
    h->ErrorCode = HAL_UART_ERROR_NONE;
    return any;
}

static void flush_rx(UART_HandleTypeDef *h)
{
    __HAL_UART_CLEAR_OREFLAG(h);
    h->ErrorCode = HAL_UART_ERROR_NONE;
}

/* idx: gonderen kanal (0 = kanal 2, 1 = kanal 3). Alici moda gore secilir. */
static void run_channel(uint32_t idx, uint8_t mode)
{
    uint32_t rx_idx = (mode == UART_LIVE_MODE_CROSS) ? (idx ^ 1u) : idx;
    UART_HandleTypeDef *h_tx = s_huart[idx];
    UART_HandleTypeDef *h = s_huart[rx_idx];       /* alici */
    volatile uart_live_ch_t *c = &g_uart_live.ch[idx];
    uint8_t frame_ok = 1u;
    uint8_t seq = (uint8_t)(c->seq + 1u);

    c->seq = seq;
    c->rx_channel_no = s_channel_no[rx_idx];
    flush_rx(h);
    if (h_tx != h) {
        flush_rx(h_tx);
    }

    /* RX tamponu tek bayt oldugu icin bayt bayt gonder-al yapilir. */
    for (uint32_t i = 0; i < UART_LIVE_FRAME_LEN; i++) {
        uint8_t out = frame_byte(c->channel_no, seq, i);
        uint8_t in = 0xEEu;

        c->last_tx[i] = out;

        if (HAL_UART_Transmit(h_tx, &out, 1, 5) != HAL_OK) {
            c->last_rx[i] = 0xEEu;
            c->byte_timeout++;
            frame_ok = 0u;
            continue;
        }
        c->tx_bytes++;

        /* CROSS modunda gonderen kanalin kendi alicisi sessiz kalmali.
         * Bayt gelirse eski loopback kablolari hala takili ya da hatlar karismis demektir. */
        if (h_tx != h && __HAL_UART_GET_FLAG(h_tx, UART_FLAG_RXNE)) {
            c->wrong_path++;
            frame_ok = 0u;
            flush_rx(h_tx);
        }

        if (HAL_UART_Receive(h, &in, 1, BYTE_RX_TIMEOUT_MS) == HAL_OK) {
            c->last_rx[i] = in;
            if (in == out) {
                c->rx_bytes_ok++;
            } else {
                c->byte_mismatch++;
                frame_ok = 0u;
            }
        } else {
            c->last_rx[i] = 0xEEu;
            c->byte_timeout++;
            frame_ok = 0u;
        }

        if (collect_errors(h, c)) {
            frame_ok = 0u;
        }
    }

    c->tx_frames++;
    if (frame_ok) {
        c->rx_frames_ok++;
    } else {
        c->rx_frames_bad++;
        if (c->first_err_frame == 0u) {
            c->first_err_frame = c->tx_frames;
        }
    }
    c->last_ok = frame_ok;
}

void UartLive_ResetCounters(void)
{
    uint8_t en = g_uart_live.enable;
    uint8_t mode = g_uart_live.mode;
    uint16_t per = g_uart_live.period_ms;

    for (uint32_t i = 0; i < sizeof(uart_live_t); i++) {
        ((volatile uint8_t *)&g_uart_live)[i] = 0u;
    }
    g_uart_live.enable = en;
    g_uart_live.mode = mode;
    g_uart_live.period_ms = per;
    s_active_mode = mode;
    g_uart_live.baudrate = huart2.Init.BaudRate;
    for (uint32_t i = 0; i < UART_LIVE_CH_COUNT; i++) {
        g_uart_live.ch[i].channel_no = s_channel_no[i];
    }
    s_last_error_tick = HAL_GetTick();
}

void UartLive_Init(void)
{
    g_uart_live.enable = 1u;
    g_uart_live.mode = UART_LIVE_DEFAULT_MODE;
    g_uart_live.period_ms = 20u;
    UartLive_ResetCounters();
    s_last_run_tick = HAL_GetTick();
}

void UartLive_Poll(void)
{
    uint32_t now = HAL_GetTick();

    /* Debug'dan mod degistirildiyse (0/1) sayaclar yeni mod icin sifirlanir. */
    if (g_uart_live_reset || g_uart_live.mode != s_active_mode) {
        g_uart_live_reset = 0u;
        if (g_uart_live.mode > UART_LIVE_MODE_CROSS) {
            g_uart_live.mode = UART_LIVE_MODE_CROSS;
        }
        UartLive_ResetCounters();
    }

    if (!g_uart_live.enable) {
        return;
    }
    if ((uint32_t)(now - s_last_run_tick) < g_uart_live.period_ms) {
        return;
    }
    s_last_run_tick = now;

    uint8_t all_ok = 1u;
    for (uint32_t i = 0; i < UART_LIVE_CH_COUNT; i++) {
        run_channel(i, s_active_mode);
        if (!g_uart_live.ch[i].last_ok) {
            all_ok = 0u;
        }
    }
    g_uart_live.cycles++;

    now = HAL_GetTick();
    if (!all_ok) {
        s_last_error_tick = now;
    }
    g_uart_live.error_free_ms = now - s_last_error_tick;

    /* LED: mavi = her basarili turda yanip soner (canli gostergesi), kirmizi = son turda hata */
    if (all_ok) {
        HAL_GPIO_TogglePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin);
        HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);
    } else {
        HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_SET);
    }
}
