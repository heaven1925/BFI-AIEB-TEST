/*
 * CoreUARTapb (FPGA'daki UART) varlik testi - SmartFusion2'ye ozgu, kablo gerektirmez.
 *
 * FPGA tasariminin dogru yuklendigini ve FIC_0 APB yolunun calistigini dogrular:
 *   - baud yazmaclarina desen yazilip geri okunur (cekirdek o adreste var mi?)
 *   - kesirli baud yazmaci (CTRL3) var mi? (tasarimda BAUD_VAL_FRCTN_EN = 1)
 *   - TX FIFO var mi? (birkac bayt arka arkaya yazilinca TXRDY dusmemeli; FIFO'suz cekirdekte
 *     ikinci baytta duser). Bu baytlar hatta gercekten gonderilir.
 */
#ifndef COREUART_TESTS_H
#define COREUART_TESTS_H

#include "sf2/sf2_coreuart.h"
#include "testkit/testkit.h"

typedef struct {
    const char *name;
    sf2_coreuart_t *uart;
    IRQn_Type rx_irqn;     /* FPGA: RXRDY | hatalar */
    IRQn_Type tx_irqn;     /* FPGA: TXRDY */
} coreuart_fixture_t;

void coreuart_test_presence(tk_ctx_t *t, void *arg);

/* Kesme hatlari (kablo gerektirmez): NVIC "bekleyen" bitleri seviye kesmelerinde hat 1 iken
 * kesme kapali olsa da 1 olur. Bosta TX hatti (TXRDY) 1, RX hatti 0 olmali. Hat yanlis
 * MSS_INT_F2M bitine bagliysa ya da hic bagli degilse bu test yakalar. */
void coreuart_test_irq_lines(tk_ctx_t *t, void *arg);

#endif /* COREUART_TESTS_H */
