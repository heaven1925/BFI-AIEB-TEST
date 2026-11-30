/*
 * Zaman tabani. Platform (port/<platform>/) bu fonksiyonlari saglar; lib/ modulleri yalnizca
 * bunlari cagirir. Sayaclar 32 bit tasar: sureler daima (simdi - once) farkiyla hesaplanmali.
 */
#ifndef IO_TIME_H
#define IO_TIME_H

#include <stdint.h>

uint32_t io_time_ms(void);
uint32_t io_time_us(void);
void io_delay_ms(uint32_t ms);
void io_delay_us(uint32_t us);

#endif /* IO_TIME_H */
