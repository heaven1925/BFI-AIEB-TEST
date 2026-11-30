/*
 * HI-3593 ARINC 429 surucusu (platformdan bagimsiz).
 *
 * Yalnizca io_spi_dev_t (SPI + CS) ve io_time'a baglidir; MCU, SPI birimi ya da pin numarasi
 * bilmez. Ayni dosyalar STM32 ya da baska bir MCU'da degismeden kullanilabilir: o platformun
 * port katmani io_spi_bus_t / io_pin_t saglar, kart katmani hi3593_t'yi doldurur.
 *
 * ARINC kelimesi uint32_t olarak tasinir: bit 31 = ARINC bit 32 (parite) ... bit 0..7 = etiket
 * bayti. SPI'da sira [31..24] [23..16] [15..8] [7..0] (etiket en son).
 */
#ifndef HI3593_H
#define HI3593_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_spi.h"
#include "io/io_status.h"
#include "hi3593/hi3593_regs.h"

typedef struct hi3593 {
    io_spi_dev_t spi;
} hi3593_t;

typedef enum {
    HI3593_RX1 = 0,
    HI3593_RX2 = 1
} hi3593_rx_t;

/* ---- Ham erisim */
io_status_t hi3593_command(const hi3593_t *dev, uint8_t op);
io_status_t hi3593_write(const hi3593_t *dev, uint8_t op, const uint8_t *data, uint32_t len);
io_status_t hi3593_read(const hi3593_t *dev, uint8_t op, uint8_t *data, uint32_t len);
io_status_t hi3593_write_reg(const hi3593_t *dev, uint8_t op, uint8_t value);
io_status_t hi3593_read_reg(const hi3593_t *dev, uint8_t op, uint8_t *value);

/* ---- Reset */
/* MR (aktif yuksek) pinine darbe. AIEB'de MR uc entegrede ortaktir: hepsi birlikte resetlenir. */
void hi3593_hw_reset(const io_pin_t *mr);
io_status_t hi3593_soft_reset(const hi3593_t *dev);

/* ---- Verici */
io_status_t hi3593_tx_load(const hi3593_t *dev, uint32_t word);   /* TX FIFO'ya ekle */
io_status_t hi3593_tx_send(const hi3593_t *dev);                  /* TMODE=0: FIFO'yu gonder */
io_status_t hi3593_tx_status(const hi3593_t *dev, uint8_t *tsr);

/* ---- Alicilar */
io_status_t hi3593_rx_status(const hi3593_t *dev, hi3593_rx_t rx, uint8_t *sr);
/* FIFO bossa IO_ERR_DEVICE degil, *got = false dondurur. */
io_status_t hi3593_rx_read(const hi3593_t *dev, hi3593_rx_t rx, uint32_t *word, bool *got);

#endif /* HI3593_H */
