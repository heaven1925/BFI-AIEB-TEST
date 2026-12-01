/*
 * MSS MMUART -> io_serial_t adapter (for the console).
 */
#ifndef SF2_MMUART_H
#define SF2_MMUART_H

#include <stdint.h>
#include "io/io_serial.h"
#include "drivers/mss_uart/mss_uart.h"

/* Starts the UART as 8N1 and fills in port. */
void sf2_mmuart_init(io_serial_t *port, mss_uart_instance_t *uart, uint32_t baud);

#endif /* SF2_MMUART_H */
