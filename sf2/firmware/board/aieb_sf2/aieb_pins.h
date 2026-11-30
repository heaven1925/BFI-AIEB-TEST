/*
 * AIEB / kit sinyallerinin MSS ve fabric kaynaklari.
 *
 * Kaynak: libero/pins/aieb_sf2_pins.csv (FPGA tasariminin tek dogruluk kaynagi). Bu dosya FPGA
 * tasarimiyla (bitstream) birlikte gecerlidir; CSV degisirse burasi da guncellenmelidir.
 *
 * MSS GPIO'lar fabric uzerinden pinlere gider. Reset durumlari FPGA tasariminda ayarlidir:
 *   GPIO 0-7   (LED)   : 1 -> LED'ler sonuk (aktif dusuk)
 *   GPIO 8-15  (CS_N)  : 1 -> HI-3593'ler secili degil
 *   GPIO 16-23 (MR)    : 0 -> HI-3593 reset uygulanmiyor
 */
#ifndef AIEB_PINS_H
#define AIEB_PINS_H

/* Yalnizca board.c ve SF2'ye ozgu kodlar icindir; uygulamalar ve testler board.h'i kullanir. */
#include "drivers/mss_gpio/mss_gpio.h"

/* ---- Kit LED'leri (E1, F4, F3, G7, H7, J6, H6, H5), aktif dusuk */
#define AIEB_LED_GPIO_FIRST     MSS_GPIO_0
#define AIEB_LED_COUNT          8u
#define AIEB_LED_MASK           0x000000FFu

/* ---- HI-3593 (ARINC 429) - MSS SPI_1 + GPIO
 * SPI_1: SCK M21 (J38-1), MOSI L21 (J38-2), MISO M22 (J38-3). SPI_1 SS0 hicbir pine bagli degil;
 * CS'ler asagidaki GPIO'larla yazilimdan surulur. */
#define AIEB_A429_COUNT         3u
#define AIEB_A429_1_CS_N        MSS_GPIO_8      /* AB17, J1-12 */
#define AIEB_A429_2_CS_N        MSS_GPIO_9      /* W16,  J1-19 */
#define AIEB_A429_3_CS_N        MSS_GPIO_10     /* W15,  J1-33 */
#define AIEB_A429_CS_N_MASK     0x00000700u
#define AIEB_A429_MR            MSS_GPIO_16     /* AA15, J1-3, aktif yuksek */
#define AIEB_A429_MR_MASK       0x00010000u
#define AIEB_A429_IRQ_COMMON    MSS_GPIO_15     /* AB15, J1-1, yedek */
#define AIEB_A429_1_R1INT       MSS_GPIO_17     /* AA17, J1-8  */
#define AIEB_A429_1_R2INT       MSS_GPIO_18     /* AB18, J1-7  */
#define AIEB_A429_2_R1INT       MSS_GPIO_19     /* Y17,  J1-18 */
#define AIEB_A429_2_R2INT       MSS_GPIO_20     /* W17,  J1-20 */
#define AIEB_A429_3_R1INT       MSS_GPIO_21     /* C22,  J1-25 */
#define AIEB_A429_3_R2INT       MSS_GPIO_22     /* B22,  J1-27 */
#define AIEB_A429_INT_MASK      0x007E8000u     /* GPIO 15, 17-22 */

/* Tum cikis GPIO'lari */
#define AIEB_GPIO_OUT_MASK      (AIEB_LED_MASK | AIEB_A429_CS_N_MASK | AIEB_A429_MR_MASK)

/* ---- RS-422 kanal 2 ve 3: fabric'teki CoreUARTapb (FIC_0 APB)
 * RS422_2: TXD D1 (J1-55), RXD B1 (J1-56)   RS422_3: TXD D3 (J1-60), RXD D4 (J1-62) */
#define AIEB_RS422_2_BASE       0x50000000u     /* FIC_0 APB slot 0 */
#define AIEB_RS422_3_BASE       0x50001000u     /* FIC_0 APB slot 1 */
#define AIEB_FABRIC_PCLK_HZ     100000000u      /* CoreUARTapb saati (FIC_0, GL0) */

#endif /* AIEB_PINS_H */
