#include "sf2/sf2_time.h"
#include "CMSIS/m2sxxx.h"
#include "CMSIS/system_m2sxxx.h"

/* Linker betiginde tanimli: vektor tablosunun calisma adresi
 * (eSRAM derlemesinde 0x20000000, eNVM derlemesinde 0x00000000). */
extern uint32_t __vector_table_vma_base_address;

static volatile uint32_t s_ms;
static uint32_t s_ticks_per_us = 1u;

void SysTick_Handler(void)
{
    s_ms++;
}

void sf2_time_init(void)
{
    /* eSRAM'den calisirken vektor tablosu 0x20000000'dedir; VTOR ayarlanmazsa kesmeler
     * eNVM'deki eski uygulamanin tablosuna gider. */
    SCB->VTOR = (uint32_t)&__vector_table_vma_base_address;

    SystemCoreClockUpdate();
    s_ticks_per_us = SystemCoreClock / 1000000u;
    if (s_ticks_per_us == 0u) {
        s_ticks_per_us = 1u;
    }
    s_ms = 0u;
    (void)SysTick_Config(SystemCoreClock / 1000u);
}

uint32_t io_time_ms(void)
{
    return s_ms;
}

uint32_t io_time_us(void)
{
    uint32_t ms;
    uint32_t val;

    /* ms ve sayac ayni milisaniyeye ait olmali: arada kesme geldiyse tekrar oku. */
    do {
        ms = s_ms;
        val = SysTick->VAL;
    } while (ms != s_ms);
    return ms * 1000u + (SysTick->LOAD - val) / s_ticks_per_us;
}

void io_delay_ms(uint32_t ms)
{
    uint32_t start = s_ms;

    while ((uint32_t)(s_ms - start) < ms) {
    }
}

void io_delay_us(uint32_t us)
{
    uint32_t start = io_time_us();

    while ((uint32_t)(io_time_us() - start) < us) {
    }
}
