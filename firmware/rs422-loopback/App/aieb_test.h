/*
 * BFI-AIEB kart testleri: HI-3593 x3 (SPI) ve RS-422 x2 (UART).
 *
 * Sonuclar g_aieb degiskeninde tutulur; debugger'da Watch penceresine
 * "g_aieb" yazarak izleyin.
 */
#ifndef AIEB_TEST_H
#define AIEB_TEST_H

#include <stdint.h>

#define AIEB_UART_COUNT   2u
#define AIEB_UART_PATTERN_LEN 8u

typedef struct {
    uint8_t spi_error;      /* HAL SPI hatasi olustuysa 1 */
    uint8_t tsr_after_reset; /* Reset sonrasi Transmit Status Register (beklenen: 0x01 = TX FIFO bos) */
    uint8_t aclk_wr[2];     /* ACLK Division Register'a yazilan degerler */
    uint8_t aclk_rd[2];     /* geri okunan degerler */
    uint8_t rx1cr_wr;       /* Receiver 1 Control Register'a yazilan deger */
    uint8_t rx1cr_rd;       /* geri okunan deger */
    uint8_t pass;           /* yaz/oku karsilastirmalari tuttuysa 1 */
} aieb_hi3593_result_t;

typedef struct {
    /* rx_match[tx][rx]: tx kanalindan gonderilen 8 bayttan kacinin rx kanalinda dogru alindigi.
     * Indeks 0 = RS422 kanal 2 (USART2), indeks 1 = RS422 kanal 3 (USART3).
     * Kendi kendine loopback (Y-A, Z-B kopru) : rx_match[0][0] ve rx_match[1][1] = 8 olmali.
     * Capraz kablolama (kanal 2 <-> kanal 3)   : rx_match[0][1] ve rx_match[1][0] = 8 olmali. */
    uint8_t rx_match[AIEB_UART_COUNT][AIEB_UART_COUNT];
    /* rx_data[ch]: kanal ch kendi gonderdigi her bayttan sonra kendi alicisinda ne okudu
     * (bayt gelmediyse 0xEE yazilir). Gonderilen desen: 55 AA 00 FF 41 49 45 42 */
    uint8_t rx_data[AIEB_UART_COUNT][AIEB_UART_PATTERN_LEN];
    uint8_t rx_timeout[AIEB_UART_COUNT];  /* kendi alicisinda zaman asimi sayisi */
    uint32_t err_flags[AIEB_UART_COUNT];  /* biriken SR hata bitleri: bit0 PE, bit1 FE, bit2 NE, bit3 ORE */
    uint8_t pass[AIEB_UART_COUNT]; /* kanalin TX'i herhangi bir alicida eksiksiz goruldu ve kanalin RX'i eksiksiz veri aldi */
} aieb_uart_result_t;

typedef struct {
    uint32_t run_count;
    aieb_hi3593_result_t hi3593[3];
    aieb_uart_result_t uart;
    uint8_t all_spi_pass;
    uint8_t all_uart_pass;
} aieb_result_t;

extern volatile aieb_result_t g_aieb;

/* Tum testleri bir kez calistirir ve g_aieb'i gunceller. */
void AIEB_Test_Run(void);

/* Yalnizca HI-3593 SPI testini calistirir. */
void AIEB_Test_RunSpi(void);

/* Yalnizca RS-422 UART testini calistirir. */
void AIEB_Test_RunUart(void);

#endif /* AIEB_TEST_H */
