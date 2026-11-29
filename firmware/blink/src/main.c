/*
 * STM32F407G-DISC1 LED toggle (bare-metal, HAL'siz)
 *
 * Kart ustu 4 LED (PD12 yesil, PD13 turuncu, PD14 kirmizi, PD15 mavi)
 * 500 ms araliklarla birlikte yanip soner.
 * Saat: reset sonrasi varsayilan HSI 16 MHz (PLL kullanilmiyor).
 */
#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(addr))

/* RCC */
#define RCC_AHB1ENR REG32(0x40023800u + 0x30u)
#define RCC_AHB1ENR_GPIODEN (1u << 3)

/* GPIOD */
#define GPIOD_BASE  0x40020C00u
#define GPIOD_MODER REG32(GPIOD_BASE + 0x00u)
#define GPIOD_ODR   REG32(GPIOD_BASE + 0x14u)

/* SysTick */
#define SYST_CSR REG32(0xE000E010u)
#define SYST_RVR REG32(0xE000E014u)
#define SYST_CVR REG32(0xE000E018u)

#define CPU_HZ   16000000u
#define LED_MASK ((1u << 12) | (1u << 13) | (1u << 14) | (1u << 15))

static volatile uint32_t g_tick_ms;

void SysTick_Handler(void)
{
    g_tick_ms++;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = g_tick_ms;
    while ((uint32_t)(g_tick_ms - start) < ms) {
        __asm__ volatile("wfi");
    }
}

int main(void)
{
    /* GPIOD saatini ac */
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC_AHB1ENR; /* saat acildiktan sonra kisa gecikme */

    /* PD12..PD15 -> genel amacli cikis (MODER = 01) */
    GPIOD_MODER = (GPIOD_MODER & ~(0xFFu << 24)) | (0x55u << 24);

    /* SysTick: 1 ms kesme, islemci saati */
    SYST_RVR = (CPU_HZ / 1000u) - 1u;
    SYST_CVR = 0u;
    SYST_CSR = 7u; /* ENABLE | TICKINT | CLKSOURCE */

    while (1) {
        GPIOD_ODR ^= LED_MASK;
        delay_ms(500);
    }
}
