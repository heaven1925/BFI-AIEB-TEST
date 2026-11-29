#include "hi3593.h"
#include "main.h"
#include "spi.h"

#define HI3593_SPI_TIMEOUT_MS 10u

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
} cs_pin_t;

static const cs_pin_t s_cs[HI3593_DEV_COUNT] = {
    { A429_1_CS_N_GPIO_Port, A429_1_CS_N_Pin },
    { A429_2_CS_N_GPIO_Port, A429_2_CS_N_Pin },
    { A429_3_CS_N_GPIO_Port, A429_3_CS_N_Pin },
};

static void cs_low(hi3593_dev_t dev)
{
    HAL_GPIO_WritePin(s_cs[dev].port, s_cs[dev].pin, GPIO_PIN_RESET);
}

static void cs_high(hi3593_dev_t dev)
{
    HAL_GPIO_WritePin(s_cs[dev].port, s_cs[dev].pin, GPIO_PIN_SET);
}

void HI3593_HardwareReset(void)
{
    /* Tum CS'ler pasif */
    for (int i = 0; i < HI3593_DEV_COUNT; i++) {
        cs_high((hi3593_dev_t)i);
    }

    /* HAL, SPI birimini ilk aktarima kadar kapali tutar; kapaliyken SCK pini surulmez
     * (bosta kalir) ve ilk aktarimda birim acilirken SCK'da olusan parazit entegrenin
     * fazladan bir saat darbesi gormesine yol acar (ilk okuma 0xFF gelir).
     * Bu yuzden birim, herhangi bir CS LOW yapilmadan once acilir: SCK bosta LOW'da tutulur. */
    if ((hspi2.Instance->CR1 & SPI_CR1_SPE) == 0u) {
        __HAL_SPI_ENABLE(&hspi2);
    }
    /* MR aktif-yuksek */
    HAL_GPIO_WritePin(A429_MR_GPIO_Port, A429_MR_Pin, GPIO_PIN_SET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(A429_MR_GPIO_Port, A429_MR_Pin, GPIO_PIN_RESET);
    HAL_Delay(2);
}

HAL_StatusTypeDef HI3593_Command(hi3593_dev_t dev, uint8_t opcode)
{
    return HI3593_Write(dev, opcode, NULL, 0);
}

HAL_StatusTypeDef HI3593_Write(hi3593_dev_t dev, uint8_t opcode, const uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef st;

    if (dev >= HI3593_DEV_COUNT) {
        return HAL_ERROR;
    }

    cs_low(dev);
    st = HAL_SPI_Transmit(&hspi2, &opcode, 1, HI3593_SPI_TIMEOUT_MS);
    if (st == HAL_OK && len > 0u) {
        st = HAL_SPI_Transmit(&hspi2, (uint8_t *)data, len, HI3593_SPI_TIMEOUT_MS);
    }
    cs_high(dev);
    return st;
}

HAL_StatusTypeDef HI3593_Read(hi3593_dev_t dev, uint8_t opcode, uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef st;

    if (dev >= HI3593_DEV_COUNT) {
        return HAL_ERROR;
    }

    cs_low(dev);
    st = HAL_SPI_Transmit(&hspi2, &opcode, 1, HI3593_SPI_TIMEOUT_MS);
    if (st == HAL_OK && len > 0u) {
        st = HAL_SPI_Receive(&hspi2, data, len, HI3593_SPI_TIMEOUT_MS);
    }
    cs_high(dev);
    return st;
}

HAL_StatusTypeDef HI3593_WriteReg(hi3593_dev_t dev, uint8_t opcode, uint8_t value)
{
    return HI3593_Write(dev, opcode, &value, 1);
}

HAL_StatusTypeDef HI3593_ReadReg(hi3593_dev_t dev, uint8_t opcode, uint8_t *value)
{
    return HI3593_Read(dev, opcode, value, 1);
}
