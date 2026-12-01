/*
 * MSS GPIO -> io_pin_t adapter.
 *
 * MSS GPIOs reach the pins through the fabric as defined by the FPGA design (libero/). Which
 * GPIO goes where is board-layer knowledge (board/); this module only provides access.
 */
#ifndef SF2_GPIO_H
#define SF2_GPIO_H

#include <stdint.h>
#include "io/io_pin.h"

extern const io_pin_ops_t sf2_gpio_ops;

/* io_pin_t initialiser: io_pin_t led = SF2_GPIO_PIN(3); */
#define SF2_GPIO_PIN(n) { &sf2_gpio_ops, (void *)0, (uint32_t)(n) }

/* Resets the GPIO block, writes out_init to the outputs, then sets the directions, so the
 * outputs never pass through an unwanted level. */
void sf2_gpio_init(uint32_t out_mask, uint32_t in_mask, uint32_t out_init);

/* Bulk access (for multi-pin groups such as LEDs): only the bits in mask change. */
void sf2_gpio_write_masked(uint32_t mask, uint32_t value);
uint32_t sf2_gpio_read_inputs(void);
uint32_t sf2_gpio_read_outputs(void);

/* ---- Interrupts: cb(arg) is called from the interrupt on the rising edge of the input.
 * The interrupt flag is cleared BEFORE cb runs, so a new edge during cb is not lost. */
typedef void (*sf2_gpio_irq_cb_t)(void *arg);
void sf2_gpio_irq_attach(uint32_t gpio, sf2_gpio_irq_cb_t cb, void *arg);
void sf2_gpio_irq_detach(uint32_t gpio);
uint32_t sf2_gpio_irq_count(uint32_t gpio);   /* interrupts handled for this GPIO */

#endif /* SF2_GPIO_H */
