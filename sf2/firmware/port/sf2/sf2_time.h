/*
 * SmartFusion2 zaman tabani: SysTick (1 ms kesme) + SysTick sayaci ile mikrosaniye.
 * io_time.h'deki fonksiyonlari saglar.
 */
#ifndef SF2_TIME_H
#define SF2_TIME_H

#include "io/io_time.h"

/* Vektor tablosunu (VTOR) ayarlar, SystemCoreClock'u gunceller ve SysTick'i baslatir. */
void sf2_time_init(void);

#endif /* SF2_TIME_H */
