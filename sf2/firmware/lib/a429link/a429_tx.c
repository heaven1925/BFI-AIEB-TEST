#include "a429link/a429_tx.h"

/* ---- HI-3593 backend */
static bool tx_write_hi3593(const void *dev, uint32_t unit, uint32_t word, bool *io_error)
{
    const hi3593_t *d = (const hi3593_t *)dev;
    uint8_t tsr = 0u;

    (void)unit;
    *io_error = false;
    if (hi3593_tx_status(d, &tsr) != IO_OK) {
        *io_error = true;
        return false;
    }
    if ((tsr & HI3593_SR_FIFO_FULL) != 0u) {
        return false;
    }
    if (hi3593_tx_load(d, word) != IO_OK) {
        *io_error = true;
        return false;
    }
    return true;
}

/* ---- ARINC 429 IP core backend (memory mapped: no access errors) */
static bool tx_write_a429ip(const void *dev, uint32_t unit, uint32_t word, bool *io_error)
{
    *io_error = false;
    return a429ip_tx_write((const a429ip_t *)dev, unit, word);
}

void a429_tx_init(a429_tx_t *tx, a429_tx_write_fn write, const void *dev, uint32_t unit)
{
    tx->write = write;
    tx->dev = dev;
    tx->unit = unit;
    tx->sent = 0u;
    tx->fifo_full = 0u;
    tx->io_errors = 0u;
}

void a429_tx_init_hi3593(a429_tx_t *tx, const hi3593_t *dev)
{
    a429_tx_init(tx, tx_write_hi3593, dev, 0u);
}

void a429_tx_init_a429ip(a429_tx_t *tx, const a429ip_t *dev, uint32_t ch)
{
    a429_tx_init(tx, tx_write_a429ip, dev, ch);
}

bool a429_tx_send(a429_tx_t *tx, uint32_t word)
{
    bool io_error = false;

    if (tx->write(tx->dev, tx->unit, word, &io_error)) {
        tx->sent++;
        return true;
    }
    if (io_error) {
        tx->io_errors++;
    } else {
        tx->fifo_full++;
    }
    return false;
}
