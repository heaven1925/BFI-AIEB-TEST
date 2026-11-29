/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define RS422_2_TXD_Pin GPIO_PIN_2
#define RS422_2_TXD_GPIO_Port GPIOA
#define RS422_2_RXD_Pin GPIO_PIN_3
#define RS422_2_RXD_GPIO_Port GPIOA
#define A429_1_CS_N_Pin GPIO_PIN_7
#define A429_1_CS_N_GPIO_Port GPIOE
#define A429_2_CS_N_Pin GPIO_PIN_8
#define A429_2_CS_N_GPIO_Port GPIOE
#define A429_3_CS_N_Pin GPIO_PIN_9
#define A429_3_CS_N_GPIO_Port GPIOE
#define A429_MR_Pin GPIO_PIN_10
#define A429_MR_GPIO_Port GPIOE
#define A429_1_R1INT_Pin GPIO_PIN_11
#define A429_1_R1INT_GPIO_Port GPIOE
#define A429_1_R2INT_Pin GPIO_PIN_12
#define A429_1_R2INT_GPIO_Port GPIOE
#define A429_2_R1INT_Pin GPIO_PIN_13
#define A429_2_R1INT_GPIO_Port GPIOE
#define A429_2_R2INT_Pin GPIO_PIN_14
#define A429_2_R2INT_GPIO_Port GPIOE
#define A429_3_R1INT_Pin GPIO_PIN_15
#define A429_3_R1INT_GPIO_Port GPIOE
#define A429_3_R2INT_Pin GPIO_PIN_11
#define A429_3_R2INT_GPIO_Port GPIOB
#define A429_SPI_SCK_Pin GPIO_PIN_13
#define A429_SPI_SCK_GPIO_Port GPIOB
#define A429_SPI_MISO_Pin GPIO_PIN_14
#define A429_SPI_MISO_GPIO_Port GPIOB
#define A429_SPI_MOSI_Pin GPIO_PIN_15
#define A429_SPI_MOSI_GPIO_Port GPIOB
#define RS422_3_TXD_Pin GPIO_PIN_8
#define RS422_3_TXD_GPIO_Port GPIOD
#define RS422_3_RXD_Pin GPIO_PIN_9
#define RS422_3_RXD_GPIO_Port GPIOD
#define LED_GREEN_Pin GPIO_PIN_12
#define LED_GREEN_GPIO_Port GPIOD
#define LED_ORANGE_Pin GPIO_PIN_13
#define LED_ORANGE_GPIO_Port GPIOD
#define LED_RED_Pin GPIO_PIN_14
#define LED_RED_GPIO_Port GPIOD
#define LED_BLUE_Pin GPIO_PIN_15
#define LED_BLUE_GPIO_Port GPIOD

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
