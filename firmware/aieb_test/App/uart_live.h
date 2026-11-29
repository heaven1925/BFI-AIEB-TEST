/*
 * RS-422 surekli haberlesme testi (run-time).
 *
 * Iki mod vardir (g_uart_live.mode):
 *   UART_LIVE_MODE_SELF  (0): her kanal kendi gonderdigini kendi alicisindan okur
 *                             (her SN65'te Y-A, Z-B koprusu).
 *   UART_LIVE_MODE_CROSS (1): kanal 2'nin gonderdigi kanal 3'te, kanal 3'un
 *                             gonderdigi kanal 2'de okunur (iki SN65 birbirine bagli).
 *
 * ch[0] her zaman kanal 2'nin GONDERDIGI yon, ch[1] kanal 3'un GONDERDIGI yondur.
 * Sonuclar g_uart_live icinde birikir; Live Watch'a "g_uart_live" ekleyin.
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

#define UART_LIVE_MODE_SELF  0u
#define UART_LIVE_MODE_CROSS 1u
#define UART_LIVE_DEFAULT_MODE UART_LIVE_MODE_CROSS

typedef struct {
    uint8_t  channel_no;     /* gonderen kanal: 2 = RS422_2 (USART2), 3 = RS422_3 (USART3) */
    uint8_t  rx_channel_no;  /* bu yonde okuyan kanal (SELF: ayni kanal, CROSS: diger kanal) */
    uint32_t wrong_path;     /* CROSS modunda gonderenin KENDI alicisina gelen bayt (olmamali) */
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
    uint8_t  mode;           /* UART_LIVE_MODE_SELF / _CROSS; degistirilince sayaclar sifirlanir */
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
