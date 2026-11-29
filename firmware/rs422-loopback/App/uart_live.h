/*
 * RS-422 surekli loopback testi (run-time).
 *
 * Ana dongu her cagrida her iki kanaldan birer cerceve gonderir ve ayni
 * kanalin alicisindan geri okur. Sonuclar g_uart_live icinde birikir;
 * debug sirasinda Live Watch'a "g_uart_live" ekleyerek canli izleyin.
 *
 * Cerceve (UART_LIVE_FRAME_LEN bayt):
 *   [0] 0xA5 (senkron)  [1] kanal no (2 veya 3)  [2] sira no (seq)
 *   [3..] seq'e bagli sahte-rastgele veri (her cercevede farkli bitler degisir)
 */
#ifndef UART_LIVE_H
#define UART_LIVE_H

#include <stdint.h>

#define UART_LIVE_CH_COUNT  2u
#define UART_LIVE_FRAME_LEN 16u

typedef struct {
    uint8_t  channel_no;     /* 2 = RS422_2 (USART2), 3 = RS422_3 (USART3) */
    uint8_t  last_ok;        /* son cerceve hatasiz geldiyse 1 */
    uint8_t  seq;            /* son gonderilen cercevenin sira numarasi */
    uint32_t tx_frames;      /* gonderilen cerceve */
    uint32_t rx_frames_ok;   /* eksiksiz ve dogru gelen cerceve */
    uint32_t rx_frames_bad;  /* en az bir bayti hatali/eksik cerceve */
    uint32_t tx_bytes;
    uint32_t rx_bytes_ok;
    uint32_t byte_mismatch;  /* gelen ama yanlis bayt */
    uint32_t byte_timeout;   /* hic gelmeyen bayt */
    uint32_t err_parity;     /* USART SR.PE */
    uint32_t err_framing;    /* USART SR.FE */
    uint32_t err_noise;      /* USART SR.NE */
    uint32_t err_overrun;    /* USART SR.ORE */
    uint32_t first_err_frame;/* ilk hatanin goruldugu cerceve no (0 = hata yok) */
    uint8_t  last_tx[UART_LIVE_FRAME_LEN];
    uint8_t  last_rx[UART_LIVE_FRAME_LEN]; /* gelmeyen bayt 0xEE */
} uart_live_ch_t;

typedef struct {
    uint8_t  enable;         /* 0 yazarak testi duraklatabilirsiniz */
    uint16_t period_ms;      /* cerceveler arasi bekleme (0 = olabildigince hizli) */
    uint32_t cycles;         /* tamamlanan tur sayisi */
    uint32_t error_free_ms;  /* son hatadan beri gecen sure (ms) */
    uint32_t baudrate;       /* bilgi amacli: aktif baud hizi */
    uart_live_ch_t ch[UART_LIVE_CH_COUNT];
} uart_live_t;

extern volatile uart_live_t g_uart_live;

void UartLive_Init(void);

/* Ana dongude cagrilir; period_ms doldugunda bir tur (her kanala bir cerceve) calistirir. */
void UartLive_Poll(void);

/* Tum sayaclari sifirlar (enable/period_ms korunur). */
void UartLive_ResetCounters(void);

#endif /* UART_LIVE_H */
