/**
 * @file bfi_aieb_hal_sf2.c
 * @brief BFI_AIEB_HAL platform binding for the SmartFusion2 kit + AIEB: platform start, console
 *        (MMUART_1, also copied to RAM for scripts/hw_run.py --gdb-log), LEDs, halt.
 */
#include "bfi_aieb_hal_internal.h"
#include "aieb_port_sf2.h"
#include "console/console.h"
#include "console/console_tee.h"

static aieb_hal_port_t s_port;
static io_serial_t s_console;
static bool s_platform_ready;
static uint8_t s_leds;

/** @requirement AIEB-SW-REQ-0178 */
bool BFI_AIEB_HAL_Init(const BFI_AIEB_Config *cfg)
{
    if (!s_platform_ready) {
        aieb_port_sf2_init(&s_port);
        console_tee_init(&s_console, aieb_port_sf2_console());
        s_platform_ready = true;
    }
    return bfi_aieb_hal_start(&s_port, &s_console, cfg);
}

/** @requirement AIEB-SW-REQ-0180 */
void BFI_AIEB_HAL_Led(uint32_t led, bool on)
{
    if (led < 8u) {
        uint8_t bit = (uint8_t)(1u << led);
        s_leds = on ? (uint8_t)(s_leds | bit) : (uint8_t)(s_leds & (uint8_t)~bit);
        aieb_port_sf2_leds(s_leds);
    }
}

void BFI_AIEB_HAL_LedToggle(uint32_t led)
{
    if (led < 8u) {
        BFI_AIEB_HAL_Led(led, (s_leds & (1u << led)) == 0u);
    }
}

/** @requirement AIEB-SW-REQ-0180 */
void BFI_AIEB_HAL_Halt(const char *why)
{
    console_printf("STOPPED: %s (%s)\r\n", (why != NULL) ? why : "", BFI_AIEB_HAL_LastError());
    console_tee_mark_done();
    for (;;) {
    }
}
