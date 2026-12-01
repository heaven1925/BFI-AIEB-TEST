#include "sf2/corespi_tests.h"
#include "io/io_time.h"

#define FRAMES_LEN    (3u * SF2_CORESPI_FIFO_DEPTH)   /* wraps the FIFO several times */
#define SCK_LEN       256u

static void restore(const corespi_fixture_t *f)
{
    if (f->restore != NULL) {
        f->restore();
    }
}

void corespi_test_presence(tk_ctx_t *t, void *arg)
{
    const corespi_fixture_t *f = (const corespi_fixture_t *)arg;
    uint32_t errs = sf2_corespi_probe(f->spi);
    uint8_t st = sf2_corespi_status(f->spi);

    tk_info(t, "address 0x%08X, status 0x%02X, CLK_DIV %u -> SCK %u Hz", (uint32_t)f->spi->base, st,
            f->spi->clk_div, sf2_corespi_sck_hz(f->spi));
    tk_check(t, errs == 0u, "register write/read-back: %u errors (CORESPI missing in the FPGA or old bitstream?)", errs);
}

void corespi_test_frames(tk_ctx_t *t, void *arg)
{
    const corespi_fixture_t *f = (const corespi_fixture_t *)arg;
    static uint8_t tx[FRAMES_LEN];
    static uint8_t rx[FRAMES_LEN];
    uint32_t not_ff = 0u;
    uint32_t first_bad = 0u;

    for (uint32_t i = 0; i < FRAMES_LEN; i++) {
        tx[i] = (uint8_t)(0xA5u ^ (i * 7u));
        rx[i] = 0x00u;
    }
    uint32_t frames0 = f->spi->frames;
    io_status_t st = io_spi_transfer(f->bus, tx, rx, FRAMES_LEN);
    uint32_t done = f->spi->frames - frames0;
    uint8_t status = sf2_corespi_status(f->spi);

    if (!tk_check(t, st == IO_OK, "transfer error %d (%u/%u frames returned)", (int)st, done,
                  FRAMES_LEN)) {
        return;
    }
    tk_check(t, done == FRAMES_LEN, "%u frames sent, %u received", FRAMES_LEN, done);
    tk_check(t, (status & SF2_CORESPI_ST_RXEMPTY) != 0u, "RX FIFO not empty at the end of the transfer (0x%02X)",
             status);
    tk_check(t, (status & SF2_CORESPI_ST_RXOVFLOW) == 0u, "RX FIFO overflow (0x%02X)", status);

    for (uint32_t i = 0; i < FRAMES_LEN; i++) {
        if (rx[i] != 0xFFu) {
            if (not_ff == 0u) {
                first_bad = i;
            }
            not_ff++;
        }
    }
    tk_info(t, "%u frames (FIFO %u) sent/received; MISO: %u/%u bytes 0xFF", FRAMES_LEN,
            SF2_CORESPI_FIFO_DEPTH, FRAMES_LEN - not_ff, FRAMES_LEN);
    tk_check(t, not_ff == 0u,
             "MISO must not be driven while CS is inactive: %u bytes not 0xFF (first: [%u] = 0x%02X). "
             "Another driver on MISO or a short circuit?", not_ff, first_bad, rx[first_bad]);
}

void corespi_test_sck(tk_ctx_t *t, void *arg)
{
    const corespi_fixture_t *f = (const corespi_fixture_t *)arg;
    /* Target SCKs: divider 127, 31 (default), 7 */
    static const uint32_t targets[] = { 390625u, 1562500u, 6250000u };

    for (uint32_t k = 0; k < sizeof(targets) / sizeof(targets[0]); k++) {
        uint32_t sck = sf2_corespi_set_sck(f->spi, targets[k]);
        if (!tk_check(t, sck != 0u, "SCK %u Hz could not be set", targets[k])) {
            continue;
        }
        uint32_t t0 = io_time_us();
        io_status_t st = io_spi_transfer(f->bus, NULL, NULL, SCK_LEN);
        uint32_t us = io_time_us() - t0;
        /* Ideal time: 8 bits x SCK_LEN / SCK (us) */
        uint32_t ideal_us = (uint32_t)((8ull * SCK_LEN * 1000000ull) / sck);
        uint32_t eff_khz = (us != 0u) ? (8u * SCK_LEN * 1000u) / us : 0u;

        tk_info(t, "CLK_DIV %3u: SCK %7u Hz, %u bytes %5u us (ideal %5u us), effective %u kbit/s",
                f->spi->clk_div, sck, SCK_LEN, us, ideal_us, eff_khz);
        if (!tk_check(t, st == IO_OK, "transfer error %d", (int)st)) {
            continue;
        }
        /* Cannot be faster than SCK (3% measurement margin); 2x margin for frame gaps + APB overhead */
        tk_check(t, us * 100u >= ideal_us * 97u,
                 "transfer faster than expected: CLK_DIV may not be applied");
        tk_check(t, us <= 2u * ideal_us + 50u,
                 "transfer slower than expected: SCK may be below the setting");
    }
    restore(f);
}
