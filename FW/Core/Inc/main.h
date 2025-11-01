/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "stm32h7xx_hal.h"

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
#define JTMS_Pin GPIO_PIN_13
#define JTMS_GPIO_Port GPIOA
#define JTCK_Pin GPIO_PIN_14
#define JTCK_GPIO_Port GPIOA
#define A_PGA_A0_Pin GPIO_PIN_2
#define A_PGA_A0_GPIO_Port GPIOE
#define A_AS_EN_Pin GPIO_PIN_3
#define A_AS_EN_GPIO_Port GPIOE
#define A_AS_A1_Pin GPIO_PIN_5
#define A_AS_A1_GPIO_Port GPIOE
#define A_AS_A0_Pin GPIO_PIN_6
#define A_AS_A0_GPIO_Port GPIOE
#define I2C2_GAIN_RESETn_Pin GPIO_PIN_2
#define I2C2_GAIN_RESETn_GPIO_Port GPIOF
#define I2C2_CUR_RESETn_Pin GPIO_PIN_3
#define I2C2_CUR_RESETn_GPIO_Port GPIOF
#define USB_PPWR_FAULTn_Pin GPIO_PIN_0
#define USB_PPWR_FAULTn_GPIO_Port GPIOC
#define USB_PPWR_FAULTn_EXTI_IRQn EXTI0_IRQn
#define PWR_SRC_Pin GPIO_PIN_2
#define PWR_SRC_GPIO_Port GPIOC
#define PCB_REV_Pin GPIO_PIN_3
#define PCB_REV_GPIO_Port GPIOC
#define CH_A_Pin GPIO_PIN_3
#define CH_A_GPIO_Port GPIOA
#define LDCM_A_Pin GPIO_PIN_4
#define LDCM_A_GPIO_Port GPIOA
#define CH_B_Pin GPIO_PIN_1
#define CH_B_GPIO_Port GPIOB
#define LDCM_B_Pin GPIO_PIN_13
#define LDCM_B_GPIO_Port GPIOF
#define TP76_Pin GPIO_PIN_7
#define TP76_GPIO_Port GPIOE
#define B_PGA_A2_Pin GPIO_PIN_8
#define B_PGA_A2_GPIO_Port GPIOE
#define B_PGA_A1_Pin GPIO_PIN_9
#define B_PGA_A1_GPIO_Port GPIOE
#define B_PGA_A0_Pin GPIO_PIN_10
#define B_PGA_A0_GPIO_Port GPIOE
#define B_AS_EN_Pin GPIO_PIN_11
#define B_AS_EN_GPIO_Port GPIOE
#define B_AS_A1_Pin GPIO_PIN_13
#define B_AS_A1_GPIO_Port GPIOE
#define B_AS_A0_Pin GPIO_PIN_14
#define B_AS_A0_GPIO_Port GPIOE
#define XPWR_Pin GPIO_PIN_9
#define XPWR_GPIO_Port GPIOD
#define AB_CHN_FAULTn_Pin GPIO_PIN_11
#define AB_CHN_FAULTn_GPIO_Port GPIOD
#define AB_CHN_FAULTn_EXTI_IRQn EXTI15_10_IRQn
#define LOADSW_EN_Pin GPIO_PIN_14
#define LOADSW_EN_GPIO_Port GPIOD
#define AB_DIR_Pin GPIO_PIN_2
#define AB_DIR_GPIO_Port GPIOG
#define CHARG_EN_Pin GPIO_PIN_5
#define CHARG_EN_GPIO_Port GPIOG
#define CH_A_DIG_Pin GPIO_PIN_7
#define CH_A_DIG_GPIO_Port GPIOC
#define CH_B_DIG_Pin GPIO_PIN_8
#define CH_B_DIG_GPIO_Port GPIOC
#define USBPwr_EN_Pin GPIO_PIN_8
#define USBPwr_EN_GPIO_Port GPIOA
#define BTM_RST_Pin GPIO_PIN_0
#define BTM_RST_GPIO_Port GPIOD
#define PWR_LED_Pin GPIO_PIN_1
#define PWR_LED_GPIO_Port GPIOD
#define FAULT_LED_Pin GPIO_PIN_2
#define FAULT_LED_GPIO_Port GPIOD
#define WARN_LED_Pin GPIO_PIN_3
#define WARN_LED_GPIO_Port GPIOD
#define RDY_LED_Pin GPIO_PIN_4
#define RDY_LED_GPIO_Port GPIOD
#define BAT_LOW_LED_Pin GPIO_PIN_5
#define BAT_LOW_LED_GPIO_Port GPIOD
#define BAT_WARN_LED_Pin GPIO_PIN_6
#define BAT_WARN_LED_GPIO_Port GPIOD
#define BAT_GOOD_LED_Pin GPIO_PIN_7
#define BAT_GOOD_LED_GPIO_Port GPIOD
#define I2C1_GAIN_RESETn_Pin GPIO_PIN_8
#define I2C1_GAIN_RESETn_GPIO_Port GPIOB
#define I2C1_CUR_RESETn_Pin GPIO_PIN_9
#define I2C1_CUR_RESETn_GPIO_Port GPIOB
#define A_PGA_A2_Pin GPIO_PIN_0
#define A_PGA_A2_GPIO_Port GPIOE
#define A_PGA_A1_Pin GPIO_PIN_1
#define A_PGA_A1_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */
#define LASER_ON()	LOADSW_EN_GPIO_Port->BSRR = LOADSW_EN_Pin
#define LASER_OFF()	LOADSW_EN_GPIO_Port->BSRR = (LOADSW_EN_Pin << 16)

extern void FrondInit(void);
extern void usbRxCallback(uint8_t* p, uint32_t n);

// Thread flags for main thread - Button, USB RX message (every line)
#define THREAD_FLAG_RXMSG     1
#define THREAD_FLAG_BUTTON    2
#define THREAD_FLAG_QUIT      8


/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
