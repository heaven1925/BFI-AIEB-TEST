/*
 * MSS GPIO -> io_pin_t uyarlayicisi.
 *
 * MSS GPIO'lar FPGA tasarimina gore fabric uzerinden pinlere gider (libero/). Hangi GPIO'nun
 * nereye gittigi kart katmaninin (board/) bilgisidir; burasi yalnizca erisimi saglar.
 */
#ifndef SF2_GPIO_H
#define SF2_GPIO_H

#include <stdint.h>
#include "io/io_pin.h"

extern const io_pin_ops_t sf2_gpio_ops;

/* io_pin_t ilklendirici: io_pin_t led = SF2_GPIO_PIN(3); */
#define SF2_GPIO_PIN(n) { &sf2_gpio_ops, (void *)0, (uint32_t)(n) }

/* GPIO birimini resetler, cikislara out_init degerini yazar, sonra yonleri ayarlar.
 * Boylece cikislar hicbir an istenmeyen seviyeye gecmez. */
void sf2_gpio_init(uint32_t out_mask, uint32_t in_mask, uint32_t out_init);

/* Toplu erisim (LED gibi coklu pinler icin): yalnizca mask'taki bitler degisir. */
void sf2_gpio_write_masked(uint32_t mask, uint32_t value);
uint32_t sf2_gpio_read_inputs(void);
uint32_t sf2_gpio_read_outputs(void);

/* ---- Kesmeler: girisin yukselen kenarinda cb(arg) kesme icinden cagrilir.
 * Kesme bayragi cb'den ONCE temizlenir; cb calisirken gelen yeni kenar kaybolmaz. */
typedef void (*sf2_gpio_irq_cb_t)(void *arg);
void sf2_gpio_irq_attach(uint32_t gpio, sf2_gpio_irq_cb_t cb, void *arg);
void sf2_gpio_irq_detach(uint32_t gpio);
uint32_t sf2_gpio_irq_count(uint32_t gpio);   /* bu GPIO icin islenen kesme sayisi */

#endif /* SF2_GPIO_H */
