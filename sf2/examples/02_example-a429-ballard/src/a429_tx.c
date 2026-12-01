#include "a429_tx.h"

void a429_tx_init(a429_tx_t *tx, const hi3593_t *dev)
{
    tx->dev = dev;
    tx->sent = 0u;
    tx->fifo_full = 0u;
    tx->spi_errors = 0u;
}

bool a429_tx_send(a429_tx_t *tx, uint32_t word)
{
    uint8_t tsr = 0u;

    if (hi3593_tx_status(tx->dev, &tsr) != IO_OK) {
        tx->spi_errors++;
        return false;
    }
    if ((tsr & HI3593_SR_FIFO_FULL) != 0u) {
        tx->fifo_full++;
        return false;
    }
    if (hi3593_tx_load(tx->dev, word) != IO_OK) {
        tx->spi_errors++;
        return false;
    }
    tx->sent++;
    return true;
}
