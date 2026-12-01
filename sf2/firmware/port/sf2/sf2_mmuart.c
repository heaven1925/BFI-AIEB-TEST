#include "sf2/sf2_mmuart.h"

static size_t mm_write(void *ctx, const uint8_t *buf, size_t len)
{
    /* fill_tx_fifo: returns 0 if the FIFO is not empty (non-blocking). */
    return MSS_UART_fill_tx_fifo((mss_uart_instance_t *)ctx, buf, len);
}

static size_t mm_read(void *ctx, uint8_t *buf, size_t len)
{
    return MSS_UART_get_rx((mss_uart_instance_t *)ctx, buf, len);
}

static uint32_t mm_take_errors(void *ctx)
{
    uint8_t s = MSS_UART_get_rx_status((mss_uart_instance_t *)ctx);
    uint32_t e = 0u;

    if (s == MSS_UART_INVALID_PARAM) {
        return IO_SERIAL_ERR_OTHER;
    }
    if ((s & MSS_UART_PARITY_ERROR) != 0u) { e |= IO_SERIAL_ERR_PARITY; }
    if ((s & MSS_UART_OVERUN_ERROR) != 0u) { e |= IO_SERIAL_ERR_OVERRUN; }
    if ((s & MSS_UART_FRAMING_ERROR) != 0u) { e |= IO_SERIAL_ERR_FRAMING; }
    if ((s & (MSS_UART_BREAK_ERROR | MSS_UART_FIFO_ERROR)) != 0u) { e |= IO_SERIAL_ERR_OTHER; }
    return e;
}

static const io_serial_ops_t s_ops = { mm_write, mm_read, mm_take_errors };

void sf2_mmuart_init(io_serial_t *port, mss_uart_instance_t *uart, uint32_t baud)
{
    MSS_UART_init(uart, baud, MSS_UART_DATA_8_BITS | MSS_UART_NO_PARITY | MSS_UART_ONE_STOP_BIT);
    port->ops = &s_ops;
    port->ctx = uart;
}
