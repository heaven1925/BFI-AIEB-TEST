#include "sf2/sf2_gpio.h"
#include <stddef.h>
#include "drivers/mss_gpio/mss_gpio.h"

static void gpio_write(void *ctx, uint32_t id, bool level)
{
    (void)ctx;
    MSS_GPIO_set_output((mss_gpio_id_t)id, level ? 1u : 0u);
}

static bool gpio_read(void *ctx, uint32_t id)
{
    (void)ctx;
    return ((MSS_GPIO_get_inputs() >> id) & 1u) != 0u;
}

const io_pin_ops_t sf2_gpio_ops = { gpio_write, gpio_read };

void sf2_gpio_init(uint32_t out_mask, uint32_t in_mask, uint32_t out_init)
{
    /* MSS_GPIO_init resets the GPIO block; the outputs return to the reset values defined in
     * the FPGA design. The output values are written before the directions are set. */
    MSS_GPIO_init();
    MSS_GPIO_set_outputs(out_init & out_mask);

    for (uint32_t i = 0; i < 32u; i++) {
        uint32_t bit = 1uL << i;
        if ((out_mask & bit) != 0u) {
            MSS_GPIO_config((mss_gpio_id_t)i, MSS_GPIO_OUTPUT_MODE);
        } else if ((in_mask & bit) != 0u) {
            MSS_GPIO_config((mss_gpio_id_t)i, MSS_GPIO_INPUT_MODE);
        }
    }
}

void sf2_gpio_write_masked(uint32_t mask, uint32_t value)
{
    uint32_t out = MSS_GPIO_get_outputs();

    MSS_GPIO_set_outputs((out & ~mask) | (value & mask));
}

uint32_t sf2_gpio_read_inputs(void)
{
    return MSS_GPIO_get_inputs();
}

uint32_t sf2_gpio_read_outputs(void)
{
    return MSS_GPIO_get_outputs();
}

/* ---------------------------------------------------------------- interrupts */
typedef struct {
    sf2_gpio_irq_cb_t cb;
    void *arg;
    volatile uint32_t count;
} gpio_irq_slot_t;

static gpio_irq_slot_t s_irq[32];

void sf2_gpio_irq_attach(uint32_t gpio, sf2_gpio_irq_cb_t cb, void *arg)
{
    if (gpio >= 32u) {
        return;
    }
    MSS_GPIO_disable_irq((mss_gpio_id_t)gpio);
    s_irq[gpio].cb = cb;
    s_irq[gpio].arg = arg;
    s_irq[gpio].count = 0u;
    MSS_GPIO_config((mss_gpio_id_t)gpio, MSS_GPIO_INPUT_MODE | MSS_GPIO_IRQ_EDGE_POSITIVE);
    MSS_GPIO_clear_irq((mss_gpio_id_t)gpio);
    MSS_GPIO_enable_irq((mss_gpio_id_t)gpio);
}

void sf2_gpio_irq_detach(uint32_t gpio)
{
    if (gpio >= 32u) {
        return;
    }
    MSS_GPIO_disable_irq((mss_gpio_id_t)gpio);
    MSS_GPIO_config((mss_gpio_id_t)gpio, MSS_GPIO_INPUT_MODE);
    MSS_GPIO_clear_irq((mss_gpio_id_t)gpio);
    s_irq[gpio].cb = NULL;
}

uint32_t sf2_gpio_irq_count(uint32_t gpio)
{
    return (gpio < 32u) ? s_irq[gpio].count : 0u;
}

static void dispatch(uint32_t gpio)
{
    MSS_GPIO_clear_irq((mss_gpio_id_t)gpio);
    s_irq[gpio].count++;
    if (s_irq[gpio].cb != NULL) {
        s_irq[gpio].cb(s_irq[gpio].arg);
    }
}

/* Override the weak vectors of the startup file. */
#define GPIO_HANDLER(n) void GPIO##n##_IRQHandler(void); void GPIO##n##_IRQHandler(void) { dispatch(n##u); }
GPIO_HANDLER(0)  GPIO_HANDLER(1)  GPIO_HANDLER(2)  GPIO_HANDLER(3)
GPIO_HANDLER(4)  GPIO_HANDLER(5)  GPIO_HANDLER(6)  GPIO_HANDLER(7)
GPIO_HANDLER(8)  GPIO_HANDLER(9)  GPIO_HANDLER(10) GPIO_HANDLER(11)
GPIO_HANDLER(12) GPIO_HANDLER(13) GPIO_HANDLER(14) GPIO_HANDLER(15)
GPIO_HANDLER(16) GPIO_HANDLER(17) GPIO_HANDLER(18) GPIO_HANDLER(19)
GPIO_HANDLER(20) GPIO_HANDLER(21) GPIO_HANDLER(22) GPIO_HANDLER(23)
GPIO_HANDLER(24) GPIO_HANDLER(25) GPIO_HANDLER(26) GPIO_HANDLER(27)
GPIO_HANDLER(28) GPIO_HANDLER(29) GPIO_HANDLER(30) GPIO_HANDLER(31)
