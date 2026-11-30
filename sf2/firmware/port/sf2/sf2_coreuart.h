/*
 * CoreUARTapb (fabric'teki UART, FIC_0 APB) -> io_serial_t uyarlayicisi.
 *
 * Iki calisma bicimi (ayni io_serial_t arayuzu):
 *   yoklamali : write/read dogrudan donanim FIFO'larina (baslangic durumu)
 *   kesmeli   : sf2_coreuart_enable_irq() sonrasi. RX kesmesi donanim FIFO'sunu yazilim
 *               halka tamponuna bosaltir; write() TX halka tamponuna yazar ve TX kesmesini
 *               acar, kesme donanim FIFO'sunu doldurur, tampon bosalinca kendini kapatir.
 *
 * FPGA tasarimindaki kesme hatlari (libero/scripts/create_project.tcl):
 *   RX: RXRDY | PARITY_ERR | OVERFLOW | FRAMING_ERR   (hatalar RX verisi okununca temizlenir)
 *   TX: TXRDY (TX FIFO dolu degil; bosta hep 1 oldugu icin yalnizca gonderilecek veri varken acilir)
 * Kesme fonksiyonlari (FabricIrqN_IRQHandler) kart katmanindadir; buradaki
 * sf2_coreuart_rx_isr / sf2_coreuart_tx_isr'yi cagirir.
 *
 * Baud hesabi kesirli bolen destekler (CoreUARTapb 5.x, BAUD_VAL_FRCTN_EN=1, CTRL3 yazmaci):
 *   bolen = 16 x (BAUD_VALUE + 1 + kesir/8)
 * FPGA tasariminda kesir kapaliysa CTRL3 geri okumasi 0 doner; o zaman tamsayi bolen kullanilir.
 */
#ifndef SF2_COREUART_H
#define SF2_COREUART_H

#include <stdbool.h>
#include <stdint.h>
#include "io/io_serial.h"
#include "ringbuf/ringbuf.h"
#include "drivers/CoreUARTapb/core_uart_apb.h"
#include "CMSIS/m2sxxx.h"

typedef struct {
    UART_instance_t drv;
    addr_t base;
    uint32_t pclk_hz;
    uint32_t baud_actual;       /* ayarlanan gercek baud */
    bool fraction_ok;           /* kesirli bolen donanimda var */

    /* kesmeli mod */
    bool irq_mode;
    IRQn_Type rx_irqn;
    IRQn_Type tx_irqn;
    ringbuf_t rxq;
    ringbuf_t txq;
    volatile uint32_t err_flags;    /* IO_SERIAL_ERR_* (kesmede biriken) */
    volatile uint32_t rx_isr_count;
    volatile uint32_t tx_isr_count;
} sf2_coreuart_t;

/* 8N1 baslatir (yoklamali), port'u doldurur. IO_ERR_PARAM: baud bu saatle uretilemez. */
io_status_t sf2_coreuart_init(sf2_coreuart_t *u, io_serial_t *port, addr_t base,
                              uint32_t pclk_hz, uint32_t baud);

/* Yalnizca baud'u degistirir (alici/verici bosken cagirin). */
io_status_t sf2_coreuart_set_baud(sf2_coreuart_t *u, uint32_t baud);

/* Kesmeli moda gecer. rx_buf/tx_buf: bayt tamponlari, boyutlari 2'nin kuvveti. */
io_status_t sf2_coreuart_enable_irq(sf2_coreuart_t *u, IRQn_Type rx_irqn, IRQn_Type tx_irqn,
                                    uint8_t *rx_buf, uint32_t rx_size,
                                    uint8_t *tx_buf, uint32_t tx_size);
/* Yoklamali moda doner (tamponlardaki veri atilir). */
void sf2_coreuart_disable_irq(sf2_coreuart_t *u);

/* Kesme fonksiyonlarindan cagrilir. */
void sf2_coreuart_rx_isr(sf2_coreuart_t *u);
void sf2_coreuart_tx_isr(sf2_coreuart_t *u);

/* TX tamponu ve donanim FIFO'su bos mu (gonderim tamamlandi mi, son bayt hatta olabilir). */
bool sf2_coreuart_tx_idle(const sf2_coreuart_t *u);

/* APB uzerinden yazmac yaz/oku denetimi: tasarimda cekirdek var mi, veri yolu calisiyor mu?
 * Baud yazmaclarina desen yazar, geri okur, eski degeri geri koyar. Hata sayisini dondurur. */
uint32_t sf2_coreuart_probe(sf2_coreuart_t *u);

/* Durum yazmaci (TXRDY=bit0, RXRDY=bit1, PARITY=bit2, OVERFLOW=bit3, FRAMING=bit4).
 * Dikkat: okumak hata bayraklarini temizlemez; RX verisi okumak temizler. */
uint8_t sf2_coreuart_status(const sf2_coreuart_t *u);

#endif /* SF2_COREUART_H */
