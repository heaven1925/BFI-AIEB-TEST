/*
 * HI-3593 ARINC-429 alici/verici - SPI erisim katmani
 *
 * SPI: mod 0 (CPOL=0, CPHA=0), MSB once, 8 bit. Her islemde ilk bayt op-code'dur.
 * Op-code'un MSB'si 1 ise okuma, 0 ise yazma islemidir.
 *
 * NOT: Op-code degerleri Holt HI-3593 veri sayfasindaki "SPI Instruction" tablosundan
 * alinmistir; donanim uzerinde ilk denemeden once veri sayfasiyla karsilastirin.
 */
#ifndef HI3593_H
#define HI3593_H

#include <stdint.h>
#include "stm32f4xx_hal.h"

typedef enum {
    HI3593_DEV1 = 0,
    HI3593_DEV2 = 1,
    HI3593_DEV3 = 2,
    HI3593_DEV_COUNT
} hi3593_dev_t;

/* Yazma op-code'lari */
#define HI3593_OP_SOFT_RESET   0x04u /* veri yok */
#define HI3593_OP_W_TCR        0x08u /* Transmit Control Register, 1 bayt */
#define HI3593_OP_W_RX1CR      0x10u /* Receiver 1 Control Register, 1 bayt */
#define HI3593_OP_W_RX2CR      0x24u /* Receiver 2 Control Register, 1 bayt */
#define HI3593_OP_W_FLAGINT    0x34u /* Flag / Interrupt Assignment Register, 1 bayt */
#define HI3593_OP_W_ACLKDIV    0x38u /* ACLK Division Register, 1 bayt */

/* Okuma op-code'lari */
#define HI3593_OP_R_TSR        0x80u /* Transmit Status Register, 1 bayt */
#define HI3593_OP_R_TCR        0x84u /* Transmit Control Register, 1 bayt */
#define HI3593_OP_R_RX1SR      0x90u /* Receiver 1 Status Register, 1 bayt */
#define HI3593_OP_R_RX1CR      0x94u /* Receiver 1 Control Register, 1 bayt */
#define HI3593_OP_R_RX2SR      0xB0u /* Receiver 2 Status Register, 1 bayt */
#define HI3593_OP_R_RX2CR      0xB4u /* Receiver 2 Control Register, 1 bayt */
#define HI3593_OP_R_FLAGINT    0xD0u /* Flag / Interrupt Assignment Register, 1 bayt */
#define HI3593_OP_R_ACLKDIV    0xD4u /* ACLK Division Register, 1 bayt */

/* Ortak MR (Master Reset) pinine darbe uygular: uc entegre birden resetlenir. */
void HI3593_HardwareReset(void);

/* Yalnizca op-code gonderir (veri bayti olmayan komutlar). */
HAL_StatusTypeDef HI3593_Command(hi3593_dev_t dev, uint8_t opcode);

/* Op-code + len bayt veri yazar. */
HAL_StatusTypeDef HI3593_Write(hi3593_dev_t dev, uint8_t opcode, const uint8_t *data, uint16_t len);

/* Op-code gonderir, ardindan len bayt okur. */
HAL_StatusTypeDef HI3593_Read(hi3593_dev_t dev, uint8_t opcode, uint8_t *data, uint16_t len);

/* Tek baytlik register kisayollari */
HAL_StatusTypeDef HI3593_WriteReg(hi3593_dev_t dev, uint8_t opcode, uint8_t value);
HAL_StatusTypeDef HI3593_ReadReg(hi3593_dev_t dev, uint8_t opcode, uint8_t *value);

#endif /* HI3593_H */
