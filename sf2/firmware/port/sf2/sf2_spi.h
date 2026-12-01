/*
 * MSS SPI (master) -> io_spi_bus_t adapter.
 *
 * Chip selects are driven by GPIO (io_spi_dev_t.cs_n), not by the block's own SS outputs; SS0
 * is not connected to any pin in the FPGA design.
 */
#ifndef SF2_SPI_H
#define SF2_SPI_H

#include <stdint.h>
#include "io/io_spi.h"
#include "drivers/mss_spi/mss_spi.h"

typedef struct {
    mss_spi_instance_t *inst;       /* &g_mss_spi0 / &g_mss_spi1 */
    mss_spi_protocol_mode_t mode;   /* MSS_SPI_MODE0..3 */
    uint32_t clk_div;               /* APB clock / clk_div = SCK; even, 2..512 */
} sf2_spi_cfg_t;

/* Starts the block (master, 8 bit) and fills in bus. cfg must outlive the use of bus.
 * The same call restores the settings after the block has been used for something else
 * (for example the loopback test). */
void sf2_spi_bus_init(io_spi_bus_t *bus, const sf2_spi_cfg_t *cfg);

/* SCK frequency (Hz) derived from the APB clock. */
uint32_t sf2_spi_sck_hz(const sf2_spi_cfg_t *cfg);

#endif /* SF2_SPI_H */
