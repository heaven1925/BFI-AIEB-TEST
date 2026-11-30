/*
 * Soyut SPI arayuzu.
 *
 *   io_spi_bus_t : SPI veri yolu (saat, MOSI, MISO). Mod ve hiz, port katmaninda veri yolu
 *                  baslatilirken belirlenir.
 *   io_spi_dev_t : veri yolu + o cihazin CS (aktif dusuk) pini. Bir veri yolunda birden cok
 *                  cihaz olabilir (AIEB: uc HI-3593, ortak SPI_1, ayri CS).
 */
#ifndef IO_SPI_H
#define IO_SPI_H

#include <stddef.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_status.h"

typedef struct io_spi_bus_ops {
    /* Tam cift yonlu aktarim: len bayt gonderilir, ayni anda len bayt alinir.
     * tx == NULL ise 0x00 gonderilir; rx == NULL ise alinan veri atilir. */
    io_status_t (*transfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t len);
    /* Istege bagli (NULL olabilir) veri yolu kilidi. Veri yolu kesme icinden de kullaniliyorsa
     * (ornegin HI-3593 RxINT kesmesinde FIFO okuma) bir islemin (CS etkin -> pasif) baska bir
     * islemle bolunmemesini saglar. lock() bir anahtar dondurur, unlock() onu geri alir; bu
     * sayede ic ice kullanilabilir. */
    uint32_t (*lock)(void *ctx);
    void (*unlock)(void *ctx, uint32_t key);
} io_spi_bus_ops_t;

typedef struct io_spi_bus {
    const io_spi_bus_ops_t *ops;
    void *ctx;
} io_spi_bus_t;

typedef struct io_spi_dev {
    const io_spi_bus_t *bus;
    io_pin_t cs_n;
} io_spi_dev_t;

static inline io_status_t io_spi_transfer(const io_spi_bus_t *bus, const uint8_t *tx,
                                          uint8_t *rx, size_t len)
{
    return bus->ops->transfer(bus->ctx, tx, rx, len);
}

/* Tek islem: CS etkin -> wr[0..wr_len) gonder -> rd[0..rd_len) oku -> CS pasif.
 * Komut + veri yapisindaki cihazlar icin (HI-3593: op-code ardindan veri). */
io_status_t io_spi_dev_write_read(const io_spi_dev_t *dev,
                                  const uint8_t *wr, size_t wr_len,
                                  uint8_t *rd, size_t rd_len);

#endif /* IO_SPI_H */
