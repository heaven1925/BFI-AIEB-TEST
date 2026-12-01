/*
 * CORESPI (SPI IP core in the fabric, FIC_0 APB) -> io_spi_bus_t adapter. Master mode.
 *
 * Fixed in the FPGA design (libero/scripts/create_project.tcl, a429_spi):
 *   Motorola mode 0 (CPOL=0, CPHA=0), 8-bit frames, 32-frame TX/RX FIFOs.
 * Set by software: clock divider (CLK_DIV register)  SCK = PCLK / (2 x (CLK_DIV + 1)).
 *
 * Chip selects are driven by GPIO (io_spi_dev_t.cs_n), not by the core's SS outputs; the SS
 * outputs are not connected to any pin in the FPGA.
 *
 * Transfers use the FIFO as a pipeline: at most FIFO-depth frames are kept "in flight" so the
 * RX FIFO cannot overflow. Exactly one frame is received for every frame sent.
 */
#ifndef SF2_CORESPI_H
#define SF2_CORESPI_H

#include <stdint.h>
#include "io/io_spi.h"
#include "cpu_types.h"

/* CFG_FIFO_DEPTH of the FPGA design */
#define SF2_CORESPI_FIFO_DEPTH   32u
#define SF2_CORESPI_DIV_MAX      255u

/* STATUS register (0x20) bits */
#define SF2_CORESPI_ST_FIRSTFRAME 0x01u
#define SF2_CORESPI_ST_DONE       0x02u
#define SF2_CORESPI_ST_RXEMPTY    0x04u
#define SF2_CORESPI_ST_TXFULL     0x08u
#define SF2_CORESPI_ST_RXOVFLOW   0x10u
#define SF2_CORESPI_ST_TXURUN     0x20u
#define SF2_CORESPI_ST_SSEL       0x40u
#define SF2_CORESPI_ST_ACTIVE     0x80u

typedef struct {
    addr_t base;
    uint32_t pclk_hz;
    uint32_t clk_div;            /* value of the CLK_DIV register */
    volatile uint32_t frames;    /* frames transferred (diagnostics) */
    volatile uint32_t timeouts;  /* timeouts (diagnostics) */
} sf2_corespi_t;

/* Starts the core in master mode, clears the FIFOs, sets SCK to the closest value not above
 * sck_hz and fills in bus. s must outlive the use of bus.
 * IO_ERR_PARAM: sck_hz cannot be generated from this clock. */
io_status_t sf2_corespi_init(sf2_corespi_t *s, io_spi_bus_t *bus, addr_t base,
                             uint32_t pclk_hz, uint32_t sck_hz);

/* Changes SCK (while no transfer is active). Returns the actual SCK, or 0 if impossible. */
uint32_t sf2_corespi_set_sck(sf2_corespi_t *s, uint32_t sck_hz);
uint32_t sf2_corespi_sck_hz(const sf2_corespi_t *s);

/* Register diagnostics (no cable or device needed): CLK_DIV and CTRL1 write/read-back and the
 * status bits after a FIFO reset. Returns the number of errors (0 = the core is present at
 * that address with the expected configuration). Restores the settings. */
uint32_t sf2_corespi_probe(sf2_corespi_t *s);

uint8_t sf2_corespi_status(const sf2_corespi_t *s);

#endif /* SF2_CORESPI_H */
