/*
 * Kart katmani: M2S090TS kiti + AIEB FPGA tasarimi (libero/).
 *
 * Uygulamanin ve testlerin donanima tek giris noktasidir ("composition root"): hangi SPI'da
 * hangi HI-3593, hangi CS/MR/kesme pini, hangi UART hangi RS-422 kanali, saat ve baud ayarlari
 * yalnizca burada bilinir. Disariya yalnizca soyut nesneler (hi3593_t, io_serial_t, io_pin_t)
 * verilir; boylece ust katmanlar SF2'ye bagli kalmaz.
 *
 * Baska bir kart/MCU icin ayni board.h arayuzunu saglayan yeni bir board/<ad>/board.c yeterlidir.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_pin.h"
#include "io/io_serial.h"
#include "io/io_spi.h"
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"

#define BOARD_NAME            "M2S090TS kit + AIEB (SF2 MSS)"

/* ---- HI-3593 (ARINC 429) */
#define BOARD_A429_COUNT      3u
/* AIEB yerel osilatoru 4 MHz (STM32 projesinde olculdu): DS3593 Tablo 2 -> 0x04 */
#define BOARD_A429_ACLK_DIV   0x04u

/* ---- RS-422 */
typedef enum {
    BOARD_RS422_2 = 0,
    BOARD_RS422_3 = 1,
    BOARD_RS422_COUNT
} board_rs422_t;
#define BOARD_RS422_DEFAULT_BAUD 115200u

/* Saat, GPIO (guvenli durumlar: LED sonuk, CS_N=1, MR=0), konsol, SPI ve RS-422 UART'lari
 * baslatir; HI-3593'lere MR darbesi uygular. main()'in ilk cagrisi. */
void board_init(void);

/* ---- Konsol (MMUART_1, FlashPro5 USB-seri, 115200 8N1) */
const io_serial_t *board_console(void);

/* ---- HI-3593 */
const hi3593_t *board_a429(uint32_t idx);                 /* 0..2 -> #1..#3 */
const io_spi_bus_t *board_a429_spi(void);                 /* ortak SPI veri yolu */
const io_pin_t *board_a429_mr(void);                      /* ortak MR (aktif yuksek) */
const io_pin_t *board_a429_rxint(uint32_t idx, hi3593_rx_t rx);  /* R1INT / R2INT */
/* SPI'yi HI-3593 ayarlarina geri getirir (SPI birimini baska amacla kullanan testlerden sonra). */
void board_a429_spi_restore(void);
uint32_t board_a429_spi_hz(void);

/* Kesmeli alim: entegrenin iki alicisinin kuyrugu. RxINT (R1INT/R2INT) kenarinda kesme,
 * kesmede FIFO -> kuyruk. Varsayilan: kapali (testler entegreyi dogrudan da okur). */
hi3593_rxq_t *board_a429_rxq(uint32_t idx, hi3593_rx_t rx);
void board_a429_rx_irq(uint32_t idx, bool enable);

/* ---- RS-422 */
typedef enum {
    BOARD_IO_POLL = 0,   /* yoklamali: dogrudan donanim FIFO'su */
    BOARD_IO_IRQ  = 1    /* kesmeli: RX/TX kesmesi + halka tampon (varsayilan) */
} board_io_mode_t;

const io_serial_t *board_rs422(board_rs422_t ch);
const char *board_rs422_name(board_rs422_t ch);
/* Baud'u degistirir; gercek (bolenle elde edilen) baud'u dondurur, uretilemezse 0. */
uint32_t board_rs422_set_baud(board_rs422_t ch, uint32_t baud);
void board_rs422_set_mode(board_rs422_t ch, board_io_mode_t mode);
board_io_mode_t board_rs422_mode(board_rs422_t ch);

/* ---- LED'ler (8 adet): bit i = 1 -> LED i yanar */
void board_leds(uint8_t on_mask);

#endif /* BOARD_H */
