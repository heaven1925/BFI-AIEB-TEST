/*
 * HI-3593 SPI baglanti izleyicisi (run-time, yalnizca okuma).
 *
 * Her period_ms'de uc entegrenin Transmit Status Register'ini (0x80) okur.
 * Bosta bir HI-3593'te TSR her zaman 0x01'dir (TX FIFO bos; bit 7..3 daima 0, DS3593 s.6).
 * MISO kopuk/bosta ise 0xFF veya 0x00 okunur -> hata sayilir.
 *
 * Kullanim: Live Watch'a g_spi_live ekleyin, SPI kablolarini (MISO/SCK/MOSI/CS/GND) hafifce
 * oynatin. errors artiyorsa gevsek temas oradadir.
 */
#ifndef SPI_LIVE_H
#define SPI_LIVE_H

#include <stdint.h>

typedef struct {
    uint32_t reads;
    uint32_t errors;
    uint8_t  last_tsr;       /* son okunan TSR (beklenen 0x01) */
    uint8_t  last_bad;       /* son hatali deger */
    uint32_t last_err_ms;    /* son hatanin zamani (HAL_GetTick) */
} spi_live_ic_t;

typedef struct {
    uint8_t  enable;         /* 0 ile duraklatilir */
    uint16_t period_ms;
    uint32_t total_errors;
    uint32_t error_free_ms;  /* son hatadan beri gecen sure */
    spi_live_ic_t ic[3];
} spi_live_t;

extern volatile spi_live_t g_spi_live;
extern volatile uint8_t g_spi_live_reset;  /* 1 yazilirsa sayaclar sifirlanir */

void SpiLive_Init(void);
void SpiLive_Poll(void);

#endif /* SPI_LIVE_H */
