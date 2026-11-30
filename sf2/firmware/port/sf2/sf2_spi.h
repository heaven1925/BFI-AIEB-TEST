/*
 * MSS SPI (ana/master) -> io_spi_bus_t uyarlayicisi.
 *
 * CS'ler SPI biriminin kendi SS cikislariyla degil, GPIO ile (io_spi_dev_t.cs_n) surulur;
 * birimin SS0'i FPGA tasariminda hicbir pine bagli degildir.
 */
#ifndef SF2_SPI_H
#define SF2_SPI_H

#include <stdint.h>
#include "io/io_spi.h"
#include "drivers/mss_spi/mss_spi.h"

typedef struct {
    mss_spi_instance_t *inst;       /* &g_mss_spi0 / &g_mss_spi1 */
    mss_spi_protocol_mode_t mode;   /* MSS_SPI_MODE0..3 */
    uint32_t clk_div;               /* APB saati / clk_div = SCK; cift sayi, 2..512 */
} sf2_spi_cfg_t;

/* Birimi baslatir (ana mod, 8 bit) ve bus'i doldurur. cfg, bus kullanildigi surece yasamali.
 * Ayni cagri, birimi baska amacla kullandiktan sonra (ornegin loopback testi) ayarlari geri
 * yuklemek icin de kullanilir. */
void sf2_spi_bus_init(io_spi_bus_t *bus, const sf2_spi_cfg_t *cfg);

/* APB saatinden SCK frekansi (Hz). */
uint32_t sf2_spi_sck_hz(const sf2_spi_cfg_t *cfg);

#endif /* SF2_SPI_H */
